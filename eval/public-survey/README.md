# eval/public-survey/

What `mirage_hlscheck` and `mirage_dashcheck` report on the public manifests that five open-source players name in their test and demo lists, and how the HLS reports compare with those of Apple's `mediastreamvalidator` and `hlsreport`. The scripts and their committed outputs; the numbers a document quotes from here name the file.

## The population

Every `.m3u8` and `.mpd` URL in five lists, as their repositories had them when they were fetched on 2026-12-04 (UTC): hls.js `tests/test-streams.js`, Shaka Player `demo/common/assets.js`, dash.js `samples/dash-if-reference-player/app/data/sources.json`, AndroidX Media3 `demos/main/src/main/assets/media.exolist.json` and video.js http-streaming `scripts/sources.json`.

- `lists/sources.tsv`: each list's repository, path, the last commit of that path, the file's SHA-256 and size, and that the file fetched is the file at that commit. The lists themselves are not copied here.
- `extract_urls.py`: reads the downloaded lists as text and writes `lists/candidates.tsv`, one manifest per line: url, kind (hls or dash), the lists that name it. A manifest's id is its kind's letter and its line number (`h017`, `d203`).

These are test and demonstration streams, many made to exercise one feature, some made with a defect on purpose. The counts say what the checkers meet on these lists and nothing about production streams.

## The scans

