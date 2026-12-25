# eval/linux_ci/: the Linux build on GitHub's hosted runners

The Linux build of `docs/BUILD.md` steps 6 and 7, made on GitHub's hosted runners instead of the machine of the measurements, which has no container runtime (`docs/DECISIONS.md` D-143).

**Three runs are recorded**, all of 2026-12-25 on both runners. The first, at `ac7876f`: the image built on each runner; one unit test case failed on each, a different one. The second, at `a224d06`, after D-144: every unit test case that is not skipped passed on each. The third, at `fe0f9b8`, after D-145: as the second, and the rerun's own verdict is PASS, so both jobs are green. In all three the rerun ran, with Mirage's scores equal to FFmpeg's on each runner and not equal to the scores committed from macOS. The three sections "The run of 2026-12-25 at ..." below have what they show. Nothing else about Linux is measured.

| File | What it is |
|---|---|
| `../../.github/workflows/linux-build.yml` | the workflow: one job per runner, `ubuntu-24.04` (x86-64) and `ubuntu-24.04-arm` (arm64) |
| `run.sh` | the job's phases, which also run by hand on a Linux machine with Docker |
| `collect.sh` | makes a record directory here from a downloaded artifact |
| `rerun_verdict.py`, `tests/` | the default rerun's verdict, which is the rerun phase's exit status (D-145), and its tests: `python3 -I -B -m unittest discover -s eval/linux_ci/tests` |
| `<date>-<runner>/`, `<date>-<runner>-<commit>/` | a record: `2026-12-25-ubuntu-24.04/` and `2026-12-25-ubuntu-24.04-arm/`, the two jobs of the run at `ac7876f`; `2026-12-25-ubuntu-24.04-a224d06/` and `2026-12-25-ubuntu-24.04-arm-a224d06/`, those of the run at `a224d06`; `2026-12-25-ubuntu-24.04-fe0f9b8/` and `2026-12-25-ubuntu-24.04-arm-fe0f9b8/`, those of the run at `fe0f9b8` |

## What a run does

Each job, on its runner:

1. **Checks out** the repository with its whole history and without credentials in `.git`, which is the image's build context (`docker/README.md`).
2. **Builds the image**, `docker build -f docker/Dockerfile -t mirage-eval <clone>`, as `docker/README.md` gives it. The Dockerfile is used as it is: it builds x264, libvmaf 3.1.0 and FFmpeg 8.1.1 from their pinned sources, and configures and builds the `linux-release` preset (`mirage_vmaf`, `mirage_hlscheck`, `mirage_dashcheck`, `mirage_crosscheck` and `mirage_tests`) from the checked-out commit. Output: `build.log`.
3. **Runs the unit tests** in the image, `perl -e 'alarm 900; exec @ARGV' build/linux-release/mirage_tests '~[audio]'`, the form and the limit of `docs/BUILD.md` step 4. The container is started with `--init`: as the container's first process the tests would not get the alarm's signal. Exit status 142 means the limit stopped them. Output: `tests.txt`.
4. **Reruns committed measurements** with the image's command, `eval/run_all.sh`, into `rerun/`. By default the three 300-frame steps that read Apple's CDN, the command of `eval/run_all/2026-10-29-d055/`:

   ```
   eval/run_all.sh <out_dir> --only defaults-300,pooling-defaults-300,ladder-300 --jobs 4
   ```

   It scores the first 300 frames of the four pairs of bipbop 16x9 with Mirage and with FFmpeg's libvmaf filter, checks `mirage_vmaf --ladder` against them, pools them, and compares every per-frame score with the committed ones of `eval/consistency/defaults-300/`, `eval/consistency/ladder-300/` and `eval/pooling/defaults-300/` (`eval/README.md`, "What 'as committed' means"). Its exit status is 0 when everything compared is as committed and 1 when a step failed or something differs; `rerun/rerun_check.md` says what. Output: `rerun.log` and `rerun/`.
5. **Writes the environment**: the runner's kernel, distribution, CPU and Docker, and from inside the image its distribution, compilers, CMake, FFmpeg with its configuration line, libvmaf, x264, the Dockerfile's configure lines, the commit, the FetchContent commits and the built programs' SHA-256. Output: `environment.txt`, and `packages.txt`, the image's Debian packages.
6. **Uploads** the directory as one artifact, `linux-ci-<runner>`, whether the phases before it passed or not. `run.txt` in it has the date, the runner, the commit and each phase's exit status.

