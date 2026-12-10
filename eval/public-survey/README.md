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

`validator/msv.py` runs `mediastreamvalidator` and then `hlsreport` on every HLS URL of the list. Their own output, a data file and a page per manifest, is not committed. `validator/msv_extract.py` writes from it `files.tsv`, `variants.tsv`, `messages.tsv`, `issues.tsv`, `issue_details.tsv` (each issue with what the page prints under its title: the variants it names and the values it found; the page's footer, which has the time of the report, is left out) and `summary.txt`, which are committed, and `validator/compare_hls.py` reads those tables and the scans; its header gives the categories that pair a finding of the checker with a message of Apple's tools.

`validator/run-2026-12-04/` has the run's `index.tsv` and `run.txt` (`mediastreamvalidator` and `hlsreport` 1.24.5, their SHA-256, 300 s each and 180 s of grace, two at a time). `validator/extract-2026-12-04/` is the extract of that run. `validator/result-2026-12-07/` sets it beside the scans (`coverage.txt`, `rates.txt`, `table.txt`, `one_sided.txt`; `summary.json` for a program):

- Both tools reported on 84 of the 85 master playlists `mirage_hlscheck` reported on; the validator's data file for the other one is in its layout for interstitials, which `compare_hls.py` does not read.
- The average bit rate of a video playlist is within 0.1% in both on 481 of 481 playlists; a peak the validator prints for a variant is within 0.1% of the report's on 85 of 85, 42 of them combined with an audio rendition.
- `table.txt` has, per category, the manifests with a finding from both tools, from `mirage_hlscheck` alone and from Apple's tools alone, and then every message and issue of Apple's tools that falls in no category.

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
