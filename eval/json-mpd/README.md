# eval/json-mpd/

Two scripts over the test vectors of one draft. `run_vectors.py`: does the conversion give a document back? `run_parse.py`, further down: how large are the two forms of an MPD, and how long do Mirage's two parsers take on them?

And, in the two sections after those, two records of work package 4 that are not over the vectors: the player's window on a public MPD and its JSON form, and the unit tests at that work package. Then a third script, `run_patch_examples.py`, of work package 5: does Mirage's patch processor take the patch examples of the draft's own text, there being no patch vector? With its record, and the unit tests at that work package.

Does Mirage's conversion between an XML MPD and its JSON representation give a document back? `mirage_mpdjson` (`docs/JSON_MPD.md`, `docs/DECISIONS.md` D-141) over every test vector of the one draft it implements: "JSON Representation of DASH MPD", DASH-IF Community Review draft v0.9, tag `v0.9-cr`, commit `3ea53ad` of `Dash-Industry-Forum/dash-json-schema`.

The vectors, the MPD XSD and the JSON Schemas of that repository are not committed here (D-141, point 4). The script fetches the tag into a directory outside this repository; a record names each vector by its path and its SHA-256 and holds no file of that repository and none converted from one.

## The script: `run_vectors.py`

```
python3 -I eval/json-mpd/run_vectors.py --tool build/macos-headless/mirage_mpdjson \
    --cache <a directory outside the repository> --out eval/json-mpd/<run directory>
```

- `--cache <dir>`: the specification's repository is cloned to `<dir>/dash-json-schema` over https if it is not there, and checked out at the commit. `--clone <dir>` takes an existing clone instead. Either way the clone is verified with git before a file of it is read: `HEAD` and the tag are the pinned commit, and `git status` reports nothing under `test-vectors/` and `schemas/`. Nothing in the clone is run or built.
- It stops unless this repository's working tree is clean, so that the record names a commit that holds the code it ran (`--allow-dirty` for a trial; the record then says so). It also stops unless the committed table of the MPD schema (`src/DashJsonModelTable.inc`) is, byte for byte, what `tools/gen_dash_json_table.py` makes from the clone's XSD.
- For every `.mpd` under `test-vectors/`, each step a run of a program:
  1. is it well-formed XML: `xmllint --nonet --noout`, the system's;
  2. XML to JSON: `mirage_mpdjson to-json`;
  3. JSON to XML: `mirage_mpdjson to-xml`;
  4. the structure of what came back against the vector: `mirage_mpdjson check --compare structure`;
  5. the model of what came back against the vector's: `mirage_mpdjson check --compare model`;
  6. the JSON of the XML of step 3 against the JSON of step 2, as parsed JSON;
  7. XSD validation of the vector and of the XML of step 3: `xmllint --nonet --noout --schema schemas/xsd/DASH-MPD.xsd`;
  8. the JSON of step 2 against `<vector>.json` where the tag commits one, as parsed JSON: the members of an object in any order, a number by its value.
- The converted files are written to a temporary directory and removed.

## What a run directory holds

| File | Contents |
|---|---|
| `environment.txt` | the date, the command, Mirage's commit and whether its tree was clean, the tool's SHA-256 and build type, the compiler, the check of the table against the clone's XSD, the vectors' repository, tag and commit and whether the clone was fetched by the run, macOS, `xmllint`, Python and git |
| `vectors.tsv` | a row a vector: path, SHA-256, size, and the outcome of each step |
| `summary.json` | the counts |
| `differences.tsv` | every structural difference of step 4 with its class and its place, but the dropped XSI attributes, which `vectors.tsv` counts; for a difference of order, the two orders of element names |
| `model.tsv` | every difference of step 5: the field and the two values |
| `notes.tsv` | the notes of the two conversions, by message, with the vectors and occurrences of each |

The columns of `vectors.tsv`:

- `well_formed`: step 1. `to_json`, `to_xml`: `ok` or `refused`; `to_json_notes`, `to_xml_notes`: how many notes the conversion wrote.
- `structure`: `same`, `differs` or `not compared`, the exit status of step 4. `xsi_attribute`, `xlink_fixed_attribute`, `sibling_order`: the differences of the three classes the mapping makes itself; `other_differences`: of every other class. `equal_boolean`, `equal_number`, `equal_white_space`: values equal by their type in the schema and written differently, which are no differences.
- `round_trip`: one class a vector, the furthest from identical that it shows: `identical` (no difference and no value written differently), `mandated` (only XSI attributes dropped and fixed XLink attributes added), `lexical` (besides, values written differently), `ordering` (besides, sibling elements of different names in another order), `other` (any other difference).
- `model`: `same`, `differs` or `not compared`; `model_differences`: the fields that differ; `model_alignment`: those of them that are `segment_alignment` or `subsegment_alignment`.
- `json_fixpoint`: step 6. `xsd_input`, `xsd_round_trip`: step 7. `expected_json`: step 8, `none` where the tag commits no JSON for the vector.
- `detail`: why a step was refused or not compared.

## The run of 2026-12-22: `vectors-2026-12-22-954f311/`

`mirage_mpdjson` of commit `954f311`, the `macos-headless` build, on macOS 26.6.2 with the system's `xmllint` (libxml2 2.9.13); the clone was made by the run (`environment.txt`). Every number below is of `summary.json`, and `vectors.tsv` has the row behind it.

- **415 vectors**, 251 of `dash-if/`, 118 of `dash-js/`, 41 of `iso-23009-1/` and 5 of `misc/`. 412 are well-formed XML. The other 3 are refused by `to-json` as not XML, the same 3 that `xmllint` refuses: two hold an error message of a server and no document, one has a start tag that is not closed.
- **All 412 convert to JSON, and all 412 JSON MPDs convert back.** No vector is refused for a namespace pattern, and none has a difference outside the classes below (`other`: 0).
- **The structure of what comes back, a class a vector:**

  | Class | Vectors |
  |---|---|
  | `identical`: nothing differs, nothing is written differently | 197 |
  | `mandated`: only what the mapping does itself | 183 |
  | `lexical`: besides, values equal by type and written differently | 14 |
  | `ordering`: besides, sibling elements in another order | 18 |
  | `other` | 0 |

- **What differs, by class** (a vector may show several):

  | What | Vectors | Occurrences |
  |---|---|---|
  | an attribute of the XML Schema Instance namespace dropped | 195 | 195 |
  | `xlink:type` or `xlink:show` added with its fixed value | 20 | 40 |
  | sibling elements of different names in another order | 18 | 346 |
  | equal by type: a boolean written `0` or `1` | 9 | 149 |
  | equal by type: a number in another form | 5 | 6 |
  | equal by type: white space the type's facet collapses | 6 | 15 |

- **Order.** All 18 vectors whose elements come back in another order are not valid against the MPD XSD as they stand. 9 of them are valid once they have come back, in the schema's order; the other 9 also have attributes their type does not declare, and stay invalid.
- **XSD validation.** 390 of the 412 are valid against `schemas/xsd/DASH-MPD.xsd` of the tag, and **all 390 are valid when they have come back**. Of the 22 that are not valid, 9 are valid when they have come back (those of the paragraph above) and 13 are not.
- **The JSON of what came back** is the first JSON for 392 vectors. The 20 for which it is not are the 20 to which `to-xml` added the fixed XLink attributes, which the second JSON then holds.
- **The model** (`check --compare model`) is the same for 403 vectors and differs for 9, in 149 fields, every one of them `segment_alignment` with `"0"` in the XML MPD and `"false"` in what came back (`model.tsv`): the vectors write `segmentAlignment="0"`, the JSON holds the boolean `false`, and `dash::parse_mpd` keeps the attribute as text (`docs/JSON_MPD.md`, its last section). These are the same 149 booleans the structural comparison counts as equal by type.
- **The one JSON the tag commits**, `misc/livesim_very_large.mpd.json`, is equal to Mirage's JSON of `misc/livesim_very_large.mpd` as parsed JSON.
- **Notes** (`notes.tsv`). `to-json` wrote 69 notes for 13 vectors: 66 for an attribute its element's type does not declare (11 vectors), 2 for `INF` where the type is `xs:double` (1 vector), 1 for a value of an `xs:unsignedLong` attribute that is not an integer (1 vector). `to-xml` wrote 20, one for each vector it added the fixed XLink attributes to.

What the run does not show: the vectors have no case of most of what `docs/JSON_MPD.md` lists as undecided for the content of other namespaces, and none that is meant to be refused; those are covered by the unit tests' own texts only (`tests/test_dash_json_from_xml.cpp`). The JSON was not validated against the draft's JSON Schema: Mirage has no JSON Schema validator. That run measured no time and no size; `run_parse.py` does.