A job is red when a phase's exit status is not 0. **For the default rerun that status is `rerun_verdict.py`'s, not `eval/run_all.sh`'s** (D-145, since `fe0f9b8`; the two runs before it are red for the rerun's status 1, and the run at `fe0f9b8` is green). `eval/run_all.sh` exits 1 when a step failed or when an output is not as committed, and the committed outputs are macOS's, which no Linux run of the records reproduces to every digit. The verdict is PASS when every step ran, no command timed out or failed to start, and every comparison of Mirage with FFmpeg made in the rerun (each run's `delta.json`) has the status PASS; it lists, without counting them, the steps whose outputs are not as committed and `ladder_check.py`'s own verdict. `run.txt` keeps `eval/run_all.sh`'s status as `rerun_exit` and has the verdict as `rerun_verdict`; `rerun_verdict.txt` has its reasons, which the job's summary page shows too. A rerun with other options (`skip-full`) keeps `eval/run_all.sh`'s status: its committed runs have pairs that fail by design, which the verdict's rule would refuse.

**Two comparisons are in a rerun**, and they answer different questions. `rerun/consistency/defaults-300/plain/delta.md` sets Mirage against FFmpeg's libvmaf filter on the runner itself, which is what the consistency record claims. `rerun/rerun_check.md` sets both sides against the scores committed from macOS on Apple Silicon, at full precision; whether another compiler or another architecture gives those is the image's first measurement (`docker/README.md`), and a difference there is not a failure of the first.

**Left out of the default rerun**: the 24 other steps of `eval/run_all.sh`. Of the four over every frame, `acceptance-full` and `defaults-full` each took between 2557 s and 3090 s on the machine of the measurements (`eval/README.md`). Of the 20 others, five need the programs of three older commits, which `run_all.sh` builds with their `macos-release` preset; those commits configure the player too (`docs/BUILD.md` step 6), and that has not been tried on Linux either. Started by hand, the workflow offers the 23 steps that are not over every frame as `skip-full` (`eval/run_all.sh <out_dir> --skip-full --jobs 4`). Every step reads public streams only, or clips it encodes itself.

## Starting a run

- **By a push to the branch `ci/linux-build`**: the workflow runs for no other branch. This is the only way while the workflow file is not on the default branch.
- **By hand**, once the file is on the default branch: the repository's Actions page, "Linux build", "Run workflow", or `gh workflow run linux-build.yml -f rerun=300-frame`. GitHub's documentation says a `workflow_dispatch` event starts a run only if the workflow file exists on the default branch.
- **On a Linux machine with Docker**, without GitHub, from a full clone:

  ```
  eval/linux_ci/run.sh image <dir>
  eval/linux_ci/run.sh tests <dir>
  eval/linux_ci/run.sh rerun <dir>
  eval/linux_ci/run.sh environment <dir>
  ```

The workflow needs no secret. Its token can only read the repository (`permissions: contents: read`), and nothing in it writes to the repository: a record is committed by a person, below.

## From an artifact to a record

```
gh run download <run id> -n linux-ci-ubuntu-24.04 -D <artifact_dir>
eval/linux_ci/collect.sh <artifact_dir>
```

or download the artifact's zip from the run's page and unpack it. `collect.sh` writes `eval/linux_ci/<date>-<runner>/`, the date and the runner of the artifact's `run.txt`, for example `2026-12-24-ubuntu-24.04-arm/`; a second argument gives another name, as two runs of one day on one runner need. Before anything reaches the repository it works on a copy in a temporary directory:

- it leaves out the files that are not text, the logs that `eval/consistency/` compresses (`*.xz`) aside. With the default rerun there is none; with `skip-full` they are the programs `run_all.sh` keeps under `builds/` and the clips it encodes;
- it replaces the runner's directories (`/home/runner/...`) and the collecting machine's home directory and paths with placeholders;
- it searches every text file, and every `*.xz` log where `xz` is installed, for what is left of a home directory's path or an e-mail address, and writes nothing if it finds one. `--reviewed` writes the record anyway, after the listed strings were read: the unit tests, for one, use made-up paths under a home directory as their fixtures, which a failing test prints;
- it writes `collect.txt`, what it left out and replaced, and `SHA256SUMS`.

It never overwrites a record, commits nothing and changes no other file. The record is then read and committed by hand.

A record's layout:

