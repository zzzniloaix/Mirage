# The two defects of DASH playback fixed by D-142: what shows that they are, and what does not

**Added on 2026-12-23:** the window run that this record lacks is `../dash-open-window-2026-12-23/`, and the run with the lock taken out is now the committed test case `[.dash_race]`. Nothing below was changed.

2026-12-22, branch `fix/dash-open`, on `docs/dash-playback-record`. The
decision, the causes and the means are in `docs/DECISIONS.md`, D-142. This
directory holds what was run. **Nothing here was run in the player's
window.**

## The crash

- **Where the player ended** (`crash-reports.txt`): the faulting thread of
  each of the four macOS crash reports of the player on this machine, of
  2026-12-21 (one) and 2026-12-22 (three, between 11:23 and 11:31). They
  are from runs of the player on DASH inputs that are not committed; none
  is from the record of 2026-12-22, whose runs began later and met no
  crash. All four are inside libxml2's
  `xmlCleanupParser`, called from libavformat: three on the thumbnail
  thread (`ThumbnailStrip::decode_loop`), one on the scrub thread
  (`ScrubDecoder::decode_loop`, in its open). Two end on `abort()` from a
  pointer freed that was not allocated, two on a corrupt lock in
  `xmlFreeMutex`. The file was written by a script from the system's
  reports, which are not committed.
- **Where FFmpeg calls it**: `libavformat/dashdec.c` of FFmpeg 8.1.1,
  `parse_manifest()`, after `xmlFreeDoc()`: once in the open, and again from
  `refresh_manifest()` while a live MPD is read. The source read was a
  copy of the 8.1.1 release; that it is the source of the Homebrew library
  the player links was not checked beyond the version.
- **The test** (`tests/test_dash_gate.cpp`, "one MPD opened from eight
  threads at once"): eight threads each open a local static MPD 100 times
  through `dashgate::open_input`. The MPD's one file does not exist, so
  each open fails, after the demuxer has parsed the MPD and called
  `xmlCleanupParser`.
- **With the lock taken out, and with it in** (`lock-taken-out.txt`): the
  same test with `open_input` going straight to `avformat_open_input`
  ended by a signal in 5 runs of 5; with the lock, in 0 of 5. The changed
  source is not committed; the file says what the change was.
- **The unit tests** (`tests.txt`).

## The open given up

- **The test** (`tests/test_dash_open_net.cpp`, `mirage_tests "[.net]"` with
  `MIRAGE_OPEN_URL`; not part of a default run): opens the URL through
  `Demuxer::open` with the network logger installed, as the player's
  playback does but without the deduplicated copy of an HLS multivariant
  playlist that the player's session hands it, and ten times a second asks
  the watchdog's question by the rule before D-142 and by `OpenStall`. It
  does not end the open, whatever either rule says.
- **The runs** (`net/open_1.txt` to `open_9.txt`, one for each URL of
  `net/urls.txt`, which are the distinct URLs of
  `tests/dash_gui_streams.txt`. `net/run_net.sh <this directory> <mirage_tests>`
  wrote them: the test's own lines, the log lines of FFmpeg and of the
  player left out. Each file's last line, `[exit status 0]`, is the status
  of the filter that kept those lines, not of the test; the test's result
  is the `All tests passed` or `test cases` line before it):

| Run | URL | Open | Demuxer | Live MPD | Requests finished | Unmetered answers | Rule before D-142 gives up | `OpenStall` gives up | Longest standstill |
|---|---|---|---|---|---|---|---|---|---|
| 1 | `dash.akamaized.net/…/elephants_dream_480p_heaac5_1.mpd` | failed, 3.1 s | none | no | 1 | 1 | never | never | 1.7 s |
| 2 | `dash.akamaized.net/…/MultiRate.mpd` | succeeded, 9.0 s | dash | no | 5 | 8 | never | never | 1.0 s |
| 3 | `dash.akamaized.net/…/MultiResMPEG2.mpd` | succeeded, 5.3 s | dash | no | 1 | 4 | never | never | 1.1 s |
| 4 | `dash.akamaized.net/…/1.mpd` | succeeded, 9.4 s | dash | no | 5 | 8 | never | never | 1.1 s |
| 5 | `dash.akamaized.net/…/manifest.mpd` | succeeded, 20.0 s | dash | no | 11 | 20 | never | never | 1.0 s |
| 6 | `devstreaming-cdn.apple.com/…/master.m3u8` | succeeded, 71.4 s | hls | no | 56 | 0 | never | never | 3.3 s |
| 7 | `livesim2.dashif.org/…/Manifest.mpd` | succeeded, 6.8 s | dash | yes | 3 | 4 | never | never | 1.7 s |
| 8 | `rdmedia.bbc.co.uk/…/avc-full.mpd` | succeeded, 151.1 s | dash | no | 47 | 129 | never | never | 1.8 s |
| 9 | `storage.googleapis.com/…/dash.mpd` | succeeded, 33.7 s | dash | no | 1 | 24 | at 21.4 s | never | 1.6 s |

- **What they show**:
  - **angel-one** (run 9): the open succeeded after 33.7 s. The rule
    before D-142 would have given it up at 21.4 s, where the record of
    2026-12-22 has the player give it up at 21.4 and 21.3 s; `OpenStall`
    never would have. One request finished in the whole open, the MPD's,
    and 24 URLs of the demuxer's own requests answered, one for each
    Representation; the readout never stood still for more than 1.6 s.
  - **The other MPDs**: neither rule would have given any of them up, the
    BBC testcard's 151 s included, which the rule before D-142 got through
    on its finished requests.
  - **HLS** (run 6): 0 unmetered answers in 56 finished requests, so the new
    count adds nothing to what the watchdog sees of an HLS open.
  - **The live MPD** (run 7) is the one context taken as a live MPD; the
    static ones are not.
  - **Elephants Dream** (run 1) fails to open, as in the record of
    2026-12-22, so its test fails; the file's `test cases` line says so.

## What this record does not show

- **The player's window.** That the player no longer ends at the start of
  a DASH session, that it opens angel-one and plays it, and what the
  thumbnails and the scrub preview do now that their opens follow one
  another: none was looked at. `tests/dash_gui.sh` was not run after the
  change; `tests/dash_gui_streams.txt` still expects angel-one's open to be
  given up, and the README's table still says so.
- **The crash in the player itself, before and after.** The record of
  2026-12-22 met no crash in 33 runs of the player, so a run without one
  after the change would show little. What shows the cause is the four
  reports and the test with the lock taken out.
- **A live MPD's reads under the lock.** The live URL's open and stream
  probe ran under it (the run says whether the context was taken as a live
  MPD). No packet was read after the open, and no two contexts read a live
  MPD at once.
- **An open that the watchdog should give up.** No run here met a server
  that stalls; that case is in the unit tests of `OpenStall` only.
- **HLS in the player.** The HLS URL's run shows that its requests add
  nothing to the new count. The player's own HLS open, with the
  deduplicated playlist, was not run.
- **Other machines.** One Mac, one network, one evening.
