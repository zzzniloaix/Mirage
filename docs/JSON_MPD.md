# The JSON MPD in Mirage

Mirage reads and writes the JSON representation of an MPEG-DASH MPD that the DASH Industry Forum has put out for review (`docs/DECISIONS.md` D-141). This file says which version, what is built and what is not, how the table of the MPD schema is generated, how the evaluation is run, and where the text of that version does not decide and which reading Mirage takes.

## The version

- The document: "JSON Representation of DASH MPD", DASH-IF Community Review draft v0.9, the file `spec/dash-json.md` of the repository `Dash-Industry-Forum/dash-json-schema`.
- The pin: tag `v0.9-cr`, commit `3ea53ad`. No other version is read. The tools' help, their reports and the XML that `mirage_mpdjson to-xml` writes name it; in the code it is `dashjson::kDraftTag` and `dashjson::kDraftCommit` (`src/DashJson.h`).
- The draft is not a final specification: its review is open (D-141), and its text may change. A JSON MPD written to a later text may not be read, or may be read differently.
- The code is written from the text of that tag, from the MPD XSD of that tag, and from the Python code of an exploratory implementation that was itself written from the two (D-141, point 3). The reference implementation under `tools/` of the specification's repository was not read. The patch processor of work package 5 is written from the text, the patch JSON Schema and the patch XSD files of the tag alone: the exploratory implementation had none. The specification's test vectors, its JSON Schemas and the MPEG-DASH XSD files are not in this repository (point 4); every text in `tests/test_dash_json.cpp`, `tests/test_dash_json_schema.cpp`, `tests/test_dash_json_from_xml.cpp` and `tests/test_dash_json_patch.cpp` was written for it. What the repository holds of the XSD is a table generated from it ("The table of the MPD schema").

## What is built

Work packages 1 and 2 of D-141's order: both conversions, the tools, and the check of equivalence at two levels. Of work package 3, the measurement of size and parse time, the method and a pilot run (its section below). Work package 4: the player plays a static JSON MPD ("The player"). Work package 5: `mirage_mpdjson patch` applies a JSON MPD patch to a JSON MPD, by the draft's MPD Patch profile ("The MPD Patch profile").

- **`dashjson::to_xml`** (`src/DashJson.h`): the text of a JSON MPD to the text of an XML MPD, or an error with its place (the line and column of text that is not JSON, else a JSON Pointer to the value) and its reason, and notes for what was dropped or chosen. The JSON is read by the repository's reader (`src/JsonRead.h`, D-079); nothing was added to the build's dependencies. What it needs of the MPD schema is behind one interface, `dashjson::Model`, which has two implementations ("Two models").
- **`dashjson::to_json`** (`src/DashJson.h`, `src/DashJsonFromXml.cpp`): the text of an XML MPD to the text of a JSON MPD, or an error with its place (the line and column of text that is not XML, else a path of element names such as `/MPD/Period[2]/@start`) and its reason, and notes. It reads the XML with pugixml into a tree with its namespaces resolved (`src/DashXmlTree.h`) and converts by the table: a value by the type of its attribute or element, an array where the schema lets more than one element stand, `$value` for the text of simple content, the namespaces hoisted to the root's `$ns`.
  - An integer of any length is written as a JSON number digit for digit, so an `xs:unsignedLong` above 2^63 - 1 loses nothing on the way; the JSON reader gives such a number back as its digits (`json::BigIntegers::AsText`), and `to_xml` writes them as they are.
  - The JSON is indented by two spaces, or compact (`dashjson::JsonLayout`); `mirage_mpdjson` writes the indented one.