| Path | What it is |
|---|---|
| `run.txt` | the date, the runner, the commit, the workflow run and each phase's command and exit status |
| `environment.txt`, `packages.txt` | the runner and the image, as above |
| `build.log` | the output of `docker build --progress=plain` |
| `tests.txt` | the output of `mirage_tests '~[audio]'` |
| `rerun.log`, `rerun/` | `eval/run_all.sh`'s console output, and its output directory as `eval/README.md` describes it: `run_all.md`, `rerun_check.md`, `logs/` and the rerun outputs |
| `rerun_verdict.txt` | the default rerun's verdict and its reasons (`rerun_verdict.py`); in records made since D-145 |
| `collect.txt`, `SHA256SUMS` | what `collect.sh` did, and the checksums of the record's files |

## After a run

The statements "not yet built on Linux" and MEASUREMENT PENDING in `docs/BUILD.md`, `docker/README.md`, `eval/README.md` and this file stay until a record is committed, and then change only to what that record shows, with its directory named: that the image built, that the tests passed and how many, that the rerun compared as committed or what differed, each for the runner and the commit of that record.

## The run of 2026-12-25 at `ac7876f`

Workflow run 51741631516, started by the push of `ac7876f` to `ci/linux-build`; records `2026-12-25-ubuntu-24.04/` (x86-64, AMD EPYC 9V74, 4 CPUs) and `2026-12-25-ubuntu-24.04-arm/` (arm64, Neoverse-N2, 4 CPUs). Each statement is of that commit and those two runners.

- **The image built** on both (`run.txt`: `image_exit: 0`; `build.log`): x264, libvmaf 3.1.0, FFmpeg 8.1.1 and the `linux-release` preset in Debian 13.
- **Unit tests** (`tests.txt`), `mirage_tests '~[audio]'`, 781 test cases on each runner: 773 passed, 1 failed, 7 skipped; the program's exit status was 42.
  - x86-64: "vmafcolor::verified: not NV12 or NV21, which libswscale converts differently with more threads" failed, 2 of 694,890 assertions. One swscale thread and four gave the same bytes for NV12 and for NV21 with a change of matrix, where the test asked for other bytes. On arm64 the case passed.
  - arm64: "vmafproc: the machine's cores and the process's memory" failed, 1 of 694,890 assertions. `getrusage`'s peak resident size was 138,125,312 bytes, 380,928 under the resident size read from `/proc/self/statm` just before it. On x86-64 the case passed.
  - The 7 skipped are the same on both: 4 for want of an HEVC encoder, 1 of a VP9 encoder and 1 of an AV1 encoder in the image's FFmpeg, and the SCTE-35 vectors case that is skipped wherever `MIRAGE_SCTE35_VECTORS` names no file (D-107).
- **The rerun** (`rerun/rerun_check.md`, `rerun/run_all.md`), the three 300-frame steps over Apple's bipbop ladder; all three ran, and `eval/run_all.sh` exited 1 because outputs differ from the committed ones:
  - **Mirage against FFmpeg on the same runner** (`rerun/consistency/defaults-300/plain/delta.md`): PASS for the 4 pairs on both runners, 300 of 300 frame pairs each, max |delta| 0.000000.
  - **Against the outputs committed from macOS on Apple Silicon**: no pair's per-frame scores are all the same. On arm64, 75 to 104 of a pair's 300 Mirage scores differ, by at most 0.000006, and 6 to 12 frames of FFmpeg's metrics differ. On x86-64, 290 to 300 of 300 differ, by at most 0.336439, and all 300 frames of FFmpeg's metrics differ. Why is not examined.
  - **`ladder_check.py`**: FAIL on both runners, for the key `alignment` alone; 0 of each pair's 300 frames differ between the ladder's pair and the pair scored on its own (`rerun/consistency/ladder-300/top-rung/check.md`). The committed run's verdict was SAME.
  - `pooling.json` differs from the committed one, as the scores it pools do.
- `collect.sh` listed one string in each `build.log`, `getty@tty1.service`, the name of a systemd unit in the package installation's output; the records were written with `--reviewed` (`collect.txt`).

Not shown by this run: any measurement over every frame (the rerun was of 300-frame steps), the player (the preset does not build it), and wall times that can be cited (a hosted runner).

## The run of 2026-12-25 at `a224d06`

Workflow run 51781948250, started by the push of `a224d06` to `ci/linux-build`, which has D-144's two changes; records `2026-12-25-ubuntu-24.04-a224d06/` (x86-64, Intel Xeon 6975P-C, 4 CPUs) and `2026-12-25-ubuntu-24.04-arm-a224d06/` (arm64, Neoverse-V3, 4 CPUs). The runners' CPUs are not those of the first run.

