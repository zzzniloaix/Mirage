# eval/alignment/

Do the manifests of a presentation describe the same media? Three checks, on packages made here with one fault each and on the public streams of `eval/public-survey/`:

- `mirage_hlscheck --align`: the renditions of one HLS master playlist against each other, and the start timestamps in their segments against where the playlists put them (`src/HlsAlign.h`);
- `mirage_hlscheck --marker-tag`: where each rendition marks a break (`src/HlsMarkers.h`);
- `mirage_crosscheck`: an HLS master playlist against a DASH MPD of the same presentation, the manifests only (`src/CrossManifest.h`).

Each record names its tool: the pairs and the kit name their own; the packages and the player runs of 2026-12-14 were made during the work that commits `d0945e9` to `2949791` record; the survey of 2026-12-14 and the kit's alignment run are of `2949791` (branch `feat/hlscheck-align`, release build). Apple's `mediastreamvalidator` and `hlsreport` were run in releases 1.24.5 and 2.0.284 (the second with `--compatible-output=full`); the files they wrote are not committed (P-101), the titles of their messages are, in `summary.txt`.

## The packages: `packages-2026-12-14/`

`make_align.py` adds one audio rendition to the `none` ladder of `eval/fault-ladders/` (a tone, 440 Hz over the main content and 880 Hz over the ad, AAC in MPEG-TS, 4 s segments) and writes four packages; `make_cmaf.py` repackages the same streams once with FFmpeg's dash muxer, which lists one set of CMAF segments in an HLS playlist set and in an MPD, and writes two more. Each directory has the package's manifests (`manifests/`, the segments are not committed) and the reports.

| Package | What is wrong |
|---|---|
| `control` | nothing: the audio marks the ad break where the video does |
| `marker-early` | the audio playlist has the break's discontinuity, cue and `EXT-X-CUE-MARKER` one segment early |
| `marker-only` | the audio playlist has `EXT-X-CUE-MARKER` alone one segment early; discontinuity, cue and dates are where the video's are |
| `audio-short` | three consecutive audio segments (12 s) after the ad are missing from the audio playlist, with no tag in their place |
| `cmaf-control` | nothing |
| `cmaf-audio-short` | the HLS audio playlist lacks segments 41 to 43 (12 s); the MPD lists them |

`EXT-X-CUE-MARKER` stands for any packager's own cue tag; every date and ID is made up.

`run_packages.sh` runs every tool over every package from a local HTTP server; `summarize_packages.py` writes `summary.txt`: what each tool says of a package that it does not say of the package's control.

| Package | `mirage_hlscheck --align --marker-tag` | `mirage_crosscheck` | Apple's tools, 1.24.5 | Apple's tools, 2.0.284 |
|---|---|---|---|---|
| `marker-early` | the marker is one segment early; discontinuity 1 is 3.989 s apart in the audio and the video | no MPD | segment timestamps too far apart; program date-time tags too far apart; different content duration between discontinuities | the same three |
| `audio-short` | the audio is 12.000 s shorter; its timestamps jump 12.011 s at segment #40 without a discontinuity; its timestamps are 11.989 s later than the video's after discontinuity 2 | no MPD | different content duration between discontinuities; playlist vs segment duration mismatch | different content duration between discontinuities |
| `cmaf-audio-short` | the audio is 11.957 s shorter; its timestamps jump 11.989 s at segment #41 without a discontinuity; its timestamps are 11.989 s later than the video's; its PROGRAM-DATE-TIME jumps there | the audio is 11.989 s shorter in the playlist than in the MPD; from `seg_5_00044.m4s` on the two put the same segments 11.989 s apart, and the MPD lists 3 segments the playlist does not | different content duration between discontinuities; playlist vs segment duration mismatch | the same two |

`summary.txt` has the lines of each tool, with the detail lines of Apple's messages. On `marker-only` the marker check reports the marker one segment early and neither release of Apple's tools says anything it does not say of `control`. The other three faults every tool reports. They differ in what they name: Apple's tools name the two durations between discontinuities and, in three of the four runs on the two packages with a hole, the segment in front of the hole as longer than its playlist entry (`a_039.ts`, `seg_5_00040.m4s`; release 2.0.284 on `audio-short` does not); the alignment check names the segment behind the hole as the one at which timestamps jump; the cross-check names the segments one manifest lists and the other does not. On `cmaf-control` `mirage_hlscheck` reports `BANDWIDTH` below the measured peak: FFmpeg's muxer declares the average.