## The second script: `run_parse.py`

How large are the XML and the JSON form of the same MPD, and how long do Mirage's two parsers take on them? `docs/DECISIONS.md` P-107 has the choice of what is measured; it is pending the owner's confirmation.

```
python3 -I eval/json-mpd/run_parse.py --harness build/macos-headless/mpd_parse_bench \
    --cache <a directory outside the repository> --out eval/json-mpd/<run directory> \
    --kind pilot|definitive --machine "<what else was running on the machine>"
```

- The harness is `mpd_parse_bench` (`tests/mpd_parse_bench.cpp`), which the build makes beside the tests; it is no tool of Mirage's, and `mirage_mpdjson` is as it was. `--cache` and `--clone` are those of `run_vectors.py`, whose functions fetch and verify the clone. The script stops unless the working tree is clean (`--allow-dirty` for a trial).
- `--kind` and `--machine` go into the record as given. A timing depends on what else the machine was doing, and the script cannot know that: the operator states it, in plain words. The script lists no other program.
- What it does:
  1. holds every `.mpd` of the clone against the record `vectors-2026-12-22-954f311/vectors.tsv`: the same SHA-256, the same size, the same ones well-formed;
  2. runs the harness once without timing over the well-formed vectors: the size of the XML, of the JSON as `to_json` writes it (indented) and of the compact JSON, and the two JSON texts in a temporary directory; compresses the three texts of each vector with the system's `gzip` at its default level (`gzip -n -c`). The build links no zlib, so the harness compresses nothing itself;
  3. stops unless the model `dash::parse_mpd` reads from the JSON MPD, by either model of `to_xml`, is the one it reads from the XML MPD, but for the nine vectors and the `segment_alignment` fields that record lists;
  4. notes the load averages and the power source, runs the harness once more with timing and nothing beside it, and notes them again;
  5. writes the run directory. The temporary directory is removed: the record holds no file of the specification's repository and none converted from one.

### What is timed

Six operations on each vector, in one process and one thread, read from `std::chrono::steady_clock`:

| Operation | What it is |
|---|---|
| `xml_tree` | pugixml reads the XML text into its tree (`xml_document::load_buffer`, the default options, as `dash::parse_mpd` calls it) |
| `json_tree` | `json::parse` reads the compact JSON text into its tree (`src/JsonRead.h`, as `dashjson::to_xml` calls it) |
| `xml_model` | `dash::parse_mpd` on the XML text: Mirage's model of the MPD |
| `json_model_convention` | `dashjson::to_xml` on the compact JSON text by the naming convention, then `dash::parse_mpd`: how `mirage_dashcheck` and `mirage_crosscheck` read a JSON MPD |
| `json_model_table` | the same by the table of the MPD schema: how `mirage_mpdjson check` reads one |
| `xml_to_json` | `dashjson::to_json` on the XML text, compact |

- **The repetition rule** (`tests/ParseBench.h`; the values are `RULE` at the head of the script). An operation is repeated in batches, with one reading of the clock before a batch and one after. A batch starts at one repetition and is doubled until it takes 50 microseconds, so that the clock's step is small against what is timed; for an operation longer than that a batch is one repetition. Three batches are run and not counted, and neither are the sizing's. Batches are then counted until there are 30 and they took 0.1 s together.
- **The statistics** of a vector and an operation: the minimum and the median, over the counted batches, of a batch's time divided by its repetitions. With more than one repetition in a batch they are statistics of means.
- **What is in the timed region**: the making of the result. The results of a batch are destroyed after the clock is read, before the next batch. What an operation makes and drops on its way is inside: the pugixml document in `dash::parse_mpd`, the JSON tree and the XML text in the two `json_model` operations. Nothing is subtracted for the readings of the clock.
- A dynamic MPD's segments are listed at a fixed clock (`NOW` in the script), so that every run lists the same ones.
- On macOS the harness asks for the user-interactive quality-of-service class for its thread. It chooses no core.

### What a run directory holds