- **The image built** on both (`image_exit: 0`).
- **Unit tests** (`tests.txt`): 781 test cases on each runner, 774 passed, 7 skipped, none failed; exit status 0. The two cases that failed at `ac7876f` pass. On x86-64 the NV12 and NV21 case warns, as D-144 has it, that one swscale thread and four gave the same bytes with a change of matrix. The 7 skipped are those of the first run.
- **The rerun**: as at `ac7876f`, figure for figure. Mirage against FFmpeg on the same runner: PASS for the 4 pairs on both, max |delta| 0.000000 as `delta.md` prints it. Against the outputs committed from macOS: on arm64 75 to 104 of a pair's 300 Mirage scores differ, by at most 0.000006; on x86-64 290 to 300, by at most 0.336439; the pooled means are those of the first run on each architecture. `ladder_check.py`: FAIL for the key `alignment` alone, 0 frames. `eval/run_all.sh` exited 1, and the job is red for it: the run was made before D-145.
- `rerun_verdict.py`, run on the two records' `rerun/` afterwards on the machine of the measurements, gives PASS for both, and for the two of the first run. The run at `fe0f9b8`, below, is the first in which a runner used it.
- `collect.sh` listed `getty@tty1.service` in each `build.log` and, on arm64, `ffmpeg-devel@ffmpeg.org` in `tests.txt`, the mailing list's address in a message FFmpeg's H.264 decoder prints; the records were written with `--reviewed`.

Not shown by this run: what the first does not show either.

## The run of 2026-12-25 at `fe0f9b8`

Workflow run 51785459251, started by the push of `fe0f9b8` to `ci/linux-build`, which has D-145's verdict; records `2026-12-25-ubuntu-24.04-fe0f9b8/` (x86-64, AMD EPYC 9V74, 4 CPUs) and `2026-12-25-ubuntu-24.04-arm-fe0f9b8/` (arm64, Neoverse-N2, 4 CPUs).

- **The image built** on both (`image_exit: 0`).
- **Unit tests**: 781 test cases on each runner, 774 passed, 7 skipped, none failed; exit status 0.
- **The rerun**: as in the two runs before, figure for figure: Mirage against FFmpeg on the same runner PASS for the 4 pairs, max |delta| 0.000000; against the outputs committed from macOS at most 0.000006 on arm64 and 0.336439 on x86-64; `ladder_check.py` FAIL for the key `alignment` alone, 0 frames. `eval/run_all.sh` exited 1 (`rerun_exit: 1`).
- **The verdict** (`rerun_verdict.txt`; `run.txt`: `rerun_verdict: PASS`): PASS on both runners, with the three steps listed as not as committed and `ladder_check.py`'s FAIL listed, neither counted. The rerun phase exited 0 and both jobs are green: the first run in which every phase's exit status is 0.
- `collect.sh` listed the same strings as in the run at `a224d06`; the records were written with `--reviewed`.

Not shown by this run: what the first does not show either. A verdict of FAIL has been seen in the script's tests only, not on a runner.

## Limits

- **A hosted runner is a shared virtual machine.** Its wall times are not measurements and are not to be cited as such; a record shows that something built, passed or compared, on the CPU model its `environment.txt` names.
- **One build option is for Linux alone.** `CMakeLists.txt` undefines the macro `unix` for `src/Scte35Events.cpp` and `src/PlaylistEvents.cpp` there: GCC and Clang predefine it on Linux in the GNU dialects, and the two files name a parameter and a variable `unix`. The sources and the macOS build are unchanged (D-143).
- **The image is not the build of `docs/BUILD.md` step 6 alone.** It is Debian with GCC, and FFmpeg configured with fewer external libraries than Homebrew's ffmpeg-full (`docker/README.md`): the unit tests that need libx265, a VP9 or an AV1 encoder skip themselves there.
- **Debian's packages are not pinned** (`docker/README.md`), so two runs of one commit can differ in them; `packages.txt` lists them.
- **The actions are named by major version tag**, `actions/checkout@v4` and `actions/upload-artifact@v4`, both GitHub's own. Pinning them by commit SHA is left open: the SHAs could not be known with certainty where the workflow was written. Newer major versions of both exist.
- **The arm64 runner.** GitHub's documentation lists `ubuntu-24.04-arm` among the standard runners for public repositories. If the repository is not offered it, that job waits for a runner that does not come and the other job is unaffected; the label is one line of the workflow's matrix.
- **An artifact is kept by GitHub for a limited time** (its default retention), so a run that is to count is collected and committed.