The third line of the alignment check on `audio-short` restates the second from the other side; whether the two are folded into one is open (P-106).

## The player across the faults: `play-2026-12-14/`

`play_packages.sh` plays each TS package in `mirage` from a local server and writes the player's report of audio against video. On `audio-short` the sound is 12.014 s ahead of the picture (95th percentile) once playback is past the hole, with no stall; on `control` from the same position 5 ms. `marker-early` and `marker-only` play as `control` does: this player keeps time by timestamps and does not read the markers.

## Public streams, rendition against rendition: `survey-2026-12-14/`

`align_survey.py` runs `mirage_hlscheck --align-only` over the 122 HLS URLs of `eval/public-survey/validator/extract-2026-12-04/files.tsv` (two of its 124 rows have no URL), two at a time, 300 s each. Seven ids on which a playlist could not be fetched or the time ran out were run again, once or twice; `merge_survey.py` keeps the last complete attempt of each (`retries.txt`).

- 83 master playlists were checked. Of the other 39, 21 are media playlists, which the tool does not take, 17 could not be fetched (403, 404, other 4xx, a 5xx, a time-out) and of 1 (`h137`, 73 playlists) one playlist could not be fetched in any attempt.
- Of the 545 playlists of the 83, a segment's head was read in 334; the others were compared as playlists only.
- 58 of the 83 have no error and no warning, 17 have warnings only, 8 have errors.
- The 8 with errors: `h224`, `h225` and `h226`, three signals of the kit below, whose segments do not begin where the playlists say; `h016` (Mux's `pts_shift`: timestamps that jump at the second segment, audio muxed 2.3 s before the video), `h017` and `h065` (two of Shaka's demo assets: subtitle playlists without the video's discontinuity, or 166 s shorter than the video), `h023` (muxed audio 10 s later than the video in a segment) and `h028` (audio renditions whose dates are off the video's).
- The most frequent warning is segment boundaries that differ between variants (48 findings).
- In the reports of `h131`, `h137`, `h138` and `h344`, here and in `survey-2026-12-13/`, the Chinese, Japanese and Korean characters of the playlists' rendition names are written as JSON `\uXXXX` escapes; the reports parse to what the tool wrote.

`survey-2026-12-13/` is the first run, with the tool of `664b47d`, three at a time. That tool dropped a segment whose head it could not read and concluded from the rest: it reports `h224`, `h225` and `h226` aligned. A run between the two is not committed: the tool then reported every head it could not read, and on a slow link heads that arrived cut short were reported as segments in the wrong place. The tool now concludes only from a head that arrived whole and asks once more for one that did not.

These are test and demonstration streams, some made to show a defect; the counts say nothing about services.

## Public streams, HLS against DASH: `pairs-2026-12-13/`

`pairs.py` lists candidate pairs among the survey's 379 manifests: an HLS URL and a DASH URL of one host whose directories are equal once the formats' names are taken out of them, and, where a directory has several of either, whose file names are equal once the usual words are taken out (`master_ec3.m3u8` goes with `dash_ec3.mpd`): `pairs.tsv`, 37 pairs. A candidate is not a claim that the two are one presentation. `cross_survey.py` runs `mirage_crosscheck` on each (`index.tsv`, `<id>.json`, `<id>.txt`); the tool is that of commit `64f62a3`.

- 26 were compared. Of the other 11, 3 are HLS media playlists, 1 is live, which the tool does not compare, and 7 could not be fetched.
- 23 of the 26 agree, 1 has warnings only (subtitles that an MPD gives as one file of 60 s and a playlist as 16 segments of 64 s, paired by language) and 2 have errors, both of Dolby's Dolby Vision Online Delivery Kit: `x031` (`cbcs/P10_25`) and `x032` (`cbcs/P10_4_25`).

