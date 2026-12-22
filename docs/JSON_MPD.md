# The JSON MPD in Mirage

Mirage reads and writes the JSON representation of an MPEG-DASH MPD that the DASH Industry Forum has put out for review (`docs/DECISIONS.md` D-141). This file says which version, what is built and what is not, how the table of the MPD schema is generated, how the evaluation is run, and where the text of that version does not decide and which reading Mirage takes.

## The version

- The document: "JSON Representation of DASH MPD", DASH-IF Community Review draft v0.9, the file `spec/dash-json.md` of the repository `Dash-Industry-Forum/dash-json-schema`.
- The pin: tag `v0.9-cr`, commit `3ea53ad`. No other version is read. The tools' help, their reports and the XML that `mirage_mpdjson to-xml` writes name it; in the code it is `dashjson::kDraftTag` and `dashjson::kDraftCommit` (`src/DashJson.h`).
- The draft is not a final specification: its review is open (D-141), and its text may change. A JSON MPD written to a later text may not be read, or may be read differently.
- The code is written from the text of that tag, from the MPD XSD of that tag, and from the Python code of an exploratory implementation that was itself written from the two (D-141, point 3). The reference implementation under `tools/` of the specification's repository was not read. The specification's test vectors, its JSON Schemas and the MPEG-DASH XSD files are not in this repository (point 4); every text in `tests/test_dash_json.cpp`, `tests/test_dash_json_schema.cpp` and `tests/test_dash_json_from_xml.cpp` was written for it. What the repository holds of the XSD is a table generated from it ("The table of the MPD schema").

## What is built

Work packages 1 and 2 of D-141's order: both conversions, the tools, and the check of equivalence at two levels. Of work package 3, the measurement of size and parse time, the method and a pilot run (its section below). Work package 4: the player plays a static JSON MPD ("The player").

- **`dashjson::to_xml`** (`src/DashJson.h`): the text of a JSON MPD to the text of an XML MPD, or an error with its place (the line and column of text that is not JSON, else a JSON Pointer to the value) and its reason, and notes for what was dropped or chosen. The JSON is read by the repository's reader (`src/JsonRead.h`, D-079); nothing was added to the build's dependencies. What it needs of the MPD schema is behind one interface, `dashjson::Model`, which has two implementations ("Two models").
- **`dashjson::to_json`** (`src/DashJson.h`, `src/DashJsonFromXml.cpp`): the text of an XML MPD to the text of a JSON MPD, or an error with its place (the line and column of text that is not XML, else a path of element names such as `/MPD/Period[2]/@start`) and its reason, and notes. It reads the XML with pugixml into a tree with its namespaces resolved (`src/DashXmlTree.h`) and converts by the table: a value by the type of its attribute or element, an array where the schema lets more than one element stand, `$value` for the text of simple content, the namespaces hoisted to the root's `$ns`.
  - An integer of any length is written as a JSON number digit for digit, so an `xs:unsignedLong` above 2^63 - 1 loses nothing on the way; the JSON reader gives such a number back as its digits (`json::BigIntegers::AsText`), and `to_xml` writes them as they are.
  - The JSON is indented by two spaces, or compact (`dashjson::JsonLayout`); `mirage_mpdjson` writes the indented one.
- **`dashjson::compare_xml`** (`src/DashXmlCompare.h`): two XML MPDs compared as trees by the types of the schema. Two forms of one value of its type are equal and counted (`1` and `true` of an `xs:boolean`, `7.500` and `7.5` of an `xs:double`, `007` and `7` of an integer, the white space a type's facet collapses), and so are attribute order, namespace prefixes and comments. Every other difference has a class and a place; the header lists the classes.
- **`dashjson::looks_like_json`**: the detection. A text whose first byte that is not white space is `{` is taken for a JSON MPD. The draft defines no media type and no file extension, so neither is looked at.
- **`mirage_dashcheck` and `mirage_crosscheck`** read a JSON MPD: where they have fetched the MPD's text, a JSON MPD is converted in memory and read as the XML it converts to (`dashjson::read_mpd_text`, in `src/DashConformProbe.cpp` and `tools/mirage_crosscheck.cpp`). The report says so in a line, and in a member `mpd_input` of the JSON report that holds the draft's tag and commit and the conversion's notes. For an XML MPD nothing changes, neither what is printed nor the JSON report. They convert by the naming convention, as in work package 1 ("Two models").
- **`mirage_mpdjson`** (`tools/mirage_mpdjson.cpp`, `src/MpdJsonCli.h`), with three subcommands. It converts by the table. It reads an MPD whole up to 64 MiB and refuses a larger one.
  - `to-xml <JSON MPD>` writes the XML to standard output or, with `-o`, to a file, and the notes to standard error. Child elements are in the order of the MPD schema.
  - `to-json <XML MPD>` writes the JSON the same way.
  - `check [--compare model|structure|both] <XML MPD> <JSON MPD>` converts the JSON MPD in memory and compares it with the XML MPD. Exit status 0 when they are the same at the levels compared, 1 when they differ, 2 when they were not compared; with `both`, the worse of the two.
    - `model`, the default: both are read with `dash::parse_mpd` (`src/DashMpd.h`) and the two models compared field by field: the MPD's attributes, every Period, AdaptationSet and Representation with its descriptors and addressing, and every segment's address, byte range, number, times and length. Both are resolved against the XML MPD's address and listed at one clock. This compares what `dash::parse_mpd` reads, and no more: an element or attribute that the model does not hold (an EventStream, a Label, a ServiceDescription) is not compared, and the Segment Index of a SegmentBase Representation is not fetched.
    - `structure`: the XML MPD against the XML the JSON MPD converts to, with `dashjson::compare_xml`. It reaches what the model does not hold. It prints the differences by class, the values equal by type and written differently, and a line for each difference with its class and its place.
    - Three classes of difference are what the mapping makes of any document that converts and converts back: an attribute of the XML Schema Instance namespace on one side only (`xsi-attribute`), `xlink:type="simple"` or `xlink:show="embed"` on one side only (`xlink-fixed-attribute`), and the same child elements with those of different names in another order (`sibling-order`). They are printed and count for exit status 1 like any other.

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

## What is not built yet

- **Checks of a JSON MPD against the schema**: that a value has the type the schema gives it, that an array stands where the schema has `maxOccurs` above 1, that a required property is present, that at most one alternative of an `xs:choice` is there, and validation against the draft's JSON Schema. `to_xml` writes what it is given.
- **MPD Patch documents** in JSON.
- **Remote element loading**: an `xlink:href` is written to the XML and not resolved.
- **Playback of a dynamic JSON MPD**, and the other things the player does not do with one ("The player"). The inspector's DASH check runs through the same code as `mirage_dashcheck` and so converts a JSON MPD too; its panel and its exports do not say so yet.
- **The result of the measurement of parse time and size.** The harness, the script and a pilot run are committed ("The measurement of size and parse time"); the definitive run waits for the owner's confirmation of P-107: MEASUREMENT PENDING.

## Where the text does not decide

D-141, point 2: where the text does not decide, Mirage takes the reading under which every test vector of the tag converts and converts back without a change of content. The record of `eval/json-mpd/vectors-2026-12-22-954f311/` shows that the readings below do ("The evaluation"). Points 1 to 15 are of JSON to XML, the readings of work package 1, the exploratory implementation's taken over and those that direction needed besides; where the table changes one, the point says so. Points 16 to 34 are of XML to JSON. Each names the clause, by the heading it stands under in the text.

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
