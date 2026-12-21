# eval/json-mpd/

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

What the run does not show: the vectors have no case of most of what `docs/JSON_MPD.md` lists as undecided for the content of other namespaces, and none that is meant to be refused; those are covered by the unit tests' own texts only (`tests/test_dash_json_from_xml.cpp`). The JSON was not validated against the draft's JSON Schema: Mirage has no JSON Schema validator. No time and no size was measured.