| File | Contents |
|---|---|
| `environment.txt` | the date and the command; the kind of run and the operator's statement of what else was running; Mirage's commit and whether its tree was clean; the harness's SHA-256, its build type, the compiler and the flags the harness and pugixml were compiled with; what the harness says of itself (`--describe`: pugixml's version, the clock and its smallest step); the rule as given; when the timed pass ran and how long; the machine's model, cores and memory, macOS; the load averages, the power source and what `pmset` says of power and heat, before and after the timed pass; the vectors' repository, tag and commit; `xmllint`, `gzip`, Python and git |
| `vectors.tsv` | a row a vector: path, SHA-256, the XML's size and its size class, the five other sizes, the model check, and for each operation the minimum, the median, the batch's size, the batches and the repetitions counted |
| `summary.json` | of all vectors and of each size class: the totals of bytes per form and the ratio of the totals; the distribution over the vectors (minimum, quartiles, maximum) of each vector's JSON-to-XML ratio of size and of time; the sum of the times per operation; how far a vector's median is above its minimum; the repetitions counted |

- The columns of `vectors.tsv`: `xml_bytes`, `json_indented_bytes`, `json_compact_bytes` and the three with `_gzip`; `model_read` (`dash::parse_mpd` reads the XML as an MPD); `model_convention_differences`, `model_convention_alignment`, `model_table_differences`, `model_table_alignment` (the fields in which the model of the JSON MPD differs, and those of them that are alignment fields); and `<operation>_min_ns`, `_median_ns`, `_batch`, `_batches`, `_repetitions`.
- The size classes are of the XML: `under_4KiB`, `4KiB_to_64KiB`, `64KiB_to_1MiB`, `1MiB_and_over`.
- In `summary.json`, `of_minima` and `of_medians` say which of a vector's two statistics a sum or a ratio is made of. The time ratios are `json_tree/xml_tree`, `json_model_convention/xml_model` and `json_model_table/xml_model`; the size ratios are the indented and the compact JSON against the XML, plain and compressed. The quartiles are by linear interpolation between the closest ranks.

### What a record means, and what it does not

- It is a measurement on one machine of two C++ parsers: pugixml on the XML, and the repository's own `json::parse` on the JSON. **It says nothing about a browser**, where the comparison would be `JSON.parse` against `DOMParser`; that is the case the draft has in mind when it motivates the JSON form by the cost of parsing, and it is not measured here.
- **The repository's JSON reader was written to be correct, not to be fast** (`src/JsonRead.h`, D-079): it keeps every object's members in order, checks every string's UTF-8 and refuses a key given twice. pugixml is a library that names speed among its aims. A ratio of the two is a ratio of these two programs, not of the two formats.
- The JSON is the one Mirage writes from the XML, compact for the timings. Another writer's JSON of the same MPD may be laid out differently.
- The `json_model` operations are the way Mirage reads a JSON MPD today, through XML: they hold `to_xml` and then everything `xml_model` holds. A reader that went from the JSON tree to the model would be another program, and none is built.
- The vectors are the draft's test vectors: many small examples, a few large documents. They are not a sample of the MPDs any service delivers.
- Times are of a warm process that repeats one operation. They are not the time a player takes to load a manifest.

## The pilot of 2026-12-22: `parse-2026-12-22-b362cfd/`

**A pilot: it tries the method of P-107, and its numbers are not the result of the measurement.** The record says so itself (`environment.txt`, and `kind` in `summary.json`).

- **How it was made** (`environment.txt`): `mpd_parse_bench` of commit `b362cfd`, the `macos-headless` build (Release, `-O3 -DNDEBUG`), from a clean working tree, on a Mac15,7 (Apple M3 Pro, 6 performance and 6 efficiency cores) with macOS 26.6.2, with an existing clone given with `--clone` and verified. The timed pass took 290.3 s.
- **The machine was not quiet.** Other background work of the same project was running on it that night, in other sessions; the record has the operator's statement and no list of programs. The load averages were 7.35, 6.70 and 7.46 before the timed pass and 4.53, 5.32 and 6.61 after it. The machine ran on its battery, at 17% before and 16% after. A definitive run is made with nothing else running, after the owner has confirmed P-107.
- A first run, made from the same commit a few minutes earlier, is not committed, and how the two compare is in no file of the repository.

Every number below is of `summary.json` unless another file is named; `vectors.tsv` has the row behind it.