`scan.py` runs one checker per manifest with a time limit and writes, per scan directory, `index.tsv` (id, kind, exit status, seconds, whether it was stopped at the limit, whether a report was written, the last line of the checker's output, the lists, the url), `run.txt` (start and end in UTC, the list's SHA-256, each checker's path and SHA-256, the limit and the number at a time) and each report as `<id>.json`. The reports are committed compressed, as `<id>.json.xz`, and the scripts read either (`reports.py`). The checkers' text output (`<id>.log`) is not committed.

| Scan | What it ran | Checkers built from | Started (UTC) | Lines | Reports |
|---|---|---|---|---|---|
| `scan-2026-12-04/` | every manifest of the list; 300 s each, three at a time | `main` at `51967b4` | 2026-12-04T21:54:33Z | 379 | 288 |
| `scan-2026-12-04-pass2/` | the manifests that had hit the limit or been refused with HTTP 429; 1800 s each, two at a time | the same programs | 2026-12-04T23:53:07Z | 40 | 29 |
| `scan-2026-12-05-fix/` | the six HLS manifests with an audio-only variant whose audio group has a rendition with a playlist, after P-098 | `3276558` | 2026-12-05T03:17:57Z | 6 | 6 |
| `scan-2026-12-07-retry429/` | manifests one host had refused with HTTP 429, one at a time (`retry_when_open.sh`) | `main` at `51967b4` | 2026-12-07T19:04:06Z | 4 | 4 |
| `scan-2026-12-08-retry429/` | the six manifests of that host still refused with HTTP 429, and `d109` and `d271` of the scan above once more, one at a time | the same programs | 2026-12-08T22:16:55Z | 8 | 8 |

The programs' SHA-256 are in each `run.txt`. The `run.txt` of the two last scans say which lines were taken out and run again, and why: runs that this machine's network dropped under or that it slept through, and one that the host refused part-way (P-101, P-104). That host, the DASH-IF live simulator, allows an address 10000 requests in an interval; `scan-2026-12-08-retry429/run.txt` has what its page `/reqcount` said of it.

A manifest's line in a later scan replaces its line in an earlier one.

## The tables

`survey_table.py --scan <dir> ... --out <dir>` reads the scans in that order and writes `outcome.tsv`, `categories.tsv`, `shortfalls.tsv`, `survey.txt` and `summary.json`; its header says what each holds, which findings make a category, and which findings state a limit of the check and are left out. `dash_recheck.py` computes again, from the segment sizes and durations the DASH reports list, the bit rate each Representation needs with the MPD's `@minBufferTime`, as a second implementation of that one rule. `fix_effect.py` sets the reports of a rerun beside the earlier reports of the same manifests.

`table-2026-12-10/` is made from the five scans above, in that order (`survey.txt` has every count; `summary.json` the same for a program):

- 379 manifests on 47 hosts, 124 HLS and 255 DASH. 327 reports, 85 HLS and 242 DASH; 22 HLS media playlists, which `mirage_hlscheck` does not take; 29 manifests not fetched; 1 at the time limit.
- 198 reports hold at least one error: 52 HLS on 13 hosts, 146 DASH on 17 hosts.
- A declared bit rate below the measured one is the most frequent error in both: `BANDWIDTH` below the measured peak in 28 master playlists, in 20 of them by more than 10% of `BANDWIDTH`; `@bandwidth` below what the segments need with `@minBufferTime` in 136 MPDs, in 68 of them by more than 10%, and in 46 with audio Representations alone short.
- What the count of reports with an error rests on: for 137 of the 198 the bit rate is the only error, and 68 of those have no excess above 10%; 130 reports still hold an error when the bit-rate rule allows 10%, and 61 without that rule. Four hosts hold 123 of the 198 (43, 36, 25 and 19). In 54 reports, 2 HLS and 52 DASH, no segment was read, of a variant, a rendition or a Representation, so that the checks of sizes and of the manifest alone ran.
- `dash_recheck.txt`: the second implementation agrees with the reports' `need_bps` within 0.1% on 2572 of 2572 Representations, and finds `@bandwidth` more than 1% below it in 136 manifests.
- `fix_effect.txt`: what P-098's correction changed in the six manifests run again: the measured peak of 8 variants in 6 manifests.

`table-2026-12-07/` is the table of the first four scans, before the last one: 321 reports, 192 of them with an error, and 6 manifests still refused with HTTP 429, which have reports since.

The frame-rate findings of these scans are those of the estimate before D-133 (f) and are not to be quoted (P-100). `scan-2026-12-07-framerate/` (checkers of `1aae696`) and `scan-2026-12-07-framerate-b/` (of `ab05bcb`) are the 7 manifests those scans gave a frame-rate finding, run again, and `framerate_effect.py` sets their frame-rate findings side by side (`table-2026-12-10/framerate_effect.txt`). It counts apart the manifests whose two reports read alike, the same number of segments of each variant or Representation: 6 of the 7, with 18 findings before, 17 of them with a measured rate within 0.25% of the declared one, and 1 after. The seventh, `d308`, is a dynamic MPD that lists other periods at each request, so its two reports are of other media (38 segments read before, 22 after); with it the counts are 22 findings in 7 manifests before and 4 in 2 after. `d072` and `d073` of `scan-2026-12-07-framerate/` were run while this machine's network dropped and sized fewer segments than their earlier reports; they read the same segments, which is all this comparison uses, and their bit rates are not to be quoted (P-104). These two scans are not among those of the tables above.

## The comparison with Apple's tools: validator/

`validator/msv.py` runs `mediastreamvalidator` and then `hlsreport` on every HLS URL of the list. Their own output, a data file and a page per manifest, is not committed. `validator/msv_extract.py` writes from it `files.tsv`, `variants.tsv`, `messages.tsv`, `issues.tsv`, `issue_details.tsv` (each issue with what the page prints under its title: the variants it names and the values it found; the page's footer, which has the time of the report, is left out), `page_variants.tsv` (the page's table of variants, with the number an issue names a variant by) and `summary.txt`, which are committed, and `validator/compare_hls.py` reads those tables and the scans; its header gives the categories that pair a finding of the checker with a message of Apple's tools.

`validator/run-2026-12-04/` has the run's `index.tsv` and `run.txt` (`mediastreamvalidator` and `hlsreport` 1.24.5, their SHA-256, 300 s each and 180 s of grace, two at a time). `validator/extract-2026-12-04/` is the extract of that run. `validator/result-2026-12-07/` sets it beside the scans (`coverage.txt`, `rates.txt`, `table.txt`, `one_sided.txt`; `summary.json` for a program):

- Both tools reported on 84 of the 85 master playlists `mirage_hlscheck` reported on; the validator's data file for the other one is in its layout for interstitials, which `compare_hls.py` does not read.
- The average bit rate of a video playlist is within 0.1% in both on 481 of 481 playlists; a peak the validator prints for a variant is within 0.1% of the report's on 85 of 85, 42 of them combined with an audio rendition.
- `table.txt` has, per category, the manifests with a finding from both tools, from `mirage_hlscheck` alone and from Apple's tools alone, and then every message and issue of Apple's tools that falls in no category.

### Release 2.0.284 of Apple's tools on two of the streams: validator/release-2.0.284/

The comparison above was made with release 1.24.5. On 2026-12-10 `msv.py` ran release 2.0.284 of the tools on the two streams of the list whose findings `eval/public-ladders/` cites, `x36xhzz` (h001) and `pts_shift` (h016), and on the fault ladders (`eval/fault-ladders/`). `release-2.0.284/tools.txt` has the disk image, the package and its signature and the tools' SHA-256, and `rules_list.txt` the validator's `--rules.list`. The tools were taken from the unpacked package with `--tool-dir` and were not installed. From release 2.0 the validator writes a data file that `hlsreport` does not read unless the validator is given `--compatible-output`, so each stream was run twice:

- `compatible/`: `--validator-option=--compatible-output=full`, then `hlsreport` (`index.tsv`, `run.txt`). `compatible/extract/` is `msv_extract.py`'s, with `page_variants.tsv`, the page's table of variants: the two releases number the variants of an issue differently, 1.24.5 in the data file's order and 2.0.284 by rising bit rate. `extract-2026-12-04/page_variants.tsv` is the same table from the pages of the first run, added on 2026-12-10.
- `v3/`: the validator alone with its own data format, version 3.1 (`--no-report`). `v3/extract/` is `msv3_extract.py`'s.

The validator processed every segment of both streams in all four runs (320 of 320 and 328 of 328). `versions_diff.py` sets the extract of release 1.24.5 against `compatible/extract/` (`versions.txt`, `versions.json`):

- Both releases measured the same peak and mean bit rate on every media playlist (5 of 5 and 8 of 8).
- On `x36xhzz`, `hlsreport` 2.0.284 raises the same issue about segment boundaries, as a must and as a should, with the same values: a start time of 10.0 where it expects 10.033 on the two 30 fps variants, and at segment 8 an offset of 89.983 on the 1280x720 variant and of 90.0 on the 848x480 variant, "instead of 89.967"; the 1920x1080 variant is the one the issue does not name. `page_variants.tsv` gives the variants behind the numbers: the 1280x720 and 848x480 variants are 1 and 4 on the page of 1.24.5 and 4 and 3 on the page of 2.0.284.
- On `pts_shift`, `hlsreport` 2.0.284 raises "(Segment) Playlist vs segment duration mismatch" on all variants, as 1.24.5 does. In the validator's own format the same finding is message 535024, on the first segment of each of the 8 playlists (`v3/extract/messages.tsv`).
- The pages differ elsewhere: 22 issues on `x36xhzz` with 1.24.5 and 31 with 2.0.284, 19 titles on both; 20 and 28 on `pts_shift`, 16 on both. `versions.txt` lists them.
- None of the validator's own messages on `x36xhzz` (`v3/extract/messages.tsv`: 22 messages with 7 codes) is about segment boundaries. In release 2.0.284, as in 1.24.5, that issue is `hlsreport`'s, which reads the compatible data file. The validator's console says as much in that mode ("For a more comprehensive check against the HLS Authoring Specification, please run hlsreport on the JSON output"), the user guide of 2.0.284 calls `hlsreport` deprecated, and the manual page of `msvsummary`, the release's report tool for the new format, says that it "adds no checks of its own". We ran `msvsummary` on the two data files of `v3/`: its reports list the validator's messages and have no line about a boundary. The reports are not committed.

### Release 2.0.284 over the whole list, a first run that the connection cut short: validator/release-2.0.284/survey-2026-12-10/

On the owner's word (D-135) `msv.py` ran release 2.0.284 over the 124 HLS URLs of the list with the parameters of the first run: a limit of 300 s, two manifests at a time, `--compatible-output=full`, then `hlsreport`. The run started at 2026-12-10T23:15:56Z and finished at 2026-12-11T01:08:59Z, with a data file and a page for every manifest (`run/`). No comparison with the checker is drawn from it (P-105). The validator stops at its limit and writes what it has, and in this run it got less far than on 2026-12-04, for the connection of the day and not for the release:

- `validator/coverage_diff.py` sets two runs side by side by how far the validator got (`coverage.tsv`, `coverage.txt`). It reads `files.tsv` and `variants.tsv` of two extracts; `extract/` holds those two tables of this run, and the run's other tables are not committed. 23 manifests ran into the limit that release 1.24.5 had finished within on 2026-12-04. On 21 of them the validator processed less of a playlist than it had; the two others are `h139`, whose data file is in the layout for interstitials, and `h145`, of which release 1.24.5 had processed no segment. Over the list, 499 playlists were processed to the last segment, and 722 on 2026-12-04.
- Release 1.24.5, started again when the run had finished, was cut short as well (`check-1.24.5-a/`, `check-1.24.5-b/`). Of `h077` it processed 66 of the 2024 segments in the limit, where it had processed 1667 in 60.1 s on 2026-12-04, and of `h143` 271 of 445, where it had processed all in 98.8 s. `h001` took it 160.8 s, and 63.5 s on 2026-12-04.
- Release 2.0.284, started again alone on `h011` after that (`check-2.0.284/`), processed the 16 segments of its playlist in 6.9 s. In the run it had processed 5 of them in 346.8 s.
- Where both runs processed alike, the two releases measured alike: on the 77 manifests whose playlists both processed to the same segment counts, all 437 playlists with measured rates have the same peak and average in both.
- 17 URLs took release 1.24.5 to the limit and release 2.0.284 between 0.6 and 9.3 s. Their playlist cannot be fetched. Release 1.24.5 keeps trying and writes a data file with the header alone; release 2.0.284 stops, gives the playlist's kind as unknown and the reason in a message, such as an HTTP status or a certificate that is not valid.

What a tool says of a stream that it read a part of is not what it says of the stream. A rate measured over the first segments of a playlist need not be the playlist's, and an issue past the point the validator reached is not raised. The comparison with release 2.0.284 is to be drawn from a run in which the validator gets as far as it did on 2026-12-04, and `coverage_diff.py` is the check of that. Until then the comparison of `result-2026-12-07/`, made with release 1.24.5, is the one this directory has.

## Running it again

The streams are other people's and change or disappear, so a rerun is a new observation, not a check of this one. From the repository's root, with the three programs built (`docs/BUILD.md`) and Apple's HTTP Live Streaming Tools installed for the comparison:

```
python3 -I eval/public-survey/scan.py --list eval/public-survey/lists/candidates.tsv --bin build/macos-release --out <dir> --timeout 300 --jobs 3 --interleave
python3 -I eval/public-survey/survey_table.py --scan <dir> --out <tables>
python3 -I eval/public-survey/dash_recheck.py <dir> --tsv <tables>/dash_recheck.tsv --json <tables>/dash_recheck.json
python3 -I eval/public-survey/validator/msv.py --list eval/public-survey/lists/candidates.tsv --out <msv dir> --timeout 300 --grace 180 --jobs 2 --interleave
python3 -I eval/public-survey/validator/msv_extract.py <msv dir> --out <extract>
python3 -I eval/public-survey/validator/compare_hls.py --scan <dir> --extract <extract> --out <result>
```

The tables of this directory are reproduced from its committed scans and extract by the second, third and last commands, with the scans in the order of the table above.

The runs of `validator/release-2.0.284/`, with the tools of that release unpacked in `<tools>` and not installed:

```
python3 -I eval/public-survey/validator/msv.py --list eval/public-survey/lists/candidates.tsv --ids h001,h016 --out <msv dir> --timeout 300 --grace 180 --jobs 1 --tool-dir <tools> --validator-option=--compatible-output=full
python3 -I eval/public-survey/validator/msv_extract.py <msv dir> --out <extract>
python3 -I eval/public-survey/validator/msv.py --list eval/public-survey/lists/candidates.tsv --ids h001,h016 --out <msv3 dir> --timeout 300 --grace 180 --jobs 1 --tool-dir <tools> --no-report
python3 -I eval/public-survey/validator/msv3_extract.py <msv3 dir> --out <extract3>
python3 -I eval/public-survey/validator/versions_diff.py eval/public-survey/validator/extract-2026-12-04 <extract> --ids h001,h016
python3 -I eval/public-survey/validator/msv.py --list eval/public-survey/lists/candidates.tsv --out <msv dir> --timeout 300 --grace 180 --jobs 2 --interleave --tool-dir <tools> --validator-option=--compatible-output=full
python3 -I eval/public-survey/validator/coverage_diff.py eval/public-survey/validator/extract-2026-12-04 <extract> --out <dir>
```

`release-2.0.284/versions.txt` is reproduced from the committed extracts by the fifth command, and `release-2.0.284/survey-2026-12-10/coverage.tsv` and `coverage.txt`, and those of its three checks, by the last, each from its own `extract/`; the sixth is the run over the whole list. In the committed run `x36xhzz` was started from a list of its own, `release-2.0.284/list-x36.tsv`, whose one line is the first of `candidates.tsv`, and `pts_shift` from `candidates.tsv` with `--ids h016`; `run.txt` has both starts.
