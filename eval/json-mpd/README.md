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