Two earlier runs are not committed. The first took the first MPD of a directory for every playlist in it, so that it paired an E-AC-3 audio rendition with an AAC Representation and reported their lengths as an error on three pairs; `pairs.py` now pairs by file name within a directory, and the tool grades a difference in length as an error only between two that list the same segments. The second paired renditions with WebM Representations whose segments an MPD addresses by Cues, which the tool does not read; it now pairs no rendition with a Representation that lists no segment.

## The kit the two belong to: `kit-2026-12-13/`

The kit has 24 signals with a `master.m3u8` and a `dash.mpd` side by side: 12 profiles and frame rates, each clear and encrypted (`cbcs`); the survey's lists name 11 of them. `pairs.tsv` lists all 24 and `cross_survey.py` ran `mirage_crosscheck` on each. Three whose MPD could not be fetched in the run were run again the next day (`retries.txt`).

- 19 signals agree; 5 have errors, all of them `cbcs` and of profile 10: `P10_25`, `P10_1_25`, `P10_1_30`, `P10_4_25`, `P10_4_30`. Every clear signal agrees, those five profiles included, and so does every `cbcs` signal of profiles 5 and 8.
- Each signal is one MP4 file per rendition, which the MPD addresses by the file's Segment Index and the playlist by `EXT-X-BYTERANGE`. `check_kit.py`, which uses neither tool of this repository, sets the two side by side for every video variant of the five signals and of two that agree (`ranges.tsv`), and reads the box type at every offset where they differ.
  - In `cbcs/P10_25` one variant of four differs: 3 of 24 segments have the same range, and from the fifth segment on the playlist's offset is 6 bytes before the index's (`cbcs-P10_25-v0-ranges.tsv`, written by `check_ranges.py`, has every segment).
  - In the other four signals every one of the 16 video variants differs in every segment: no range is the same, and the playlist's offset falls behind the index's by 594 bytes more with every segment at 25 frames a second and by 714 bytes more at 30.
  - At all 388 offsets of the index where the two differ the file has a `moof` box; at none of the playlist's 388.
  - Where the two agree they still differ in the size of the last segment, which the playlist runs to the end of the file; `mirage_crosscheck` compares offsets.
- `kit_sizes.py` (`sizes.tsv`) sets the sizes of the segments side by side: in the four signals encryption added 647 bytes to every segment at 25 frames a second and 767 at 30, and the encrypted playlists are 53 bytes a segment above the clear ones; in `cbcs/P10_25` 641 against 647 in one segment. The playlists describe another encryption of the same clear files.
- `kit_demux.py` (`demux-cbcs-P10_1_25-v0/`) reads one variant with FFmpeg's demuxer through two local playlists that differ in the byte ranges alone, without the key: by the index's ranges 1167 video packets from the start and 100 from each of 10, 20 and 30 s; by the published ranges 1156 from the start and none from the three positions.
- `kit-align-2026-12-14/`: `mirage_hlscheck --align-only` on each of the 24 (`kit_align.sh`). It reports the same 5 signals, as segments that do not begin where the playlist says; one signal was run again after a time-out (`retries.txt`).
- Apple's tools (1.24.5, `eval/public-survey/validator/extract-2026-12-04/`) report on three of the kit's HLS URLs that the survey lists, `h224`, `h225` and `h226`, all among the five, that video segments must start with an IDR frame and that segments are not independent, and on none of the kit's other URLs listed; whether that is this defect was not tested.

## A live stream: `live-2026-12-13/`

`mirage_hlscheck --align-only` twice, seconds apart, on a public live stream (Shaka's `player-source.m3u8`, 12 playlists of about 900 segments): both runs find the renditions aligned, placed by media sequence number since the playlists carry no dates. The timestamps of three audio renditions and of two or three variants were not read in either run. One stream, without a fault: it shows that the check runs on a live playlist, not what it finds there. `mirage_crosscheck` does not compare live manifests.

## What is not here

A fault in a live stream; a pair of manifests of one presentation that share no segment and differ; a player other than this one on the faulty packages or on the five signals of the kit; a decoder on the kit's signals, which need a key; tests of `--align` through the fetching code.