- **`dashjson::compare_xml`** (`src/DashXmlCompare.h`): two XML MPDs compared as trees by the types of the schema. Two forms of one value of its type are equal and counted (`1` and `true` of an `xs:boolean`, `7.500` and `7.5` of an `xs:double`, `007` and `7` of an integer, the white space a type's facet collapses), and so are attribute order, namespace prefixes and comments. Every other difference has a class and a place; the header lists the classes.
- **`dashjson::looks_like_json`**: the detection. A text whose first byte that is not white space is `{` is taken for a JSON MPD. The draft defines no media type and no file extension, so neither is looked at.
- **`mirage_dashcheck` and `mirage_crosscheck`** read a JSON MPD: where they have fetched the MPD's text, a JSON MPD is converted in memory and read as the XML it converts to (`dashjson::read_mpd_text`, in `src/DashConformProbe.cpp` and `tools/mirage_crosscheck.cpp`). The report says so in a line, and in a member `mpd_input` of the JSON report that holds the draft's tag and commit and the conversion's notes. For an XML MPD nothing changes, neither what is printed nor the JSON report. They convert by the naming convention, as in work package 1 ("Two models").
- **`mirage_mpdjson`** (`tools/mirage_mpdjson.cpp`, `src/MpdJsonCli.h`), with four subcommands. It converts by the table. It reads an MPD whole up to 64 MiB and refuses a larger one.
  - `to-xml <JSON MPD>` writes the XML to standard output or, with `-o`, to a file, and the notes to standard error. Child elements are in the order of the MPD schema.
  - `to-json <XML MPD>` writes the JSON the same way.
  - `check [--compare model|structure|both] <XML MPD> <JSON MPD>` converts the JSON MPD in memory and compares it with the XML MPD. Exit status 0 when they are the same at the levels compared, 1 when they differ, 2 when they were not compared; with `both`, the worse of the two.
    - `model`, the default: both are read with `dash::parse_mpd` (`src/DashMpd.h`) and the two models compared field by field: the MPD's attributes, every Period, AdaptationSet and Representation with its descriptors and addressing, and every segment's address, byte range, number, times and length. Both are resolved against the XML MPD's address and listed at one clock. This compares what `dash::parse_mpd` reads, and no more: an element or attribute that the model does not hold (an EventStream, a Label, a ServiceDescription) is not compared, and the Segment Index of a SegmentBase Representation is not fetched.
    - `structure`: the XML MPD against the XML the JSON MPD converts to, with `dashjson::compare_xml`. It reaches what the model does not hold. It prints the differences by class, the values equal by type and written differently, and a line for each difference with its class and its place.
    - Three classes of difference are what the mapping makes of any document that converts and converts back: an attribute of the XML Schema Instance namespace on one side only (`xsi-attribute`), `xlink:type="simple"` or `xlink:show="embed"` on one side only (`xlink-fixed-attribute`), and the same child elements with those of different names in another order (`sibling-order`). They are printed and count for exit status 1 like any other.
  - `patch <JSON MPD> <JSON MPD patch>` applies the patch to the JSON MPD and writes the patched JSON MPD to standard output or, with `-o`, to a file, and the processor's notes to standard error. A patch outside the draft's patch profile, or with an operation that does not apply, is refused whole, with the operation, its selector and the reason. Exit status 0 patched, 1 the patch refused, 2 when one of the two is not what the subcommand takes ("The MPD Patch profile").

### Two models

`dashjson::Model` answers, for a property of an element of the DASH namespace, whether it is an attribute or a child element, the child element's own type and its place among its siblings, the place of the elements of other namespaces, which names are DASH names, and which elements have the fixed XLink attributes.

- **`dashjson::schema_model()`** (`src/DashJsonModel.h`) answers from the table generated from the XSD. A property the element's type declares is what the schema says; a child element takes its place in the content model (inherited particles first), the elements of other namespaces that of the type's `xs:any`, or after every declared element where the type has none; `xlink:type` and `xlink:show` are added only where the type fixes them. A property the type does not declare, and every property of an element the schema has no type for, falls to the naming convention and is written after the declared ones, in the order of the JSON text. With it the JSON of an XSD-valid MPD comes back XSD-valid: for all 390 XSD-valid test vectors of the tag it does (`eval/json-mpd/vectors-2026-12-22-954f311/summary.json`).
- **`dashjson::naming_convention()`**, the model of work package 1 and still the default argument of `to_xml`: a name with an upper-case initial is a child element, any other an attribute, and child elements come out in the order of the JSON text's members. The draft leaves that order free ("there is no required ordering of properties within a JSON object"), and the MPD XSD wants its `xs:sequence`, so this XML is well-formed and **not guaranteed to validate against the MPD XSD**. `dash::parse_mpd`, which finds elements by name wherever they stand, reads it.

`mirage_mpdjson` uses the first, `mirage_dashcheck` and `mirage_crosscheck` the second. Whether those two should use the table as well is the owner's to decide ("Open questions").

### The table of the MPD schema

- **What it is**: `src/DashJsonModelTable.inc`, a generated C++ source that `src/DashJsonModel.cpp` includes. For every simple type: what an atomic value of it is in JSON (string, integer, number, boolean), its whiteSpace facet, the built-in type it restricts (`unsignedInt`, `unsignedLong`, `double`, `duration`, ...), and for a list its item type, for a union its member types. For every complex type: its attributes with their type, whether required, their default and fixed value (the XLink attributes by their namespace); its content model in order, each child element with its type and its minimum and maximum occurrence, the enclosing groups' counted in, the `xs:choice` it is an alternative of, and the place of `xs:any`; the simple type of its text; whether its content is mixed; whether it has `xs:anyAttribute`. And every child element name as an array, a singleton, or either by its parent's type.
- **What it was made from**: `schemas/xsd/DASH-MPD.xsd`, `DASH-MPD-UP.xsd` and `xlink.xsd` of the tag. The file's header names the tag, the commit and the SHA-256 of each of the three. The XSD files are not committed (D-141, point 4).
- **How to make it again**: with a clone of the specification's repository whose `HEAD` is the pinned commit,

  ```
  python3 -I tools/gen_dash_json_table.py <clone> -o src/DashJsonModelTable.inc
  python3 -I tools/gen_dash_json_table.py <clone> --check src/DashJsonModelTable.inc
  ```

  The script verifies with git that `HEAD` and the tag are the pinned commit and that `schemas/xsd` is unchanged, reads the three files as data and runs nothing of the clone. `--check` writes nothing and says whether a file is, byte for byte, what would be written; the evaluation's script runs it before it converts a vector. What the script does not understand of XML Schema it stops at with the place, instead of guessing: it understands what these three files use. For another version of the draft, the pinned tag and commit in the script and in `src/DashJson.h` change together.
- **Two things the table shows that the text says otherwise or not at all**:
  - The text names a union type: "The `ConditionalUintType` defined in the MPD XSD (a union of boolean and unsigned integer) is represented as a JSON Schema `oneOf` allowing either type." (Types Are Coerced). The XSD of the tag defines no such type and has no `xs:union`. The script and the converters handle a union (a value is of the first member type it is a value of); no schema of the tag exercises that.
  - The text lists `UTCTiming` among the array elements (Array Elements vs. Singletons). The XSD of the tag has it unbounded in the MPD and once at most in a ProducerReferenceTime; likewise `ServiceDescription` is unbounded in the MPD and in a Period and once at most in an Event. These are the only two names whose shape depends on the parent, and Mirage follows the schema, as the text also says: "Whether an element is treated as an array or singleton is determined by the JSON Schema (which was derived from the MPD XSD)".

### The evaluation

`eval/json-mpd/run_vectors.py` runs `mirage_mpdjson` over every `.mpd` test vector of the tag: XML to JSON, JSON to XML, the structure and the model of what came back against the vector, XSD validation of both with the system's `xmllint`, and Mirage's JSON against the one JSON the tag commits. It fetches the tag into a directory outside the repository; `eval/json-mpd/README.md` says how to run it and what a record holds.

```
python3 -I eval/json-mpd/run_vectors.py --tool build/macos-headless/mirage_mpdjson \
    --cache <a directory outside the repository> --out eval/json-mpd/<run directory>
```

The record of one run is committed, `eval/json-mpd/vectors-2026-12-22-954f311/`. From its `summary.json`:

- Of 415 vectors, 412 are well-formed XML; all 412 convert to JSON and back.
- What comes back is identical to the vector for 197, differs only as the mapping does itself for 183 (an XSI attribute dropped, the fixed XLink attributes added), has besides values equal by type and written differently for 14, and besides sibling elements in another order for 18. No vector differs in any other way.
- All 390 vectors that are valid against the tag's MPD XSD are valid when they have come back.
- Mirage's JSON equals, as parsed JSON, the one JSON the tag commits.

So D-141's point 2 holds for the readings below on the vectors of the tag: every well-formed vector converts and converts back without a change of content. The vectors have no case of most of what the list below says of other namespaces' content, and none that is meant to be refused; the unit tests' own texts cover those.

### The measurement of size and parse time

Work package 3 of D-141's order. `eval/json-mpd/run_parse.py` runs a harness, `mpd_parse_bench` (`tests/mpd_parse_bench.cpp`), over the same vectors: the bytes of the XML MPD and of the JSON MPD Mirage writes from it, indented and compact, plain and compressed with `gzip`; and the time pugixml takes to read the XML, `json::parse` to read the JSON, `dash::parse_mpd` to read the XML to Mirage's model, `to_xml` and `dash::parse_mpd` together to read the JSON to it, and `to_json` to convert. `eval/json-mpd/README.md` says how to run it, what a record holds and what it means; `docs/DECISIONS.md` P-107 has the choice of what is measured and what counts as the result, which is pending the owner's confirmation.

- It is a measurement, on one machine, of two C++ parsers: pugixml, and the repository's own JSON reader, which was written to be correct and not to be fast. It says nothing of a browser's `JSON.parse` against its `DOMParser`, the case the draft has in mind where it motivates the JSON form by the cost of parsing.
- One run is committed, `eval/json-mpd/parse-2026-12-22-b362cfd/`, and it is a pilot: it tries the method, on a machine that was not quiet and ran on its battery. Its numbers are in its `summary.json` and described in `eval/json-mpd/README.md`; they are not the result of the measurement, and none is repeated here. The definitive run is not made: MEASUREMENT PENDING.

### The player

Work package 4 of D-141's order: the player opens and plays a static JSON MPD given by a URL or by a path. `tests/test_dash_json_play.cpp` has the open path without a window; `tests/jsonmpd_gui.sh` is the check in the window, with one committed run ("The window check" below).

**What it does**, in the order it does it (`MediaSession::open_media`, `Demuxer::open`, `ManifestParser`, `src/DashJsonPlay.h`, `src/FfOpen.h`):

1. **FFmpeg is asked first, as for every input.** The player opens what it is given as it always did. Only when FFmpeg has read the input and found no format in it that it can open (`avformat_open_input` returns `AVERROR_INVALIDDATA`) is the input looked at as a JSON MPD. So the change is additive: an input FFmpeg opens is opened by the same calls, with the same log lines, and is never looked at. FFmpeg does not open a JSON MPD: its DASH demuxer wants the text `<MPD`, and its reader of TED captions, which takes a JSON text with a member named `duration` for one of its own, stops at the first member's name. (Read from the sources of FFmpeg 8.1.1, `dashdec.c` and `tedcaptionsdec.c`; `tests/test_dash_json_play.cpp` has FFmpeg refuse one.)
2. **A JSON MPD is told by its content.** The draft defines no media type and no file extension, so neither is looked at. The text is the one the manifest view is already fetching where the name reads as a manifest's (`.mpd`), and else a fetch of its own, which reads the beginning of the input and goes on only if its first byte that is not white space is `{` (`dashjson::looks_like_json`), up to 64 MiB, as `mirage_mpdjson` reads one. Only an http(s) address or a local path is read that way.
3. **It is converted with the table** (`dashjson::to_xml` with `schema_model()`, "Two models"), not by the naming convention: FFmpeg's DASH demuxer reads the child elements of a Period and of an AdaptationSet in the order they stand, so that a `BaseURL` or a `SegmentTemplate` standing after the elements it applies to would not be applied, and the draft leaves the order of a JSON object's members free.
4. **Relative addresses resolve against the JSON MPD's own address**, the one it was served from after redirects, by making every `BaseURL` absolute (`dashjson::for_playback`):
   - every `BaseURL` of the MPD against that address, and an MPD without one gets one that names the address's directory, in the schema's place;
   - every `BaseURL` of a Period, an AdaptationSet and a Representation against the first `BaseURL` of the level above (RFC 3986, section 5.2), as ISO/IEC 23009-1 has it. FFmpeg's demuxer prefixes a relative one only where the outermost is an http(s) address, so for a JSON MPD read from a local path the lower ones have to be absolute too;
   - a local path becomes a `file:` address of its absolute form, and references against it are joined as paths of the file system: nothing is percent-decoded, `?` and `#` are ordinary characters, and no `dir/..` is removed.
5. **The XML is handed to FFmpeg's DASH demuxer as a `data:` URL** with the demuxer forced, the way the deduplicated HLS multivariant playlist already is (`ffopen::manifest_input`). "The carrier" below has why, and what it costs.
6. **The context may open only what an MPD from that origin could.** FFmpeg takes the protocols a manifest's context may use from the protocol the manifest was read with, and a `data:` URL has none: without more, a JSON MPD fetched from the network could name local files, which FFmpeg does not allow an MPD it fetched itself, and a local one could name the network. The option `protocol_whitelist` is therefore set to the list FFmpeg 8.1.1 gives the origin's protocol (its `http.c` and `file.c`): for an http(s) address `http,https,tls,rtp,tcp,udp,crypto,httpproxy,data`, for a local path `file,crypto,data`. `tests/test_dash_json_play.cpp` has both directions.

**Every place that opens the media again**, and what it does with a JSON MPD:

| Place | With a JSON MPD |
|---|---|
| Playback (`Demuxer::open`) | the converted XML, as above |
| The thumbnail strip (`ThumbnailStrip`) | the same XML (`MediaSession::opened_manifest()`, through `ffopen::open_input`), so its stream indices are playback's |
| The scrub preview (`ScrubDecoder`), and its reopening when the video is switched | the same XML |
| A video switch | no reopening: it stays inside the demuxer's context, as for an XML MPD |
| The frame scan of the B panel (`FrameScan`) | the same XML |
| The manifest view (`ManifestParser`, the N inspector's Manifest tab) | reads the converted XML; `text()` stays the JSON as fetched. The tab says under SOURCE that it was read as a JSON MPD converted in memory, with the number of the conversion's notes |
| The N inspector's Network tab | the JSON MPD's requests are listed as the manifest whatever its name, their response is the JSON as received, and their details have a row "Read as". The converted XML is no request and is not listed |
| The N inspector's Conformance tab | does not offer its HLS check of the playing stream for a JSON MPD. Its DASH MPD mode checks an MPD given by URL and converts a JSON MPD as `mirage_dashcheck` does. The launch screen's "Check it" after a failed open is offered by the name (`.mpd`, `.m3u8`), so not for a JSON MPD under another name |
| The VMAF analyzer (`V`) | its manifest mode reads the Representations the manifest view lists, as for an XML MPD. **Its single-file mode opens the session's address itself and does not open a JSON MPD** |
| The timeline panel (`E`), the Alignment tab | HLS only, for any MPD |

**What the N inspector's request list shows of it**: two requests for the JSON MPD's address, FFmpeg's refused attempt (initiator `playback`) and the player's own fetch (`manifest`), where an XML MPD has four, since the two helpers get the text and fetch nothing (`eval/json-mpd/window-2026-12-22-a464a1b/record.txt`).

**What it does not do:**

- **A dynamic (live) JSON MPD is refused**, with its reason in the log and on the launch screen ("JSON MPD not played, its type is "dynamic" ..."). FFmpeg's demuxer fetches a live MPD again from the address it opened, which here is the converted text and never changes. Playing it once without a refresh would need to be shown safe for every kind of addressing; refusing is the conservative of the two.
- **A name FFmpeg takes by its extension is never looked at.** FFmpeg opens a `.txt` as the output of a text terminal, and other extensions as other formats, whatever is in the file; such an input is "opened" or fails as that format. A JSON MPD is recognised under a name FFmpeg makes nothing of: `.json`, `.mpd`, or none.
- **A name that reads as an HLS playlist's** (`.m3u8`) has its text read as a playlist by the manifest view, and is not converted.
- **An address the MPD gives outside a `BaseURL` and relative to itself**, an `xlink:href` or a `Location`, is left as it is. FFmpeg reads neither.
- **Cookies.** FFmpeg sends the cookies a manifest's response sets with the later requests of the context that fetched it. The context that opens the converted text fetched nothing, so the requests for the segments do not carry them; the log says so when the response sets any.
- **An input FFmpeg refuses that is no JSON MPD** costs one more read of its beginning (a request in the N inspector's list, no log line), and where its name reads as a manifest's the failed open now waits for the manifest's fetch to end instead of abandoning it. A text that begins as JSON does and is no MPD is reported as a JSON MPD that is not played, with the reason.
- **An MPD that lists an address for every segment** (`SegmentList`) is slow to open when it is large ("The carrier").

**The carrier.** A window-less trial before the code was written (its files are scratch, and no committed record has its timings) showed:

- FFmpeg's DASH demuxer accepts a `data:` URL carrying an MPD, with the demuxer forced and also by probing. `tests/test_dash_json_play.cpp` opens a JSON MPD of more than a mebibyte that way; the larger sizes of the trial are in no committed record.
- A local temporary file is not opened as it stands: FFmpeg gives a manifest read from a file the protocols `file,crypto,data`, and the segments' http requests are refused until `protocol_whitelist` is widened.
- FFmpeg sizes every address buffer of a DASH context by the length of the address the MPD was opened from (`max_url_size` in its `dashdec.c`), which for a `data:` URL is the length of the MPD. An MPD with a `SegmentTemplate` pays nothing for that. One that lists an address for every segment is read in a time that grows with the square of its size: it opened many times slower from a `data:` URL than from a file.

The `data:` URL was chosen: it is the mechanism the player already has for a manifest it holds as text, so the helpers needed no change; nothing of the MPD, whose addresses can hold tokens, is written to disk, and nothing is left there by a session that ends in a crash; and its protocols are set explicitly either way. What it costs is the last point above, and a temporary file is the remedy if such MPDs matter ("Open questions").

**The defects inherited from DASH playback.** What FFmpeg's DASH demuxer and the player do with an XML MPD they do with the XML of a JSON MPD. None of these is changed by this work; they are known from two investigations of 2026-12-21 whose files are not in the repository, so no committed record backs them but where one is named:

- **A crash at the start of a session.** The player opens an MPD three times, and the two helpers open it at the same moment; FFmpeg's DASH demuxer calls libxml2's process-wide cleanup after each parse. With a JSON MPD the two helpers have the text already and parse it without waiting for a fetch. Trial runs of the window check ended this way, with the JSON MPD and with the XML MPD served from 127.0.0.1; they were made before the script was committed and are in no record. The committed run has no crash. `tests/jsonmpd_gui.sh` keeps such a run in its record as what it is and makes it again.
- **The open watchdog** gives up an open that it sees no progress in, which it does for an MPD of many `SegmentBase` Representations.
- **A seek can freeze the picture** on some shapes of MPD: a `SegmentTimeline` with `r="-1"`, an MPD of several Periods, a far seek with `SegmentBase`.
- **Only one Period is read.**
- **How BaseURLs nest.** This is a difference and not an inheritance: FFmpeg resolves the BaseURLs of an XML MPD its own way, and a JSON MPD's arrive absolute, resolved as the standard has it (point 4). Where BaseURLs nest, the two forms of one MPD can therefore be resolved differently; no test here has such an MPD played both ways.

**What of the playback path was changed** (`docs/DECISIONS.md` D-007): `Demuxer::open`, on the branch where `avformat_open_input` has failed, and what the helpers pass to `ffopen::open_input`. Nothing of the read loop, the decoders or the renderer.

**The unit tests.** `eval/json-mpd/tests-2026-12-22-24fe6a5.txt` is their run at `24fe6a5`, from a clean working tree, at the first try: in the headless build 845 of 846 test cases passed and 1 skipped, 702121 assertions; without the new test cases, `'~[audio]~[dash_json_play]'`, 836 of 837 test cases passed and 1 skipped, 698621 assertions, which is how the tests that were there before show the change additive, none of them having been changed; the new ones alone, all 9 test cases passed, 3513 assertions; in the release build 846 of 847 test cases passed and 1 skipped, 702272 assertions. The record keeps each run's exit status and its last lines; the logs of FFmpeg and the encoders are not kept.

**The window check.** `tests/jsonmpd_gui.sh [build dir] [output dir]` plays one public static MPD, a DASH-IF test vector, three times for 20 s each: from its own address (`xml_public`); with a `BaseURL` of its server's directory, as XML from the script's own server on 127.0.0.1 (`xml_local`, the control); and that XML converted by `mirage_mpdjson to-json`, from the same server (`json_local`), the segments still coming from the public server through the `BaseURL`. A fourth run is the JSON MPD with its type made `dynamic`. It mutes the output and sets its volume back, runs the player with `HOME` in a temporary directory, sends no key, gives each run a hard time limit, and captures only the player's own window. **A record of it depends on a public server and on the network of its day.**

One run is committed, `eval/json-mpd/window-2026-12-22-a464a1b/`, made from a clean working tree; its `environment.txt` has the commit, the build, FFmpeg and the MPD. The check passed. From its `record.txt`:

| Run | First picture, from the start of the process | Frames presented in 20 s | Audio clock advanced | A/V difference, mean / 95th percentile | Exit status |
|---|---|---|---|---|---|
| `xml_public` | 8.828 s | 482 | 20.000 s | -1.388 / 6.667 ms | 0 |
| `xml_local` | 8.041 s | 482 | 20.010 s | -1.303 / 5.021 ms | 0 |
| `json_local` | 8.003 s | 482 | 20.010 s | -1.367 / 6.667 ms | 0 |
| `json_dynamic` | none: refused | | | | 0 |

The three played runs have the same 4 streams and the same duration; the JSON run's snapshot (`snapshots/json_local_snap.png`) shows the picture beside the Manifest tab saying what it was read as, and the dynamic run's (`snapshots/json_dynamic_launcher.png`) the launch screen with the reason. The sound was never heard: the output was muted. It is one run of each, on one day's network: it shows that a JSON MPD plays as its XML form does, and it measures nothing.

### The MPD Patch profile

Work package 5 of D-141's order: `mirage_mpdjson patch` applies a JSON MPD patch to a JSON MPD, by the part "MPD Patch Documents" of the draft (`dashjson::apply_patch`, `src/DashJsonPatch.h`). **The tag has no patch test vector, in XML or in JSON, and the text gives no document for any of its patch examples**: what backs the processor is the unit tests' own documents and the 13 examples of the text applied to a document written for them ("The patch examples of the text" below). The text of this part decides less than the rest of the draft; the two lists further down, "Where the text does not decide: the MPD Patch profile" and "Where the patch examples contradict the text, the schema or each other", are the larger half of this work.

**What it does** (`tests/test_dash_json_patch.cpp` has each):

- **It works on the JSON itself.** The text has a processor "evaluate selectors directly against the JSON MPD object model" and forbids converting the MPD to XML to apply an operation (Execution Model, 1 and 2). The document is read into a tree that is changed and written out again (`json::Node`, `src/JsonDoc.h`); nothing is converted for an operation.
- **What it needs of the MPD schema comes from the table** ("The table of the MPD schema"), as the text has it ("determined by the JSON Schema (which reflects the XSD `maxOccurs`)"): which child element is an array and which a single value, by the type of its parent; which element has its text in `$value`; the type a predicate's value and a `$value` payload are coerced to. The generator and the table are unchanged: the members of a patch document are few and fixed, the text names them, and all are strings.
- **Selectors**: an absolute path from `/MPD`; child steps, of another namespace with the prefix the MPD's `$ns` gives it; a terminal `@attribute`; and one predicate a step, `[n]` counted from 1, `[@attribute='value']` or `[.='value']`, in single or double quotes. A predicate's value is coerced to what the attribute is: compared as it is with a string, as `true`, `1`, `false`, `0` with a boolean, by its value with a number (digit for digit between integers, so that none is lost beyond 64 bits), item by item with a list.
- **Everything else of RFC 5261 is refused**, each with its name in the reason: a relative path, a root other than `MPD`, `text()`, `comment()`, `processing-instruction()`, `id()`, `namespace::`, `*`, any axis written out, `//`, `.` and `..`, a second predicate on a step, a predicate that is no equality of an attribute or of `.` with a quoted value, a qualified attribute name.
- **Operations**, in the order of the `operations` array, each on the document as the ones before it left it:
  - `add`: an attribute, with `type` (`"@name"`) and `$value`; an element, with the one property named like it: appended to its array (an array's items all appended), set where the schema has a single element and the parent has none, at the beginning with `pos` `prepend`, before or after the sibling the selector names with `before` and `after`. A new member takes the place the draft recommends ("Property Ordering Recommendation"): the attributes in the schema's order, then the child elements in the schema's.
  - `replace`: an attribute's value with `$value`; an element's text with `$value`, its attributes kept; an element with a payload of its own name.
  - `remove`: an attribute, an item of an array, a whole array, a single element. `ws` is accepted, whatever it holds, and has no effect.
- **A `$value` payload is coerced** to the type of its target: a string to an integer, a number or a boolean where the type is one, a number or a boolean to a string where it is a string, a string to the items of a list. A value that is not of the type refuses the operation. An element payload is used as it is, as the text has it.
- **A refusal is of the whole patch.** The first operation that is outside the profile, or does not apply, refuses the patch: nothing is written, and a file named with `-o` is left as it was. Every operation's form and selector is read before the first operation is applied, so a selector outside the profile is what a patch is refused for whatever the operations before it would have done. The refusal names the operation counted from 1, with how many there are, its kind, its selector and the reason, and the reason's kind as one word (`selector`, `feature`, `not-found`, `out-of-bounds`, `ambiguous`, `shape`, `exists`, `payload`, `value`, `namespaces`, `result`; `dashjson::PatchRefusal`).
- **The patched document must still convert.** The JSON MPD is converted with the table before the patch (`dashjson::to_xml` with `schema_model()`), and what does not convert is no JSON MPD: status 2. After the last operation the result is converted the same way; where it no longer converts, the patch is refused, and the operation after which it stopped converting is named (the patch is applied once more with a conversion after each operation, to find it). **This is the one use of XML, after the operations and not for them, and it is no validation**: neither the MPD XSD nor the draft's JSON Schema is applied, so a patch that removes a required attribute, or brings an attribute's value of the wrong type inside an element payload, is applied. Where the conversion of the result writes more notes than that of the document did, the processor says so in a note of its own, with the notes' kind: a payload held something the converter had to choose about.
- **Numbers are written as they were read.** A number the patch does not touch comes out with the characters it had, an integer beyond 64 bits with every digit and `5.0` as `5.0`; a number in a payload likewise. Only a string coerced to a number is written anew, an integer with its digits and a double in its shortest form, as `to-json` writes them. `json::Value` (D-079) is unchanged: the patch processor has a document type of its own, which tells a long number from a string of digits by the JSON text itself.
- **Exit status**: 0 patched; 1 the patch refused; 2 what is not the subcommand's input: the command line, a file that cannot be fetched, a first argument that is no JSON MPD the converter accepts, a patch that is not JSON or is no patch document (no `operations` array, an item that is no object with one operation, an operation without `sel`).

**What it does not do:**

- **Resolve remote elements.** The text has patches apply to the resolved MPD ("Patches are designed to be applied to the **resolved** MPD"); Mirage resolves no `xlink:href` ("What is not built yet"), and the patch is applied to the document as it is given.
- **Fetch a patch.** The patch is a second argument; a `PatchLocation` is not followed, and the player does not apply patches (it plays no dynamic JSON MPD: "The player").
- **Compare the patch's `mpdId` and `originalPublishTime` with the MPD for a refusal.** A difference is a note (point 36).
- **Validate** the patch against the patch JSON Schema, a payload against the MPD's, or the result against either schema.

#### The patch examples of the text

`eval/json-mpd/run_patch_examples.py` reads, at run time, every `json` block of the part "MPD Patch Documents" from `spec/dash-json.md` of the pinned tag, validates each against the tag's patch JSON Schema with a validator of its own for the keywords that schema uses, and applies each with `mirage_mpdjson patch` to a JSON MPD written for the script; `eval/json-mpd/README.md` says how to run it and what a record holds. None of the specification's text is committed.

```
python3 -I eval/json-mpd/run_patch_examples.py --tool build/macos-headless/mirage_mpdjson \
    --cache <a directory outside the repository> --out eval/json-mpd/<run directory>
```

The record of one run is committed, `eval/json-mpd/patch-2026-12-22-1de6d41/`, made from a clean working tree. From its `summary.json`:

- The part has 13 `json` blocks: 1 patch document and 12 single operations, which hold 7 `add`, 7 `replace` and 5 `remove` operations. The text gives no MPD to apply any of them to, and none that one should leave: Mirage's results are compared with nothing.
- Against the tag's patch JSON Schema 12 are valid and 1 is not, the operation that gives `$value` a number (E1 below).
- Mirage accepts all 13 on the script's document, the one the schema refuses among them. Each changes the document, each result converts, and all 13 are valid against the tag's MPD XSD when converted.
- A patch without operations writes the JSON MPD of a vector back byte for byte, for the 412 of the 415 vectors that `to-json` converts.

**What the profile cannot be tested against.** There is no patch vector in the tag, and no document in the text to which an example is applied or which one should leave, so nothing outside Mirage says what a patch's result is: the run above shows that Mirage accepts the text's examples on a document of its own making and leaves XSD-valid documents, and no more. The reference implementation was not read (D-141, point 3) and no other implementation was run. Every kind of refusal, and the readings of the lists below as far as the next section says, are in the unit tests, whose documents and patches were written for them; none is held against anything outside Mirage.

**The unit tests.** `eval/json-mpd/tests-2026-12-22-2ff127c.txt` is their run at `2ff127c`, whose sources are those of `1de6d41`, from a clean working tree, at the first try: in the headless build 874 of 875 test cases passed and 1 skipped, 704375 assertions; without the new test cases, `'~[audio]~[dash_json_patch]~[json_doc]'`, 845 of 846 test cases passed and 1 skipped, 702131 assertions; the new ones alone, all 29 test cases passed, 2246 assertions; in the release build 875 of 876 test cases passed and 1 skipped, 704544 assertions. One test that was there before was changed: the test of the tool's help, which has the fourth subcommand.

## What is not built yet

- **Checks of a JSON MPD against the schema**: that a value has the type the schema gives it, that an array stands where the schema has `maxOccurs` above 1, that a required property is present, that at most one alternative of an `xs:choice` is there, and validation against the draft's JSON Schema. `to_xml` writes what it is given.
- **Of the MPD Patch profile**: remote elements resolved before a patch is applied, a patch fetched from a `PatchLocation`, patches in the player, and any validation of a patch, of a payload or of the patched document against a schema ("The MPD Patch profile").
- **Remote element loading**: an `xlink:href` is written to the XML and not resolved.
- **Playback of a dynamic JSON MPD**, and the other things the player does not do with one ("The player"). The inspector's DASH check runs through the same code as `mirage_dashcheck` and so converts a JSON MPD too; its panel and its exports do not say so yet.
- **The result of the measurement of parse time and size.** The harness, the script and a pilot run are committed ("The measurement of size and parse time"); the definitive run waits for the owner's confirmation of P-107: MEASUREMENT PENDING.

## Where the text does not decide

D-141, point 2: where the text does not decide, Mirage takes the reading under which every test vector of the tag converts and converts back without a change of content. The record of `eval/json-mpd/vectors-2026-12-22-954f311/` shows that the readings below do ("The evaluation"). Points 1 to 15 are of JSON to XML, the readings of work package 1, the exploratory implementation's taken over and those that direction needed besides; where the table changes one, the point says so. Points 16 to 34 are of XML to JSON. Each names the clause, by the heading it stands under in the text. Points 35 to 58, of the MPD Patch profile, have a section of their own after this one, and after it the places where the text's patch examples contradict it.

For XML to JSON one rule decides wherever the text does not: **what Mirage writes converts back, by `to_xml` with the table, to the content it was written from; what cannot be written so is refused.** A document that is not as the schema has it is therefore still converted where the JSON can hold it, with a note, and the JSON then need not be valid against the draft's JSON Schema, as the XML was not against the XSD.

1. **Attributes of elements of another namespace.**
   - Extended Form: "`attributes` (optional): An array of local names that are XML attributes (not child elements)."
   - Extension Content Reconstruction: "If the property name is in the `attributes` list, emit it as an XML attribute: `prefix:name="value"`."
   - The text shows a qualified attribute on a DASH element (`cenc:default_KID` on ContentProtection) and says nothing of an attribute of an element that is itself of another namespace, where XML documents write it without a prefix.
   - Reading: under a prefix key in an element of the DASH namespace, a listed name with a primitive value is the attribute `prefix:name`. In an element of another namespace, a listed name of that namespace with a primitive value is that element's attribute, written without a prefix.
   - What it costs: an attribute written with a prefix on such an element comes out without one, and a text-only child element whose name is in its namespace's list comes out as an attribute. The list is one per namespace and holds bare names, so no reading keeps both.
   - XML to JSON writes for this reading: an attribute without a prefix of an element of another namespace is a member of the element's object and its name goes into the namespace's list; one with the element's own prefix likewise, with a note that it comes back without the prefix. The second cost does not arise in what Mirage writes (point 26).

2. **Attribute or element, without the schema.**
   - Properties to Attributes and Elements: "For primitive values, implementations typically distinguish attributes from elements using DASH naming conventions (attributes are lower `camelCase`; elements are `UpperCamelCase`) plus a small set of known exceptions for simple-content elements."
   - The exceptions are not listed.
   - Reading: a primitive value under a name with an upper-case initial is a text-only child element, under any other name an attribute; no exception. `Title`, `Source` and `Copyright`, the MPD schema's elements of type `xs:string`, are converted without a note, any other such element with one. An object under a name without an upper-case initial is a child element, with a note.
   - With the table (`mirage_mpdjson`) the schema decides for every property the element's type declares, as the text prefers: "implementations SHOULD prefer schema-derived metadata [...] over naming conventions". The reading above remains for a property the type does not declare and for an element the schema has no type for.

3. **An array of primitives: a list, or repeated elements.**
   - Properties to Attributes and Elements: "**Array properties**: Each array item becomes a child element occurrence."
   - Type Serialization: "**Arrays** (for list types): Items are joined with a single space character."
   - Which arrays are lists is the schema's to say.
   - Reading: an array whose items are all primitive, under an attribute's name, is one attribute with a space between its values; under an element's name, one text-only element per item. An empty array is an empty attribute, or no element. An array as `$value` is the element's text, joined the same way.

4. **The order of child elements.**
   - Sibling Order of Distinct Child Elements: "Since the JSON specification does not define ordering for object properties, this sibling order between different element types cannot be guaranteed."
   - Conforming JSON-to-XML Converter: "Produces XML output that validates against the MPD XSD."
   - The text does not say that the converter must put the elements back into the schema's order, though the second clause needs it.
   - Reading: with the table (`mirage_mpdjson`), the order of the type's content model; the elements of other namespaces at the type's `xs:any`, grouped by namespace in the order of the JSON text, or after every declared element where the type has no `xs:any`; what the type does not declare last. Elements of one name keep the order of their array. Without the table (`mirage_dashcheck`, `mirage_crosscheck`), the order of the JSON text's members. See "Two models".

5. **Where the text of mixed content goes.**
   - Text Content: "**Mixed content**: Text goes in `$value` alongside child elements."
   - Reading: the text is written first, before every child element, with no white space added.

6. **The fixed XLink attributes.**
   - JSON Representation of XLink Attributes: "If present, they SHALL have their fixed values. A conforming JSON-to-XML converter SHALL reconstruct these fixed values when converting back to XML regardless of whether they appear in the JSON."
   - Conforming JSON-to-XML Converter: "the converter SHOULD reconstruct them with their XSD-defined fixed values to produce XSD-valid output."
   - The two clauses differ in strength, and neither says on which elements.
   - Reading: the first. An element of the DASH namespace that has an `href` under the XLink prefix key and lacks `type` or `show` gets `xlink:type="simple"` and `xlink:show="embed"`, with a note; an element without an `href` gets nothing; a `type` or `show` with another value is refused. Without the schema both are added to every such element, also to one whose type the XSD gives only one of the two. With the table each is added only where the element's type fixes it: an InitializationSet gets `xlink:type` alone, an element whose type has no XLink attributes neither.
   - What it costs: the JSON of what came back is not the first JSON where the attributes were added, for 20 of the tag's vectors (`eval/json-mpd/vectors-2026-12-22-954f311/summary.json`, `json_fixpoint`).
   - The text writes the key as `"xlink"`. Reading: the key is whatever prefix `$ns` gives the XLink namespace.

7. **A `$ns` below the root.**
   - Namespace Reconstruction: "Nested `$ns` objects are invalid input. Implementations MAY emit a warning and ignore nested `$ns` declarations."
   - Reading: ignored, with a note, and not refused.

8. **The namespace patterns to refuse, seen from the JSON.**
   - Summary of Rejected Patterns: "The following XML namespace patterns are rejected during XML-to-JSON conversion".
   - The text states them for the other direction. A JSON MPD can still hold a registry that no conversion under those constraints would have written.
   - Reading: such a registry is refused.
     - One prefix for two namespace URIs (prefix rebinding).
     - One URI with two prefixes, or with two `defaultNs` entries: `$ns` is an object keyed by the URI, so this is a key given twice, which the JSON reader refuses.
     - A prefix that is `$ns` or `$value`.
     - A prefix that names a DASH property "at the same object level where the prefix key would appear": this needs the schema's names. Without them it is refused where it shows, which is where the value under the prefix key is not an object (an attribute's value, an array of elements); a prefix equal to the name of a DASH element that holds one object, and a `defaultNs` prefix equal to a DASH name, are then not caught.
     - With the table: a key that is a prefix and also a property of the element's type is that property if it is an attribute and the value a primitive (the prefix key does not "appear" at that level), and is refused otherwise. A `defaultNs` prefix that is an attribute or element name of any type of the schema is refused: for it the text has no "same object level" ("SHALL NOT collide with any DASH element name, DASH attribute name").
   - Besides, and without a clause: the DASH namespace as an entry of `$ns` (the text: "The DASH `xmlns` declaration is not included in the JSON output"), the prefix `xmlns`, a prefix or a name that cannot be an XML name, and an entry that is neither a prefix nor an object with one are refused; a member of an entry other than `prefix`, `attributes` and `defaultNs` is ignored, with a note.

9. **What stands under a `defaultNs` prefix key.**
   - Default Namespace Redeclaration: "In JSON, the element's local name (`pro`) is used as a synthetic prefix".
   - Under any other prefix key stands an object of that namespace's attributes and elements. The text's example has the element's own content there, and no sentence says so.
   - Reading: the value is the element itself: an object is its content, an array one element per item, a primitive its text. The element is written without a prefix, with `xmlns="…"` on it, and its child elements of the same namespace without a prefix.

10. **Content of a second namespace inside an element of another namespace.**
    - Extension Content Representation: "**Children within extension content inherit the namespace.** Nested extension elements do not repeat the prefix in their JSON key names."
    - Reading: inside such an element, a key that is the prefix of a different namespace, with an object or an array as its value, is that namespace's content, as it would be in a DASH element. With a primitive value, or when it is the element's own prefix, the key is a name of the element's own namespace: its attribute if the namespace's list has it and the value is primitive, else its child element.
    - What it costs: a child element named like another namespace's prefix is read as that namespace.

11. **`xml:` attributes, and the namespaces of attributes.**
    - Extension Content Reconstruction: "For well-known attribute namespaces (XLink, XSI), all primitive values default to attributes."
    - The text says nothing of `xml:lang` or `xml:base`.
    - Reading: the XML namespace may be an entry of `$ns` with the prefix `xml`, and only with it. It is never declared in the XML, and like XLink and XSI every primitive value under its key is an attribute.

12. **Values the text does not name.**
    - Properties to Attributes and Elements: "**Primitive properties** (string, number, boolean)".
    - Reading: `null` and an array inside an array have no counterpart and are refused, each with its place.

13. **Numbers.**
    - Type Serialization: "**Integers and numbers**: Converted to decimal string representation."
    - Types Are Coerced: "Implementations MAY lose numeric precision for sufficiently large values".
    - Reading: none is lost for integers. An integer literal of any length is written digit for digit; for that the JSON reader got an option that keeps an integer beyond 64 bits as its text (`json::BigIntegers::AsText`). A number with a fraction or an exponent is written as the shortest text that reads back as the same double, so `7.500` comes out as `7.5` and `1e21` as `1e+21`. A number beyond the range of a double that is not an integer literal is not JSON to the reader.

14. **An `xlink` property without the XLink namespace.**
    - JSON Representation of XLink Attributes: "The XLink namespace MUST be declared in the root `$ns` property whenever any element carries an `"xlink"` property".
    - The text does not say what a converter does with a document that breaks this.
    - Reading: refused. Any other object under a name without an upper-case initial that is no declared prefix is a child element with a note (point 2), as the text has it: "For DASH namespace content, objects/arrays are always child elements."

15. **What XML cannot hold.** No clause. A property name that cannot be an XML name, the name `xmlns`, and a string with a character XML 1.0 excludes are refused, each with its place.

16. **A root that is not `MPD` of the DASH namespace.**
    - Root Element: "The XML root element `<MPD>` becomes the root JSON object."
    - Reading: any other root is refused: an `MPD` in no namespace or in another, and another element of the DASH namespace. A prefix for the DASH namespace is as good as the default namespace.

17. **The white space of a value.**
    - Simple Types, the note: "The built-in XSD types used in the MPD (such as `xs:string`, `xs:anyURI`, and `xs:token`) carry implicit whitespace rules that are already applied by the XML parser before the value reaches the converter."
    - A parser that does not validate applies none of them; pugixml normalises attribute values as XML 1.0 has it for any parser and no more.
    - Reading: the converter applies the whiteSpace facet of the value's type: collapse for every type but `xs:string` and its restrictions, which keep the value as written. So the text of a `BaseURL` (`xs:anyURI`) loses the line breaks around it, a `Title` (`xs:string`) does not.

18. **A value that is not of its type.**
    - Type Coercion: "String values matching XSD integer types are parsed to JSON integers"; Types Are Coerced maps `xs:double` and `xs:float` to `number`.
    - The text has no rule for a value that does not match, and none for `INF`, `-INF` and `NaN`, which XML Schema allows and JSON has no number for.
    - Reading: it stays a string, as its facet leaves it, with a note; so does a number beyond the range of a double. It comes back as it was. In the tag's vectors: `INF` twice in one vector, and one `xs:unsignedLong` attribute that is no integer (`eval/json-mpd/vectors-2026-12-22-954f311/notes.tsv`).

19. **The form of a number.**
    - Type Coercion: "`availabilityTimeOffset=\"5.0\"` becomes `5.0`"; Types Are Coerced: "Implementations MAY lose numeric precision for sufficiently large values".
    - Reading: an integer is written with its digits, without `+` and leading zeros, of any length: none is lost. An `xs:double` or `xs:float` is written as the shortest text that reads back as the same double: `5.0` is written `5`, which is the same JSON number, and `7.500` is written `7.5`.
    - What it costs: the form, not the value. `5.0` comes back as `5`; the structural comparison counts it as equal by type.

20. **Attributes of the XML Schema Instance namespace other than the two the text names.**
    - Attributes: "`xsi:schemaLocation` and `xsi:noNamespaceSchemaLocation` (XML Schema Instance attributes have no meaning in JSON)"; Stripped Namespaces: "The following namespaces are stripped during conversion and do not appear in the JSON output".
    - Reading: the namespace is stripped whole, its declaration with it. The two named attributes go without a note, any other (`xsi:type`, `xsi:nil`) with one.

21. **Content the schema does not declare.**
    - Conforming XML-to-JSON Converter: "Produces JSON output that validates against the DASH MPD JSON Schema." The text states no condition on the input and no rule for input that is not valid against the XSD.
    - Reading, by the rule above:
      - An attribute its element's type does not declare is a string member, with a note. (Attributes: "XML attributes map to properties on the enclosing JSON object.")
      - An element of the DASH namespace its parent's type does not declare is converted without types, with a note: its attributes strings, its child elements by the same rule, once a value and more than once an array. Its text alone is a string under a name with an upper-case initial and an object with `$value` under any other, since `to_xml` reads a string under such a name as an attribute (point 2).
      - An element that stands more than once where the schema allows one is an array, with a note. (Child Elements: "Singleton elements [...]: The property value is the element's JSON representation directly (not wrapped in an array).")
      - Text in an element whose type has none is `$value`, with a note.
      - A text-only element (`Title`) with an attribute or a child element is an object, with a note.
    - Refused, because no JSON converts back to it: an attribute the type does not declare whose name has an upper-case initial (it would come back as a child element) or is a declared prefix; an element the type does not declare whose name is a declared prefix, or is an attribute of the type; an attribute named like a child element of the type.

22. **The text of mixed content, XML to JSON.**
    - Text Content: "**Mixed content**: Text goes in `$value` alongside child elements."
    - Reading: every run of text of the element joined, as written; no `$value` when that is white space alone. Where there are child elements too, a note says that the text comes back as one text before them (point 5).

23. **How many elements of another namespace.**
    - Extension Content Representation: "**Object and array values are always child elements.**"; Repeated Elements Are Arrays: "consumers can always expect an array".
    - The text gives no cardinality for an element without a schema.
    - Reading: an element that stands once under its parent is its value, one that stands more than once an array of them.
    - What it costs: the shape of a value depends on the document, not on the name.

24. **The values of another namespace's content.**
    - Extension Content Representation: "Only primitive (string/number/boolean) values need the `attributes` list for disambiguation."; Child Elements: "**Empty elements** [...]: Represented as an empty object `{}` for complex types".
    - Reading: every value is a string; nothing is coerced without a schema. An element with text alone is a string, as written; an empty element, and one whose text is white space alone, is `{}`; an element with attributes or child elements is an object, with its text in `$value` unless that is white space alone.

25. **Namespace declarations that are not used, and the DASH namespace with a prefix.**
    - Document-Wide `$ns`: "all namespace declarations found at any depth in the XML document are hoisted to the root `$ns`. If this hoisting would cause a conflict (see below), the converter SHALL reject the document."
    - Reading: a declaration is hoisted whether or not anything uses it, and a conflict between two unused ones refuses the document. Declarations of the DASH namespace and of the XML Schema Instance namespace are not hoisted; an element written with a prefix for the DASH namespace is an element of the DASH namespace.

26. **A text-only element named like an attribute of its namespace.**
    - Why the `attributes` List Is Needed: "In JSON, both are represented as `\"default_KID\": \"value\"` and `\"pssh\": \"value\"` - plain string properties. The `attributes` list resolves this ambiguity by explicitly declaring which names are attributes."
    - The list is one per namespace. A name that is an attribute in one place and a text-only element in another is in the list, and the element's string would be read back as the attribute.
    - Reading: such an element is written as an object with its text in `$value`: an object is always a child element. The same for a text-only element of XLink or of the `xml` namespace, whose every primitive value is an attribute (point 11).

27. **One key for two things.**
    - Extension Content Representation: "**All extension content is grouped under the prefix key.**"
    - The Summary of Rejected Patterns does not name these, and no JSON holds both.
    - Reading: refused, each with its place: an attribute and a child element of one name of another namespace on one parent (`ext:id="1"` and `<ext:id>`), or of one element of another namespace; an element or attribute of an element of another namespace named like the prefix of a second namespace, unless its value is a string, which `to_xml` reads as the element's own (point 10); an element that declares a default namespace and stands beside a member of its name.

28. **What has no key.**
    - Extension Content Representation: "**Children within extension content inherit the namespace.**"; The DASH Namespace: "Elements and attributes in this namespace appear as plain properties without any prefix or namespace marker."
    - Reading: refused: an element in no namespace (`xmlns=""`); an element of the DASH namespace inside an element of another namespace; an attribute qualified with the DASH namespace, which is not the attribute without a prefix.

29. **A namespace used with a prefix and as a default, and the scope of the `defaultNs` constraints.**
    - Unique Prefix Binding: "each namespace URI SHALL map to exactly one prefix"; Constraints on `defaultNs` Usage: "The synthetic prefix (the element's local name) SHALL NOT collide with any DASH element name, DASH attribute name, reserved property name (`$ns`, `$value`), or any other declared prefix in the same document."
    - Reading: a namespace that is declared with a prefix and also stands as `xmlns="…"` on an element is refused, like two prefixes for it. The name of an element that declares a default namespace must not be an attribute or element name of any type of the schema, wherever it stands; an ordinary prefix must not be a property of the type of an element it is used in (No Prefix Collision: "at the same object level where the prefix key would appear"), and may be one elsewhere. An element without a prefix inside an element of the same default namespace declares nothing new.

30. **`xlink:type` and `xlink:show` with another value, XML to JSON.**
    - JSON Representation of XLink Attributes: "If present, they SHALL have their fixed values."
    - Reading: refused on an element of the DASH namespace, as the JSON side refuses it (point 6). Present with their fixed values they are kept: the text lets them be omitted ("MAY be omitted"), and Mirage omits nothing that was there.

31. **A document type declaration.**
    - Root Element: "The XML declaration and processing instructions are discarded." The text says nothing of a DTD.
    - Reading: refused. pugixml reads no DTD, so an entity it declares would stay unexpanded and be taken for text. Comments and processing instructions are dropped, as the text has it.

32. **Where `$value` and the other namespaces' groups stand among the members.**
    - Property Ordering Recommendation: "1. `$ns` [...] 2. XML attributes (in schema definition order) 3. Child elements (in schema definition order)".
    - Reading: `$ns`; `$value`; the attributes the type declares, in the schema's order, inherited ones first; those it does not; the child elements the same way; then a member for each other namespace the element has content of, those with a prefix before the elements that declare a default namespace. The order carries nothing: `to_xml` does not read it.

33. **A union type.** The text names one that the schema of the tag does not have ("The table of the MPD schema"). Reading: a value is of the first member type it is a value of, and stays a string, with a note, if it is of none.

34. **`UTCTiming` and `ServiceDescription`.** The text lists `UTCTiming` among the arrays; the schema of the tag makes both names an array under one parent and a single value under another ("The table of the MPD schema"). Reading: the schema's, by the parent's type.

## Where the text does not decide: the MPD Patch profile

Points 35 to 58 are of the part "MPD Patch Documents", with what the conformance clauses and the part on remote elements say of patches. D-141's rule for a place the text leaves open, the reading under which every test vector converts and converts back, has nothing to hold on to here: the tag has no patch vector. The rule taken instead is the conservative one: **what the text gives no meaning to is refused, and a refusal is of the whole patch.** Each point names the clause by the heading it stands under, says what the text does not say, and gives Mirage's reading; where a small input shows the question, it is given. The inputs are written for this list. `tests/test_dash_json_patch.cpp` has each of them or one like it, on a document of its own, but for the input of point 43, which was tried by hand. It has a case of every reading but these: a predicate on a property the schema does not declare (point 40); a value predicate on an element whose `$value` is a list (point 41); and point 58, which is of what Mirage does not do. Where RFC 5261 is quoted, it is for what the mechanism this part profiles says; the draft does not say that it applies where the draft is silent.

35. **An operation that does not apply.**
    - Index Conversion: "If the resulting index is out of bounds, the processor SHALL reject the operation with an error."
    - Attribute Predicates and Type Coercion: "If the coercion fails (e.g., `[@id='abc']` against an integer property), no elements match."
    - Unsupported Selector Constructs: "When a patch document contains an operation with an unsupported selector, the processor SHALL reject the **entire patch document** without applying any operations (atomic failure)."
    - The text states the atomic failure for a selector outside the subset and for an unsupported RFC 5261 feature (Conforming JSON MPD Patch Processor, 3). For an operation whose selector is in the subset and names nothing (a position beyond the array, a predicate no element satisfies, a property that is not there), it says that the operation is rejected, or says nothing, and not what becomes of the operations before it, which are applied by then, and of those after it.
    - Input: `{"operations": [{"remove": {"sel": "/MPD/@minimumUpdatePeriod"}}, {"remove": {"sel": "/MPD/Period[9]"}}]}` on an MPD with one Period: is `minimumUpdatePeriod` gone?
    - Reading: the whole patch is refused and nothing is applied, as for an unsupported selector. RFC 5261, section 5: "once a particular patch operation fails, it is an error condition and processing of further patch operations is hardly sensible."

36. **The patch's `mpdId`, `originalPublishTime` and `publishTime`.**
    - Patch Schema: "The root type is `PatchType`." The patch schema requires the three, and the Complete Example has them. The part says nothing else of them: not that a processor compares `mpdId` with the MPD's `id` or `originalPublishTime` with its `publishTime`, not what it does when they differ, and not whether `publishTime` becomes the MPD's (the Complete Example changes `/MPD/@publishTime` with an operation of its own).
    - Reading: none is compared for a refusal and none is applied to the MPD. A patch without them is applied, with a note; a `mpdId` that is not the MPD's `id`, or an `originalPublishTime` that is not its `publishTime`, compared as strings, is a note. Each must be a string where it is there. Refusing on a difference is the owner's to choose ("Open questions").

37. **An item of `operations` that is none of the three, and an array without items.**
    - Patch Operations: "The operations array contains `add`, `remove`, and `replace` operations. Each item in the array is an object with exactly one property whose key identifies the operation type."
    - Repeating Choice Mapping lists a fourth alternative of an item, "extension object (xs:any from other namespaces)", and the patch schema has it: any object without one of the three keys. Execution Model, 4: "SHALL reject a patch document that uses selectors or operations outside the supported subset defined in this section."
    - The text does not say whether an extension item is such an operation, or is passed over.
    - Input: `{"operations": [{"remove": {"sel": "/MPD/Period[2]"}}, {"ext:move": {"sel": "/MPD/Period[1]"}}]}`.
    - Reading: refused, as an operation outside the profile; an item with one of the three keys and another property is no patch document (status 2). An empty `operations` array, which the patch schema forbids (`minItems`), is applied with a note: nothing is changed.

38. **A predicate on a single element.**
    - Array Elements vs. Singletons: "These are direct object properties; no positional predicate is needed or permitted."
    - Supported Selector Subset: "`[@id='p1']` | Find array element where property matches value"; "`[.='value']` | Match `$value` property of simpleContent array elements".
    - The text forbids the positional predicate on a single element and speaks of the other two for array elements; it does not say whether they may stand on a single one. Its own example of a value predicate on a plain-text element, `Title`, is a single element (E5).
    - Input: `/MPD/Period[1]/AdaptationSet[1]/SegmentTemplate[@timescale='90000']`.
    - Reading: an attribute or a value predicate on a single element tests that element, and one it does not satisfy names nothing. A positional predicate on a single element is refused, `[1]` too, which XPath takes for the element itself: a selector an XML patch may hold is refused here.

39. **A step through an array without a predicate.**
    - Array Elements vs. Singletons: "A selector step targeting an array element without a predicate selects the **entire array** (valid only for `remove` operations)."
    - This says what such a step is as the last one. It does not say what `/MPD/Period/AdaptationSet[1]` is, where the step is not the last: in XPath the first AdaptationSet of every Period, which is an error under RFC 5261 only when that is more than one node (E3 has the sentence).
    - Reading: refused, also where the array has one item. As the last step of an `add` or a `replace` it is refused too ("valid only for `remove`").

40. **The type a predicate's value is coerced to.**
    - Attribute Predicates and Type Coercion: "the processor SHALL coerce the predicate's string value to the JSON type of the target property before comparison", with a table of `integer`, `number`, `boolean` and `string`.
    - Not said: whether "the JSON type of the target property" is the schema's or that of the value the document holds, which differ where the document is not as the schema has it and for a property the schema does not declare; what the type of a list is, which is an array in JSON (`audioSamplingRate`); and how far "Parse predicate value as integer" goes.
    - Reading: by the value in the document. A string is compared as it is; a boolean with `true` and `1`, `false` and `0`; a number by its value, digit for digit where both are integers, and only with an integer where the schema's type is one (`[@id='1.0']` does not match the `id: 1` of an AdaptationSet); an array item by item with the predicate's value split at white space.
    - What follows from the clause itself, and is no choice of Mirage's: the comparison is no longer the string comparison of the XML patch. `[@id='01']` matches `id: 1`, and in Mirage so does `[@id='+1']`; and `[@id='1']` matches an AdaptationSet written `id="01"` in the XML form, which the same selector does not match there.

41. **What a value predicate compares, and as what.**
    - Value Predicates: "For simpleContent elements (e.g., `BaseURL`, `Location`): the predicate compares against the `$value` property."; "For plain-text elements (e.g., `Title`): the predicate compares against the string value itself."
    - Not said: whether the value is coerced as an attribute predicate's is (the MPD schema has elements whose `$value` is a list, an array in JSON), and what the predicate is on an element that has neither.
    - Reading: coerced as in point 40; the text of mixed content, which is in `$value`, is compared like any other; an element without `$value` that is no string satisfies no value predicate.

42. **Names of other namespaces in a selector.**
    - Supported Selector Subset, the grammar: "element-name = QName        ; unqualified for DASH namespace, prefixed for extensions" and "attr-name    = NCName"; the table: "Child element step | `Period`, `AdaptationSet` | Access named property on current object".
    - Extension Content Representation: "**All extension content is grouped under the prefix key.**", "**Children within extension content inherit the namespace.** Nested extension elements do not repeat the prefix in their JSON key names."
    - MPD Patch Updates: "**Patch operations that modify an element's `xlink` property** (e.g., changing the `href`) invalidate any previously resolved content."
    - Not said:
      - (a) which document binds a prefix. The patch schema gives a patch document a `$ns` of its own, and the part never names it. RFC 5261, section 4.2.1: "If it does use a prefix, the prefix must be looked up in the diff document namespace declarations."
      - (b) which property a prefixed step accesses: the element is not a "named property on current object" but a member of the object under the prefix key, and inside an element of its own namespace a member without the prefix.
      - (c) how a selector names an element that declares a default namespace (`defaultNs`), whose key is its own name.
      - (d) whether an element of another namespace is an array: it has no schema (point 23).
      - (e) how a selector names an attribute of another namespace. `attr-name` is a name without a prefix, so no selector of the grammar names `xlink:href` or the `cenc:default_KID` of the text's own example, and the text's `type` is `"@attr-name"`; the patch schema's pattern for `type` admits a prefix. The part on remote elements speaks of patches that change an `href`, and does not say with which selector.
    - Input: `/MPD/Period[1]/AdaptationSet[1]/ContentProtection[1]/cenc:pssh`, and `/MPD/Period[1]/@xlink:href`.
    - Reading:
      - (a) a prefix is the MPD's: the key the JSON MPD has. A patch's own `$ns` must agree with the MPD's: every namespace it lists is in the MPD's `$ns` with the same prefix, or the patch is refused. Its `attributes` and `defaultNs` are not read.
      - (b) in an element of the DASH namespace, `p:name` is the member `name` of the object under the key `p`; inside an element of the namespace of `p`, the member `name` of that element; a step without a prefix inside an element of another namespace names nothing. A scalar under a name the namespace lists as an attribute is no element.
      - (c) refused.
      - (d) by the document: an array takes the predicates of an array; a single value takes `[1]`, and the two other predicates test it.
      - (e) a qualified attribute name is refused, as a last step, in a predicate and in `type`: the grammar is taken as it stands. An attribute of an element of another namespace is named without a prefix where the namespace's `attributes` list has it (`.../cenc:pssh/@kind`, where `kind` is in the list). An `xlink` property is changed by replacing the element that has it.

43. **Content of a namespace the MPD does not declare.**
    - Unsupported Selector Constructs: "`namespace::*` | Namespace nodes have no JSON equivalent; `$ns` is structural metadata, not patchable content."
    - Conforming JSON MPD Document, 3: "Extension content (under namespace prefix keys) is properly declared in `$ns`."
    - A payload with content of a namespace the MPD's `$ns` lacks, or with an attribute its `attributes` list lacks, leaves a document that is not conforming, and the text has no operation that changes `$ns`. RFC 5261, section 4.2.3, has the processor see to it: "The agent processing the diff document MUST ensure that the target document also contains the same namespace declaration."
    - Input: `{"add": {"sel": "/MPD/Period[1]/AdaptationSet[1]", "ContentProtection": {"schemeIdUri": "urn:example", "ext": {"key": "AAAA"}}}}` on an MPD whose `$ns` has no prefix `ext`.
    - Reading: `$ns` is never changed. The payload is used as it is; the converter then takes `ext` for a child element of the DASH namespace and says so, and the processor notes that the patched document converts with more notes than the document did. It is not refused: an element payload is not checked against the schema (point 54).

44. **`add` of an attribute the element has, or its type has not.**
    - `add` Operation: "When `type` is present and starts with `@`, the operation adds a new attribute (primitive property) to the target element. The `$value` carries the value, coerced to the JSON Schema type of the target property." Its effect is given as an assignment, `mpd.mediaPresentationDuration = 'PT3600S'`.
    - The sentence has "a new attribute", and the effect an assignment that would as well overwrite one: the text does not say what an `add` of an attribute that is there does. Nor what the type of a property is that the element's type does not declare.
    - Reading: refused where the element has the attribute (`replace` changes it), and where its type does not declare it.

45. **`type` that does not begin with `@`, and `pos` beside `type`.**
    - `add` Operation: "When `type` is present and starts with `@`". The patch schema's pattern for `type` also admits `namespace::` and a prefix; the table of unsupported features names "`namespace::*` selectors" and no `type`.
    - Reading: a `type` with `namespace::`, with a prefix, or without `@` is refused. `pos` beside `type` is refused: an attribute has no position (RFC 5261, section 4.3, of `pos`: "It is not used when adding attributes or namespaces.").

46. **`add` of an element that is a single value, and into a parent that has no array yet.**
    - `add` Operation: "When `sel` targets a parent element and no `pos` is specified, the new element is appended to the end of the target array." The effect is `mpd.Period.push(...)`.
    - The text speaks of arrays. It does not say what the `add` of a `SegmentTemplate` to an AdaptationSet is, nor of a `Location` to an MPD that has none, where there is no array to push to.
    - Reading: a single element is set where the parent has none, and refused where it has one (`replace` changes it); an array is made where the parent has none.

47. **`pos`.**
    - `add` Operation: "When `pos` is `"before"` or `"after"`, `sel` identifies a sibling element. The new element is inserted before or after the sibling in the parent array. When `pos` is `"prepend"`, `sel` identifies the parent element and the new element is inserted at the beginning of the target array."
    - Sibling Order of Distinct Child Elements: "this sibling order between different element types cannot be guaranteed."
    - Not said: what `before` and `after` are where the payload is of another name than the sibling, which an XML patch may well hold and where the JSON has no order to place it in; and where the sibling is a single element.
    - Input: `{"add": {"sel": "/MPD/Period[1]", "pos": "before", "BaseURL": {"$value": "https://example.com/"}}}`.
    - Reading: the payload must be of the sibling's name, and is refused otherwise; beside a single element of the schema it is refused; `prepend` with a single element is as without `pos`.

48. **More than one payload property.**
    - `add` Operation: "The payload property name identifies the element type and its value is the element content in MPD JSON form."
    - The patch schema admits any number of further properties in an `add` and in a `replace` (`additionalProperties`), where the patch XSD has any number of nodes in an `add` and at most one in a `replace`. The text describes one.
    - Reading: exactly one, in both; none, with no `$value`, is refused too.

49. **`$value` in an `add` without `type`.**
    - `add` Operation, the table: "`value` | scalar | No | Scalar value for attribute or `simpleContent` target". No sentence says what an `add` does with a scalar for a `simpleContent` target.
    - Reading: refused. An element's text is changed with `replace`.

50. **`replace`: the payload's name, a target that is not there, and the root.**
    - `replace` Operation: "Replaces an attribute value or element identified by `sel`."; "When `sel` targets an element (not an attribute), the payload is a replacement JSON object conforming to the element's schema type." The one example names the payload like the element.
    - Root Element (of selectors): "the `/MPD` segment is consumed during selector parsing and does not correspond to a property access."
    - Not said: whether the payload's name must be the element's; what an array as the payload is; what a `replace` of an attribute that is not there does; and whether `/MPD` can be replaced or removed, the root object having no property name a payload could carry.
    - Reading: the payload is named like the element and is one value, an object or, for a text-only element, a scalar; an attribute that is not there is not replaced; the root is neither replaced nor removed.

51. **The targets of `$value`.**
    - Payload Type Coercion: "If a `$value` payload targets a `simpleContent` element (e.g., `BaseURL`, `PatchLocation`), the value is assigned to the `$value` property of the target object, not to the object itself. The processor identifies `simpleContent` targets by consulting the JSON Schema: if the target element's schema defines a `$value` property, the replacement is applied to `$value`."
    - `replace` Operation, the table: "`$value` | scalar | No | Replacement scalar value (for attributes / text)".
    - Not said: what `$value` is for a text-only element, which is a string and has no `$value` property; and for an element whose type has no text.
    - Reading: a text-only element's string is replaced by the value; where the schema gives the element a `$value` (simple content, and the mixed content of an Event) the value goes there and the other members stay; an element whose type has no text takes no `$value` and the operation is refused. An element of another namespace: its string, or its `$value` where it is an object.

52. **The coercion of `$value`.**
    - Payload Type Coercion, the table: "`integer` | Parse as integer; reject if not integral | `9` or `"9"` → `9`"; "`boolean` | `true`/`"true"`/`"1"` → `true`; `false`/`"false"`/`"0"` → `false`"; "`string` | Use value as-is (or convert to string)"; "`number` | Parse as number".
    - Payloads Are JSON, Not XML: "Use `$value` with a scalar value (string, number, or boolean)."
    - Not said:
      - a target of a list type, an array in the mapping, when `$value` is a scalar. The MPD schema has attributes of list types and elements whose `$value` is one.
      - whether `5.0` and `1e3`, JSON numbers that are integral, are integers; whether the numbers `1` and `0` are booleans; which string a number becomes for a string target; what `INF` is for an `xs:double`.
    - Reading: for a list, a string is split at white space and each item coerced, a number or a boolean is a list of one, and an array as `$value` is refused, being no scalar. An integral JSON number is an integer, up to the largest that every double below it holds exactly; a string must be an integer's digits (`"9.0"` is refused). A number is no boolean. A number given for a string is the characters the patch wrote; a boolean, `true` or `false`. `INF`, `-INF` and `NaN` for a double stay strings, as `to-json` writes them (point 18). White space around a string that becomes a number or a boolean is dropped; a string for a string target is kept as it is.

53. **An array that `remove` empties.**
    - `remove` Operation: the effects are `mpd.Period = mpd.Period.filter((p) => p.id !== 'old')` and `.SegmentTimeline.S.splice(0, 1)`, which leave an empty array when the last item goes. The conversion from XML writes a property for an element that is there, and so never an empty array.
    - Reading: the array stays, empty, as the effects leave it; it converts to no element, and a later `add` fills it. Removing the whole array (a step without a predicate) or a single element removes the property; the object under a prefix key goes with its last member.

54. **Whether the processor checks a payload and the result.**
    - Conforming JSON MPD Patch Processor, 7: "After successful application of all operations, the resulting JSON MPD SHALL be a conforming JSON MPD document".
    - Payload Type Coercion: "the object is used as-is and SHALL conform to the JSON Schema for that element type."
    - The text does not say that the processor verifies either, nor what it does with a result that is not conforming, the operations being applied by then.
    - Reading: an element payload is used as it is, and only its outer shape is held against the schema: an object for an element of a complex type, a scalar for a text-only one, an array only where the schema has an array, and a name the parent's type declares. The result must convert with the table (`to_xml`), or the whole patch is refused; it is not validated ("The MPD Patch profile").

55. **"XML fragment payloads".**
    - Unsupported RFC 5261 Features: "A conforming processor SHALL reject patch documents that require these features." with "XML fragment payloads | Payloads MUST be native JSON. `$value` is never parsed as XML."
    - A processor that never parses `$value` as XML cannot tell markup from text that holds `<`, and the text does not say by what a patch that "requires" a fragment is known.
    - Input: `{"replace": {"sel": "/MPD/ProgramInformation[1]/Title", "$value": "<b>live</b>"}}`.
    - Reading: no string is refused for what it looks like. `$value` is text, and the Title above is then the eleven characters. Markup given for an element that has no text is refused for that (point 51).

56. **`ws`.**
    - `remove` Operation: "the `ws` attribute SHALL be accepted for compatibility but SHALL have no effect on the JSON operation. Processors MUST NOT reject a patch that includes `ws`."
    - The patch schema allows `before`, `after` and `both`. The text does not say whether a `ws` of another value, or of another kind than a string, is "a patch that includes `ws`".
    - Reading: in a `remove`, `ws` is accepted whatever it holds. Any other property beside `sel` in a `remove` is refused.

57. **How a selector is written.**
    - Supported Selector Subset: "**Grammar (informational).** The supported selectors conform to this simplified production (not all valid RFC 5261 XPaths are accepted)".
    - Root Element: "All selectors MUST begin with `/MPD`."
    - The table of constructs is the normative part and the grammar is informational. Between them is not said: white space inside a predicate, which XPath allows; `child::Period`, the child axis written out, when "Only forward child-axis navigation is supported"; `/MPD[1]`; and a quote inside a predicate's value.
    - Reading: the grammar is the subset. No white space but in a value; no axis written out; no predicate on the root step; a value ends at the first quote of its kind, and every other character in it is the value's, `/` and `]` too.

58. **What a patch is applied to.**
    - MPD Patch Updates: "Patches are designed to be applied to the **resolved** MPD - that is, the MPD as it exists in the client's working memory after all applicable remote element resolutions have been performed."
    - The text does not say what a processor that is no client, and has resolved nothing, applies a patch to.
    - Reading: to the document it is given. Mirage resolves no remote element ("What is not built yet").

## Where the patch examples contradict the text, the schema or each other

Each of these is in the text of the tag as it stands, `spec/dash-json.md`, and is named by the heading it stands under. For each: the two places, a small input on which they differ, and what Mirage does. E1 is the one a committed record shows (`eval/json-mpd/patch-2026-12-22-1de6d41/`); the others are read from the text and the schemas, which are not committed.

- **E1. `$value`: a string, or a value of its native type.**
  - Execution Model, 3: "The `$value` property is always a plain string value." The patch schema gives `$value`, in `add` and in `replace`, the type `string`.
  - Payloads Are JSON, Not XML: "Use `$value` with a scalar value (string, number, or boolean)." The example under "Replacing an attribute on a deeply nested element" has `"$value": 9`, and the note below it: "`$value` is `9` (integer), not `"9"` (string). In the JSON patch model, producers SHOULD use the native JSON type matching the schema."
  - Conforming JSON MPD Patch Document, 1: "It validates against the DASH MPD Patch JSON Schema".
  - So that example of the text is not valid against the patch schema, and a producer that follows the SHOULD writes a patch that is not conforming. In the record, of the 13 examples of the text 12 are valid against the patch schema and this one is not, its first failure at `#/$defs/replace/properties/$value/type` (`examples.tsv`, the example at line 2148); Mirage accepts all 13.
  - Input: `{"replace": {"sel": "/MPD/Period[1]/AdaptationSet[1]/@id", "$value": 9}}`.
  - Mirage: takes a string, a number or a boolean, and coerces it (point 52).

- **E2. `value`, or `$value`.**
  - `add` Operation, the table of properties: "`value` | scalar | No | Scalar value for attribute or `simpleContent` target".
  - The paragraph below it ("The `$value` carries the value"), every example, the table of `replace` and the patch schema: `$value`.
  - Input: `{"add": {"sel": "/MPD", "type": "@mediaPresentationDuration", "value": "PT1H"}}`, which by the table gives the attribute its value and by the rest gives it none.
  - Mirage: `$value`. A property `value` is an element payload's name like any other, and the input above is refused.

- **E3. The first element that satisfies a predicate, or every one.**
  - Array Elements vs. Singletons, the table of the path's resolution: "`/Period[@id='1']` | `.Period.find(p => p.id === '1')`", the first.
  - `remove` Operation, "Removing an array element": `mpd.Period = mpd.Period.filter((p) => p.id !== 'old')`, every one.
  - RFC 5261, section 4.1, has neither: "it is an error condition if multiple nodes are found during the evaluation of this selector value."
  - Input: `{"remove": {"sel": "/MPD/Period[1]/AdaptationSet[@contentType='video']"}}` on a Period with two video AdaptationSets: one removed, both, or an error.
  - Mirage: refused. A selector names one element.

- **E4. `UTCTiming` in the list of array elements.**
  - Array Elements vs. Singletons: "**Array elements** (`maxOccurs` > 1): `Period`, [...] `UTCTiming`, [...]. A selector step targeting an array element without a predicate selects the **entire array**"; and of the single elements, "no positional predicate is needed or permitted."
  - The same section: "Whether a path step requires array indexing is determined by the JSON Schema (which reflects the XSD `maxOccurs`)". In the XSD of the tag `UTCTiming` is unbounded in the MPD and once at most in a ProducerReferenceTime (point 34).
  - Input: `/MPD/Period[1]/AdaptationSet[1]/ProducerReferenceTime[1]/UTCTiming[1]`: by the list the position is how one `UTCTiming` is named, and by the schema it is not permitted there.
  - Mirage: the schema, by the parent's type. The selector above is refused, and the same without `[1]` names the element.

- **E5. A value predicate on `Title`.**
  - Supported Selector Subset, the table: "`[.='value']` | Match `$value` property of simpleContent array elements".
  - Value Predicates: "For plain-text elements (e.g., `Title`): the predicate compares against the string value itself." A `Title` has no `$value`, and it is no array element: the schema has one at most in a ProgramInformation.
  - Input: `/MPD/ProgramInformation[1]/Title[.='News']`.
  - Mirage: as the section has it (points 38 and 41).

**Besides, in the patch schema.** Not an example's contradiction, and found on the way: the patch schema gives `sel` the pattern of the patch XSD (RFC 5261's). XML Schema matches a pattern against the whole value; JSON Schema searches for it. So the patch schema takes for a `sel` any string in which a selector of RFC 5261 is found somewhere. In the record, of the script's own strings, the pattern searched for takes 5 of 7, `not a selector` and `//Period` among them, and matched whole it takes 3 (`summary.json`, `sel_pattern_of_the_patch_schema`). That the pattern, matched whole, admits `text()` and the other constructs the profile excludes is as the text has it: the subset is a condition of its own (Conforming JSON MPD Patch Document, 2).

## A lexical difference that `check` reports

`mirage_mpdjson check --compare model` compares what `dash::parse_mpd` keeps as written, and one such field shows a difference that is lexical in the MPD and not in the reader: `AdaptationSet@segmentAlignment` and `@subsegmentAlignment` are kept as text, and `dash::AdaptationSet::aligned()` takes any text but `false` as aligned. An XML MPD may write the boolean false as `0`, which the JSON MPD of the same document gives as `false`. `check` then reports the field, and the reader takes the XML MPD's AdaptationSet as declared aligned and the JSON MPD's as not.

Nine of the tag's vectors write `segmentAlignment="0"`: the model differs for them and for no other vector, in 149 fields, each `segment_alignment` with `"0"` against `"false"` (`eval/json-mpd/vectors-2026-12-22-954f311/model.tsv`). The structural comparison counts the same 149 values as equal by type. The reader is unchanged.

## Open questions

These are the owner's to decide; the code takes the conservative side of each until then.

Left as work package 1 left them:

- the member `mpd_input` of the JSON reports of `mirage_dashcheck` and `mirage_crosscheck`;
- the inspector's DASH check, which converts a JSON MPD without saying so in its panel and its exports;
- `dash::AdaptationSet::aligned()` and how `dash::parse_mpd` reads `segmentAlignment="0"` (the section above);
- an integer beyond 64 bits as a string of its digits in `json::Value` (`json::BigIntegers::AsText`), and not as a kind of value of its own.

New with work package 2:

- **Which model `mirage_dashcheck` and `mirage_crosscheck` convert a JSON MPD with.** They still use the naming convention, so that nothing changes for them; `mirage_mpdjson` uses the table. With the table they would refuse a JSON MPD whose prefix is a DASH name of the element it stands in, add the fixed XLink attributes only where the schema has them, and write fewer notes into `mpd_input`. For what `dash::parse_mpd` reads, the XML is otherwise the same.
- **Whether the three classes the mapping makes itself count as differences** in `check --compare structure`: now they do, and an XML MPD with `xsi:schemaLocation` never compares as the same.
- **Whether XML that is not as the schema has it is converted or refused** (point 21): now it is converted, with a note, wherever the JSON converts back to it.
- **The form of a double in the JSON** (point 19): the shortest, so `5.0` is written `5`.
- **Whether the generated table may be committed** was already left to the owner in D-141; it is committed, with the script.

New with work package 3:

- **P-107**, the choice of what the measurement of size and parse time measures, how often, on which documents and what counts as its result, with the questions it lists as open: which of the two ways from a JSON MPD to the model is reported as Mirage's, whether the destruction of a result is timed, the scheduling class the harness asks for, the bounds of the size classes, the values of the repetition rule, and whether the definitive run needs mains power.


New with work package 4, all of the player ("The player"):

- **FFmpeg first.** A JSON MPD is looked for only in an input FFmpeg has refused, which keeps every other input as it was and costs a JSON MPD one refused attempt, and a name FFmpeg takes by its extension is never looked at. Looking at the content first would cost every input a read.
- **The carrier.** A `data:` URL, and so an MPD that lists an address for every segment opens slowly when it is large; a temporary file would not have that cost and would put the MPD's text on disk.
- **BaseURLs absolute at every level**, resolved as the standard has it, so that a JSON MPD and its XML form can be resolved differently where BaseURLs nest, FFmpeg resolving the XML form's its own way.
- **The protocols a JSON MPD's context may open** are a list copied from FFmpeg 8.1.1 and would have to follow another version's. The deduplicated HLS multivariant playlist is opened from a `data:` URL without such a list, as before; whether a playlist from the network can name local files that way was not examined.
- **A dynamic JSON MPD is refused**, not played once without a refresh.
- **The crash at the start of a DASH session** hits a JSON MPD too, and the two helpers' opens are closer together for one. Whether the helpers' opens are made one after the other is the owner's, with the other defects of DASH playback.
- **An input FFmpeg refuses** is read once more at its beginning, and a failed open of a manifest's name waits for the manifest's fetch.
- **Cookies** of the JSON MPD's response are not carried to the segments' requests.
- **The names**: `MediaSession::opened_manifest()` in place of `hls_master()`; the row "Read as" and the line under SOURCE in the N inspector; the log lines of `ManifestParser` and `Demuxer` for a JSON MPD; the launch screen's "JSON MPD not played, ...".
- **`README.md`** still says, where it lists the player's inputs, that Homebrew's `ffmpeg-full` has no DASH demuxer; the build this work used has one (`eval/json-mpd/window-2026-12-22-a464a1b/environment.txt`). Only the line for the JSON MPD was added there.

New with work package 5, all of the patch profile ("The MPD Patch profile"; the points are those of "Where the text does not decide: the MPD Patch profile"):

- **The rule itself**: that what the text gives no meaning to is refused, and that an operation which does not apply refuses the whole patch (point 35). Every reading of points 35 to 58 is the owner's to confirm or change; the ones below are those where the other choice is as easy to defend.
- **`mpdId` and `originalPublishTime`** (point 36): a difference from the MPD's `id` and `publishTime` is a note, and the patch is applied. Refusing would keep a patch from an MPD it was not made for, on the strength of a rule the draft does not state; and the two times would have to be compared as times, not as strings.
- **More than one element satisfying a predicate** (E3): refused. The text's two examples have the first and every one.
- **A qualified attribute name** (point 42, e): refused, by the grammar, so that an `xlink:href` cannot be changed but by replacing its element. Taking `@prefix:name` would be a selector outside the grammar the text gives.
- **Prefixes are the MPD's, and a patch's `$ns` must agree** (point 42, a), where RFC 5261 has a patch's prefixes bound by the patch.
- **An array emptied by `remove` stays** (point 53), as the text's effects leave it, where the conversion from XML would write no property.
- **Numbers as they were written.** `patch` writes a number it did not touch with the characters it had (`5.0` stays `5.0`), where `to-json` writes the shortest form (`5`, point 19): one program, two forms of a number.
- **A second document type.** The patch processor reads the JSON into `json::Node` (`src/JsonDoc.h`), which keeps every number as its literal, and not into `json::Value`, which is unchanged, as are its readers; a long number is told from a string of digits by the JSON text. Whether the two types should be one, with a number's literal in `json::Value`, belongs with the open question of work package 1 on integers beyond 64 bits.
- **The exit status of a refused patch**: 1, as `check` has 1 for differences found, and 2 for what is no JSON MPD or no patch document; and the reason's one word in brackets at the end of the refusal's line, which the evaluation's script reads.
- **The check of the result** is a conversion with the table and no validation: a patch that leaves a document the MPD XSD refuses is applied. `xmllint` could validate the result where it is installed; the tool would then depend on a program outside the build and on the XSD, which is not committed.
- **What the processor notes**: a patch without the three members the patch schema requires, a `mpdId` or `originalPublishTime` that is not the MPD's, a patch without operations, and a result that converts with more notes than the document did.
- **The generator was not extended** for the patch document's types: its members are fixed by the text and all strings. If a later draft types them, `tools/gen_dash_json_table.py` would read the patch XSD too.