- **The vectors**: 412 of the 415 are well-formed and measured, 274 with an XML under 4 KiB, 130 from 4 KiB to under 64 KiB, 7 from 64 KiB to under 1 MiB and 1 above. That one, `misc/livesim_very_large.mpd`, is 6307562 of the 9396277 bytes of XML, which is why the totals below say little of the other 411.
- **The check of the models** passed: the model read from the JSON MPD is the one read from the XML MPD for all but 9 vectors, which differ in alignment fields only, as the record of `run_vectors.py` has them.
- **Sizes, the totals:**

  | Form | Bytes, all vectors | Compressed |
  |---|---|---|
  | the XML | 9396277 | 680537 |
  | the JSON, indented | 15707342 | 775482 |
  | the JSON, compact | 7500329 | 589574 |

- **Sizes, each vector's ratio**, with the ratio of the totals beside its distribution over the 412 vectors:

  | Ratio of bytes | Of the totals | Minimum | First quartile | Median | Third quartile | Maximum |
  |---|---|---|---|---|---|---|
  | indented JSON to XML | 1.6717 | 0.8698 | 1.3904 | 1.5261 | 1.6296 | 2.7549 |
  | compact JSON to XML | 0.7982 | 0.5363 | 0.7764 | 0.8361 | 0.8705 | 0.9425 |
  | indented JSON to XML, both compressed | 1.1395 | 0.6287 | 0.9561 | 0.9875 | 1.0196 | 1.561 |
  | compact JSON to XML, both compressed | 0.8663 | 0.5032 | 0.8142 | 0.8535 | 0.8706 | 0.9565 |

  and its median in each size class (with the number of vectors):

  | Median ratio of bytes | under 4 KiB (274) | 4 KiB to under 64 KiB (130) | 64 KiB to under 1 MiB (7) | 1 MiB and over (1) |
  |---|---|---|---|---|
  | indented JSON to XML | 1.4921 | 1.6442 | 1.5414 | 1.7227 |
  | compact JSON to XML | 0.822 | 0.8781 | 0.6939 | 0.7876 |
  | indented JSON to XML, both compressed | 0.9845 | 1.0186 | 1.5355 | 1.4195 |
  | compact JSON to XML, both compressed | 0.8509 | 0.8594 | 0.8486 | 0.9164 |

- **Times, each vector's ratio of the two operations' minima**, over all vectors and in each size class:

  | Ratio of times | Vectors | Minimum | First quartile | Median | Third quartile | Maximum |
  |---|---|---|---|---|---|---|
  | `json_tree` to `xml_tree`, all | 412 | 2.8321 | 3.6517 | 3.7516 | 3.8982 | 4.6276 |
  | under 4 KiB | 274 | 2.8321 | 3.6671 | 3.7634 | 3.9073 | 4.6276 |
  | 4 KiB to under 64 KiB | 130 | 3.1473 | 3.6336 | 3.7484 | 3.8928 | 4.2417 |
  | 64 KiB to under 1 MiB | 7 | 2.9453 | 3.1197 | 3.2486 | 3.3063 | 3.4071 |
  | 1 MiB and over | 1 | 3.4032 | 3.4032 | 3.4032 | 3.4032 | 3.4032 |
  | `json_model_convention` to `xml_model`, all | 412 | 0.9812 | 1.0761 | 1.4322 | 2.3646 | 9.6624 |
  | under 4 KiB | 274 | 0.9812 | 1.0922 | 1.5425 | 2.5899 | 9.6624 |
  | 4 KiB to under 64 KiB | 130 | 1.003 | 1.0706 | 1.1078 | 1.6229 | 3.3365 |
  | 64 KiB to under 1 MiB | 7 | 1.3988 | 1.6201 | 1.6864 | 1.7248 | 1.9043 |
  | 1 MiB and over | 1 | 1.2534 | 1.2534 | 1.2534 | 1.2534 | 1.2534 |
  | `json_model_table` to `xml_model`, all | 412 | 0.971 | 1.0744 | 1.4579 | 2.4254 | 10.0824 |
  | under 4 KiB | 274 | 0.971 | 1.0914 | 1.5821 | 2.6519 | 10.0824 |
  | 4 KiB to under 64 KiB | 130 | 0.9987 | 1.0677 | 1.1115 | 1.6474 | 3.4039 |
  | 64 KiB to under 1 MiB | 7 | 1.3953 | 1.7053 | 1.7202 | 1.7611 | 1.9446 |
  | 1 MiB and over | 1 | 1.2645 | 1.2645 | 1.2645 | 1.2645 | 1.2645 |

  The ratios of the medians are in `summary.json` beside them (`of_medians`).
- **What the model operations hold.** `dash::parse_mpd` does more than read the text: it lists every segment of every Representation. The sum over the vectors of the minima is 4.7 ms for `xml_tree` and 340.3 ms for `xml_model`; 16.3 ms for `json_tree`, 403.3 ms for `json_model_convention` and 405.5 ms for `json_model_table`; 199.3 ms for `xml_to_json` (`time_ns_sum_over_vectors`). The record does not separate what the rest of `xml_model` is, nor the part of `to_xml` in the two `json_model` operations. Two rows of `vectors.tsv` show the two ends of their ratios:
  - `iso-23009-1/example_G30-2.mpd`, 1218 bytes: 619.1 ns for `xml_tree`, 1065916 ns for `xml_model`, and the lowest `json_model_table` ratio, 0.971;
  - `iso-23009-1/example_K6.4.mpd`, 2494 bytes: 1199.2 ns for `xml_tree`, 2281.2 ns for `xml_model`, and the highest, 10.0824.
  A ratio below 1, which 12 vectors have for `json_model_table` and 5 for `json_model_convention`, is a difference of less than 3% between two times, in a run on a machine that was not quiet.
- **How disturbed a vector's timings were**: the median of a vector's batches over their minimum has, over the vectors, a median between 1.0116 and 1.0208 by operation and a maximum between 1.0972 and 1.1917 (`median_over_min_per_vector`).
- **Repetitions counted**: 30 at the fewest for every operation, where a batch is one repetition, as for the largest vector; at the most 466688, of `xml_tree` (`repetitions_counted`). The clock's smallest step was 41 ns (`environment.txt`).

What the pilot does not show: anything of a browser or of another parser ("What a record means, and what it does not"); the times on a quiet machine; and how much two runs differ, since one is committed.

## The player's window: `tests/jsonmpd_gui.sh` and `window-2026-12-22-a464a1b/`

Does the player play a JSON MPD as it plays the XML form (`docs/JSON_MPD.md`, "The player")? The script is with the other window checks, `tests/jsonmpd_gui.sh [build dir] [output dir]`; its header says what it runs, what passing is, and what it does to the machine and undoes. **A record of it depends on a public server and on the network of its day**: the MPD, a DASH-IF test vector, and every media segment come from that server, and none of their bytes are kept.

| File | Contents |
|---|---|
| `environment.txt` | the date, the commit and whether the tree was clean, the build, the system, the FFmpeg the player links and its DASH demuxer, the public MPD with its size, SHA-256 and response headers, the sizes and SHA-256 of the two texts made from it, and the statement of what the record depends on |
| `record.txt` | each run in the order it was made: its command, the load averages before, its exit status, the open, the first picture, the frames presented, the audio clock, the A/V difference, its snapshots, its requests by initiator and those for the manifest's own address; then the attempts made again, the runs ended by a crash, the volume before, during and after, and PASS or each FAIL |
| `runs/<run>/` | `command.txt`, `player.log` (each line with the seconds since the process started), `av.json` and `net.json` (the player's `--av-report` and `--net-report`), `outcome.txt`, `windows.txt`, `shots.txt`, `uptime.txt`; `crash.txt` where the player ended by a signal |
| `snapshots/` | the player's own snapshot of its window and one capture of that window from outside, per run, at half size (FFmpeg's lanczos scaler); the full-size ones are not kept |
| `check.txt`, `to_json.txt` | `mirage_mpdjson check --compare both` of the XML and the JSON MPD made from it, and the notes of `to-json` |
| `server_requests.txt`, `volume.txt` | the requests the script's server on 127.0.0.1 answered; the output volume before, during and after |

Local paths appear as `<out>`, `<work>`, `<build>` and `<repo>`.

The run of 2026-12-22, with the `macos-release` build of `a464a1b` from a clean working tree: the check passed, no run ended by a crash and none was made again. Its figures are in `record.txt` and in the table of `docs/JSON_MPD.md`, "The window check". It is one run of each input on one day's network: it shows that the JSON MPD played as its XML form did, and it is no measurement of either.

## The unit tests at work package 4: `tests-2026-12-22-24fe6a5.txt`

In the form of `eval/test_runs/`: each command, then its output and exit status, from a clean working tree at `24fe6a5`, with `uptime` first and last. It builds both presets (nothing to rebuild) and runs `mirage_tests` in the form of `docs/BUILD.md`, step 4, each run's standard output into a temporary file whose last lines it keeps; the logs of FFmpeg and the encoders, on standard error, are not kept.

- Headless build, `'~[audio]'`: 845 of 846 test cases passed and 1 skipped, 702121 assertions.
- Headless build without the new test cases, `'~[audio]~[dash_json_play]'`: 836 of 837 test cases passed and 1 skipped, 698621 assertions. No test that was there before work package 4 was changed.
- Headless build, the new test cases alone, `'[dash_json_play]'`: all 9 test cases passed, 3513 assertions.
- Release build, `'~[audio]'`: 846 of 847 test cases passed and 1 skipped, 702272 assertions.

Each at its first run.

## The third script: `run_patch_examples.py`

Does Mirage's patch processor (`mirage_mpdjson patch`; `docs/JSON_MPD.md`, "The MPD Patch profile") accept the patch examples of the draft? **The tag has no patch test vector, in XML or in JSON**: the examples in the specification's own text are what there is, and they are few, each without the document it applies to and without the document it should leave. So a record of this script says less than one of `run_vectors.py`: that Mirage takes the text's examples, on a document the script brings, and what the tag's patch JSON Schema says of them.

```
python3 -I eval/json-mpd/run_patch_examples.py --tool build/macos-headless/mirage_mpdjson \
    --cache <a directory outside the repository> --out eval/json-mpd/<run directory>
```

- `--cache` and `--clone` are those of `run_vectors.py`, whose functions fetch and verify the clone; `spec/` is verified as well. It stops unless the working tree is clean (`--allow-dirty` for a trial). Nothing in the clone is run, and **nothing of the specification is written to the run directory**: an example is named by the line of `spec/dash-json.md` it starts at and by its SHA-256.
- **The examples**: every fenced block marked `json` of the part "MPD Patch Documents", from that heading to the next of its level. One that is an object with `operations` is a patch document; one that is an object with the one property `add`, `replace` or `remove` is an operation; any other is counted and not used. The blocks marked `javascript`, which give an operation's effect in a line, are not run.
- For each patch document and each operation:
  1. **the tag's patch JSON Schema** (`schemas/json/dash-mpd-patch.schema.json`): a patch document against the schema, an operation against the schema of an item of `operations`. Mirage has no JSON Schema validator and the build gets no new dependency, so the script has one of its own for the keywords that schema uses (`validate()`): `$ref` into the schema itself, `type`, `properties`, `additionalProperties`, `required`, `items`, `minItems`, `oneOf`, `anyOf`, `not`, `enum`, `pattern`. It looks at the schema first and validates nothing if it has another keyword that asserts something. `pattern` is searched for with Python's `re`, not anchored, as JSON Schema applies a pattern; `format` asserts nothing, as JSON Schema has it by default. It is not a validator of JSON Schema at large.
  2. **`mirage_mpdjson patch`**, on `FIXTURE`, a JSON MPD written for the script and no part of the specification: a live presentation that has what the selectors of the examples name and lacks what they add. The script checks at each run that its XML is valid against the tag's MPD XSD. An operation is wrapped in a patch document that names the fixture. Accepted (exit status 0), refused (1, with the reason's word) or no patch (2).
  3. where accepted: whether the patched MPD differs from the fixture, as parsed JSON; whether `mirage_mpdjson to-xml` converts it; and whether that XML is valid against the tag's MPD XSD (`xmllint --nonet --noout --schema`).
- **Mirage's result is compared with nothing**: the text gives no document an example should leave. The record says how many examples have one (none), so that a later version of the text that gives one is noticed.
- **The pattern of `sel`**: the script holds a few strings of its own against the pattern the patch schema gives `sel`, searched for as JSON Schema applies it and matched whole as XML Schema applies the pattern it was taken from.
- **Part 2, the writer**: for every `.mpd` under `test-vectors/` that `mirage_mpdjson to-json` converts, a patch without operations applied to that JSON MPD must write it back byte for byte. That puts every vector through the document the processor changes and through its writer (`src/JsonDoc.h`).

### What a run directory holds

| File | Contents |
|---|---|
| `environment.txt` | the date, the command, Mirage's commit and whether its tree was clean, the tool's SHA-256 and build type, the compiler, the specification's repository, tag and commit and how the clone was come by, the SHA-256 of the text, of the patch JSON Schema and of the MPD XSD, the lines of the part, whether the schema's keywords are all applied, the fixture's SHA-256 and XSD validity, macOS, `xmllint`, Python and git |
| `examples.tsv` | a row an example: the line it starts at, its lines and SHA-256, `patch` or `operation`, its operations by kind, the schema's verdict with the place of the first failure (the instance's JSON Pointer and the keyword's place in the schema), Mirage's verdict with the reason's word and the operation refused, the processor's notes, and for an accepted one whether the MPD changed, converted and was XSD-valid |
| `summary.json` | the counts |

## The run of 2026-12-22: `patch-2026-12-22-1de6d41/`

`mirage_mpdjson` of commit `1de6d41`, the `macos-headless` build, from a clean working tree, on macOS 26.6.2 with the system's `xmllint`; the clone was made by the run (`environment.txt`). Every number below is of `summary.json`, and `examples.tsv` has the row behind it.

- **The part** "MPD Patch Documents" is lines 1607 to 2427 of `spec/dash-json.md` and has 27 fenced blocks: 13 marked `json`, 12 `javascript`, 2 without a mark. Of the 13, 1 is a patch document and 12 are one operation each; none is anything else, and no patch document or operation stands in a `json` block outside the part.
- **The operations**: 7 `add`, 7 `replace` and 5 `remove`, the patch document's 7 among them.
- **No document and no expected result**: the text gives an MPD to apply an example to for 0 of the 13, and the MPD an example should leave for 0.
- **The patch JSON Schema**: 12 valid, 1 invalid. The invalid one is the operation at line 2148, a `replace` whose `$value` is not a string: its first failure is the instance `/replace/$value` at `#/$defs/replace/properties/$value/type`. The patch document is valid.
- **Mirage**: all 13 accepted, without a note. The one the schema refuses is among them, and none the schema takes is refused. Each changed the fixture, each result converted with `to-xml`, and all 13 are valid against the tag's MPD XSD when converted.
- **The pattern of `sel`**, on the script's 7 strings: searched for, it takes 5, `/MPD/Period[1]`, `/MPD/Period[1]/@id`, `/MPD/Period[1]/text()`, `//Period` and `not a selector`; matched whole, it takes the first 3 of these. Neither way takes `!` or the empty string.
- **The writer**: of the 415 vectors, the 412 that `to-json` converts come back byte for byte from a patch without operations; the other 3 are not converted, as in the run of `run_vectors.py`.

What the run does not show: that any result is the one the draft means, since the text gives none to compare with; anything of a selector or an operation the examples do not use, which is most of what `docs/JSON_MPD.md` lists as undecided for the patch profile (the unit tests' own documents have those, as far as that document says: `tests/test_dash_json_patch.cpp`); and what another JSON Schema validator makes of the patch schema, the script's own applying the keywords of this one schema only.

## The unit tests at work package 5: `tests-2026-12-22-2ff127c.txt`

In the form of `eval/test_runs/`: each command, then its output and exit status, from a clean working tree at `2ff127c`, whose sources are those of `1de6d41`, with `uptime` first and last. It builds both presets (the headless one had nothing to rebuild; the release one compiled `src/DashJsonPatch.cpp`, linked, and printed no warning) and runs `mirage_tests` in the form of `docs/BUILD.md`, step 4, each run's standard output into a temporary file whose last lines it keeps; the logs of FFmpeg and the encoders, on standard error, are not kept.

- Headless build, `'~[audio]'`: 874 of 875 test cases passed and 1 skipped, 704375 assertions.
- Headless build without the new test cases, `'~[audio]~[dash_json_patch]~[json_doc]'`: 845 of 846 test cases passed and 1 skipped, 702131 assertions. One test that was there before work package 5 was changed, the test of `mirage_mpdjson`'s help, for the fourth subcommand.
- Headless build, the new test cases alone, `'[dash_json_patch],[json_doc]'`: all 29 test cases passed, 2246 assertions.
- Release build, `'~[audio]'`: 875 of 876 test cases passed and 1 skipped, 704544 assertions.

Each at its first run.
