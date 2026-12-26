# Decision Log

Purpose: material for the paper's design-rationale section, and the owner's basis when defending the design (see hard rule 4 of the VMAF work order).

Each entry records the decision, the alternatives, the rationale, who decided and the date.

**Only the owner makes design decisions** (hard rule 3 of the work order). The agent only makes measurement and process choices. Those entries are listed separately below and stay marked as pending until the owner confirms them.

A pending entry is append-only (D-060): what is found after it was written goes in dated lines of its own before its **Who**, such as `- **Correction** (date): …`, and the text above them stays as written. Since D-060 the entries say "agent" alone in their **Who** lines; `docs/AI_CONTRIBUTIONS.md` names the model.

Since 2026-11-02 the **Who** lines name the owner as "owner" alone: on that day the owner decided that their name comes off the repository's text, and it was taken out of the earlier **Who** lines, the only change made to those entries.

---

## Design decisions (owner)

The remaining open items are listed in the "Decisions needed from the owner" section of `docs/VMAF_GAP_REPORT.md`. Those still open after Phase 1, each with its options and measurements, are in `docs/PHASE1_DECISIONS_PENDING.md`.

### D-001 Order within Phase 1: the §5 consistency check comes first

- **Decision**
  - The work order's Phase 1 = §8 + §1 + §5, submitted as one PR as the work order requires.
  - Order within Phase 1:
    1. §5: build a per-frame delta tool comparing Mirage with FFmpeg's libvmaf filter, and find the cause of the discrepancy Phase 0 found (640x360, first 300 frames, mean |Δ| 5.28, Mirage higher on every frame). Alongside it, do only the minimal §8 needed to reproduce runs: document the Python 3.13 venv approach to glad generation (see P-003).
    2. §1: the VMAF core (PTS pairing, configurable model / scaler, etc.).
    3. §8: full reproducible packaging.
    4. Re-run §5 and commit the delta report to `eval/`.
  - Phase 2 onward follows the work order's dependency order. Phase 2 doesn't start until §5 passes.
- **Alternatives**
  - §8 first: pin the build environment before any measurement. The cost is that VMAF correctness is delayed, and #10 (license) and #11 (build strategy) have to be decided first.
  - §1 first: finish the analyzer core, then verify it with §5. The cost is building on an unexplained 5-point discrepancy, and #2–#7 have to be decided first.
  - Split Phase 1 into three PRs, 1a / 1b / 1c. Not chosen: it conflicts with hard rule 5 of the work order (one PR per phase).
- **Rationale**
  - Every score in the paper depends on §5 passing, and the work order also asks for §5 to be done early.
  - The cause of the discrepancy may directly decide #3 (the default scaler).
- **Known cost**: §1's changes may shift the scores again, so §5 has to be re-run after §1. The Phase 1 PR will be large.
- **Correction**: the first draft of this entry (2026-10-22) listed §1 and §8 as Phase 2 and Phase 3, which doesn't match the work order's phases. The cause was the agent's wording of the options when asking, not the owner's decision. After reading the work order, the owner confirmed the current wording.
- **Who**: owner
- **Date**: 2026-10-22

### D-002 Default reference mode: top-rung (mode B)

- **Decision**: §1.2's default reference is top-rung, i.e. the highest-bandwidth variant. The mezzanine reference (mode A) is also implemented, as the work order requires, as an optional mode.
- **Alternatives**: default to mezzanine (mode A), which scores every variant against the external source material.
- **Rationale**: the owner gave no reason when choosing; to be added by the owner.
- **Implications** (recorded by the agent for the owner to check)
  - Default scores measure relative degradation within the ladder, not absolute quality. The paper has to make this clear (work order §1.2).
  - Consistent with the current code's behavior (the existing ladder scoring only supports top-rung).
  - Public streams rarely come with a mezzanine. With top-rung as the default, they can be scored directly.
  - The output still has to carry a `reference_mode` field, and scores from the two modes must not be mixed in one report.
  - In the default mode, the other rungs must be scaled encodes of the same source as the top rung, or the scores mean nothing. bipbop 16x9 doesn't satisfy this (see "Baseline" in the gap report), which makes the ladder choice in #14 more important.
- **Who**: owner
- **Date**: 2026-10-22

### D-003 Default scaler deferred until the §5 diagnosis

- **Decision**: §1.3's default scaler is not decided yet. During the §5 diagnosis, bilinear and bicubic are each measured on both the Mirage side and the FFmpeg side, and the owner decides after seeing the measurements. Until then the code keeps its current bilinear.
- **Alternatives**
  - Decide bicubic now (the suggestion in work order §1.3).
  - Decide bilinear now (the current code's behavior).
- **Rationale**: the 5-point discrepancy measured in Phase 0 was obtained with bilinear on both sides, so it doesn't necessarily come from the scaler itself. Choosing a default before seeing the scaler's actual effect on scores would have no data behind it.
- **Resolved by**: D-024 (2026-10-23), bicubic.
- **Who**: owner, adopting the agent's suggestion
- **Date**: 2026-10-23

### D-004 #4–#8 deferred until their sections start

- **Decision**
  - #4 default model, #5 bit-depth handling, #6 pooling definitions, #7 frame-alignment failure threshold: decided when §1 starts.
  - #8 default backpressure policy: decided when Phase 4 (§4) starts.
  - During the §5 comparison the current settings (`vmaf_v0.6.1`, 8-bit YUV420P) stay, and the code isn't changed for the comparison.
- **Alternatives**: decide each one now.
- **Rationale**: all of these change scores. As with D-003, they are decided once there's measured data.
- **Resolved by** (2026-10-23): D-025 (#4), D-026 (#5), D-027 (#6) and D-028 (#7). #8 stays with Phase 4.
- **Who**: owner, adopting the agent's suggestion
- **Date**: 2026-10-23

### D-005 Phase 0 baseline scores are a record of the current state only, not paper data

- **Decision**: the scores in `eval/baseline/` serve only as Phase 0's record of the current state. Every number in the paper comes from runs made after §5 passes.
- **Alternatives**: put the baseline scores in the paper, e.g. as a before-the-fix comparison, with the reason stated.
- **Rationale**: under equivalent conditions Mirage and FFmpeg libvmaf differ by about 5 points, and the cause hasn't been found (see "Baseline" in the gap report).
- **Who**: owner, adopting the agent's suggestion
- **Date**: 2026-10-23

### D-006 libvmaf version: record both the package version and the runtime version

- **Decision**: the JSON output and the §5 delta report record both libvmaf's package version (3.1.0 from Homebrew on this machine) and the value returned by `vmaf_version()` at runtime (3.0.0 on this machine).
- **Alternatives**
  - Record only the runtime version (the literal requirement of §1.1).
  - Record only the package version.
- **Rationale**: the two disagree on this machine. Recording both is the only way to tell which build was used when reproducing.
- **Who**: owner, adopting the agent's suggestion
- **Date**: 2026-10-23

### D-007 Any refactor touching the render or decode path needs a plan first

- **Decision**: for any refactor that changes the render or decode path (e.g. §4's scoring of played frames, or moving the analyzer out of `MediaSession`), the agent first writes a plan for the owner to approve, and changes code only after approval.
- **Alternatives**: do small refactors directly and explain them in the PR; only large ones need a plan first.
- **Rationale**: hard rule 3 of the work order.
- **Who**: owner, adopting the agent's suggestion
- **Date**: 2026-10-23

### D-008 Mirage is licensed GPL-3.0-or-later

- **Decision**: Mirage's license is GPL-3.0-or-later. The LICENSE file is added in the §8 part of Phase 1.
- **Alternatives**
  - GPL-2.0-or-later (the CFP's example is GPLv2; when distributed together with the GPLv3 FFmpeg, GPLv3 applies).
  - BSD / MIT (permissive source, but a binary that includes ffmpeg-full is still GPLv3 as a whole).
  - Wait for legal or the company's open-source process before deciding.
  - GPLv2-only isn't an option: it's incompatible with the linked GPLv3 FFmpeg build.
- **Rationale**: the ffmpeg-full 8.1.1 that Mirage links is GPL-3.0-or-later (`--enable-gpl --enable-version3`, see item 9 of the gap report). Choosing the same license keeps the terms for source and binary distribution simplest.
- **Open**: whether legal or the company's open-source process has to confirm this is for the owner to check.
- **Who**: owner
- **Date**: 2026-10-23

### D-009 FFmpeg is standardized on ffmpeg-full

- **Decision**: the build standardizes on Homebrew's ffmpeg-full. `CMakePresets.json` already points to it. The `brew install ffmpeg` in README / CLAUDE.md is corrected in the §8 part of Phase 1.
- **Alternatives**
  - Standardize on `ffmpeg`: change the presets to match the README. The §5 comparison would then need a separately installed FFmpeg with libvmaf, and the baseline would have to be re-run.
  - Defer the decision to §8.
- **Rationale**
  - ffmpeg-full has the libvmaf filter, which the §5 comparison needs.
  - The Phase 0 baseline was run with ffmpeg-full.
  - It's consistent with D-008's GPL-3.0-or-later.
- **Not decided**: the other two parts of #11 (whether glad's generated output is committed, and the scope of Linux support) are decided when §8 starts.
- **Correction** (2026-10-23, D-032): the first alternative says that standardizing on `ffmpeg` would need a separately installed FFmpeg with libvmaf. On the machine of the measurements that isn't so: Homebrew's plain `ffmpeg` 8.1.1 there is built with `--enable-libvmaf` as well (`eval/baseline/environment.txt`, line 163, in the output of its `-buildconf`). The decision stands on its other reasons.
- **Resolved by**: D-031 (2026-10-23), for the other two parts of #11.
- **Who**: owner
- **Date**: 2026-10-23

### D-010 Merge fix/high-speed-playback into main first; VMAF work goes to main through PRs

- **Decision**
  - Fast-forward `main` to `fix/high-speed-playback` (`a4e0289`).
  - Every VMAF phase branch gets a PR into `main`. `vmaf/phase-0` is already based on `a4e0289` and needs no rebase.
  - The FairPlay changes stay on the local branch `feat/fairplay-drm` and are not pushed (the owner's instruction of 2026-10-22).
- **Alternatives**
  - PR into `fix/high-speed-playback` and leave `main` alone.
  - Open a long-lived vmaf branch and merge it into `main` before submission.
- **Rationale**: `main` was 6 commits behind `a4e0289` and could fast-forward. With `main` as the target, a VMAF PR's diff shows only VMAF changes.
- **Who**: owner
- **Date**: 2026-10-23

### D-011 The evaluation uses self-encoded ladders

- **Decision**: the evaluation encodes its own HLS ladders from public source clips, with the source clip serving as the mezzanine. The encoding scripts and parameters go in `eval/`. The owner picks the specific clips and encoding parameters when encoding starts.
- **Alternatives**
  - Pick existing public streams (DASH-IF, Unified Streaming demos, etc.): no mezzanine is available, and the streams may change or go offline.
  - Use both: self-encoded ladders for absolute quality and the §3 attribution tests, public streams to demonstrate applicability.
- **Rationale**
  - All rungs come from one source clip. That meets the precondition of D-002 (top-rung reference by default) and also allows mezzanine mode.
  - Controllable and reproducible, and test cases such as dropped frames and discontinuities can be built deliberately.
  - The rungs of bipbop 16x9 used in Phase 0 were rendered separately and are unsuitable for measuring quality (see "Baseline" in the gap report).
- **Who**: owner
- **Date**: 2026-10-23

### D-012 Rewrite all history; commit emails become the GitHub noreply address

- **Decision**
  - Change the author / committer email of every commit to `217987193+zzzniloaix@users.noreply.github.com`, and force-push `main` and `fix/high-speed-playback`.
  - Future commits in this repository use the same address (repository-level git config).
- **Alternatives**: change only future commits and leave the pushed history alone.
- **Rationale**: keep personal email addresses out of the public history. The repository was public from 2026-04-03, was made private on 2026-10-23, and will be made public again for the submission.
- **Implications**
  - Every commit SHA changed. Each of the 25 pushed commits was checked by tree hash, and no file tree changed at all.
  - Old → new: the baseline commit `a4e02895d2d9c51c620e6c140f5566944c80ec71` → `1bab7a3104cf9149300eafd3d3deb7ae4a9c6f69`, with tree `61765e415978c5a9735a3a6a3e245c52d0e6be99` unchanged. Every `a4e0289` in the gap report, in this log (P-001, D-010) and in the raw outputs in `eval/` refers to this commit. The raw outputs are kept as they are and are not changed to the new SHA.
  - The 7 commits of `vmaf/phase-0` were also rewritten per D-013 and D-014, so their trees did change.
- **Correction** (2026-10-30, D-065): the repository is public again before the submission; the owner confirmed on 2026-10-30 that making it public was intentional.
- **Who**: owner
- **Date**: 2026-10-23

### D-013 The work order stays out of the repository

- **Decision**: the work order (`mirage-vmaf-spec-agent.md`, "Mirage VMAF Subsystem — Agent Work Order") is kept only locally by the owner and isn't committed. The copy that was under `docs/spec/` has been removed from the entire history of `vmaf/phase-0`. Documents in the repository refer to it by title and file name.
- **Alternatives**
  - Commit it with the passages unsuitable for publication removed, noting that it was edited.
  - Commit it as is.
- **Rationale**: the work order contains the owner's personal information and isn't suitable for a repository that will be public.
- **Who**: owner
- **Date**: 2026-10-23

### D-014 Local machine details redacted in the Phase 0 raw outputs

- **Decision**: local machine details in `eval/baseline/` and in the gap report are replaced with placeholders, and nothing else changes.
  - `<worktree>`: the path of the clean worktree used to build the baseline in Phase 0 (P-001).
  - `<repo>`: the path of this repository on the owner's machine.
  - `<tmp>`: the per-user temporary directory the system generates.
  - `<hostname>`: the machine name (in the output of `uname -a`).
  - The scratch directory hard-coded in `run_baseline.sh` is now read from the environment variable `SCRATCH`.
  - Item 9 of the gap report dropped a hostname that shouldn't be public.
- **Files affected**: `environment.txt`, `code_facts.txt`, `run_baseline.sh`, `diagnostics/ffmpeg_libvmaf_gear1_vs_gear5_first300.cmd.txt`, `diagnostics/ffmpeg_libvmaf_gear2_vs_gear5_first300.cmd.txt`, `docs/VMAF_GAP_REPORT.md`. No score, log or other output changed.
- **Checksums**: in `diagnostics/SHA256SUMS`, only the lines for the two cmd files were updated; every other line is byte-for-byte unchanged. After the rewrite, `shasum -a 256 -c` passes in both directories.
  - `ffmpeg_libvmaf_gear1_vs_gear5_first300.cmd.txt`: `92ae786fad941303c5a0128c7a4cda0d14948e039f628663def57e3adbcae66f` (before redaction) → `555e64e875918da3a237b6f790b579d049acfe05158566c50f7a024bab197b3e`
  - `ffmpeg_libvmaf_gear2_vs_gear5_first300.cmd.txt`: `13001dca0964b86eb7651cfa171649d15b4a27f4d2ec47ca1fc6ff6af14bd318` (before redaction) → `2050a5d83277c54a5bd386326cc272dddc50bf3fe47073d0c5bd144f3b9ce939`
- **Originals**: the unredacted originals are kept in the owner's private local backup and aren't committed.
- **Alternatives**: keep the outputs as they are.
- **Rationale**: the machine name and local paths are irrelevant to reproduction and shouldn't be in a public repository.
- **Who**: owner
- **Date**: 2026-10-23

### D-015 Phase 0 signed off

- **Decision**
  - The owner accepts Phase 0's gap report and baseline, and confirms P-001–P-005.
  - Phase 1 can start. For its scope and order, see D-001.
  - Phase 0 is submitted to `main` as one PR, per hard rule 5 of the work order (D-010).
- **Alternatives**: read the whole gap report before signing off.
- **Who**: owner
- **Date**: 2026-10-23

### D-016 Color matrix and range mismatches: convert like FFmpeg

- **Decision**: when the distorted stream's color matrix or range differs from the reference's, Mirage converts the distorted frames to the reference's color matrix and range before scoring, as FFmpeg's filter graph does. Untagged streams are handled the way FFmpeg handles them. The agent reports what that means in practice for the owner to confirm.
- **Alternatives**
  - Keep scoring the decoded YUV values unchanged (the behavior until now; libvmaf's own `vmaf` tool does the same with raw files). The §5 comparison would then relabel FFmpeg's input with `setparams` so that FFmpeg skips its conversion, and document that step.
  - Make it configurable, with a default chosen after more measurement.
- **Rationale**: Mirage then matches a plain `ffmpeg -lavfi libvmaf` run without workarounds.
- **Background**: on 2026-10-23 a scratch probe located the cause of the Phase 0 discrepancy. bipbop's 640x360 and 416x234 rungs are tagged `smpte170m` (BT.601), while the gear5 reference is tagged `bt709` (`eval/baseline/diagnostics/ffprobe_rungs.txt`). FFmpeg's verbose log shows its `scale` filter converting the distorted frames (`csp:smpte170m` → `csp:bt709`); Mirage didn't convert. The probe's outputs weren't committed, so its numbers aren't recorded here. The §5 work reproduces the effect with committed outputs (MEASUREMENT PENDING).
- **Measured** (note added 2026-10-23, D-032): the committed runs reproduce the effect: before the conversion in `eval/consistency/diag-before-300/`, after it in `eval/consistency/diag-after-300/` and, over every frame, `eval/consistency/acceptance-full/`, with the color tag cases in `eval/consistency/color-cases-before/` and `color-cases-after/`. What D-016 means in practice is D-021 for a yuv420p reference and D-022 for other references.
- **Implication**: Mirage's scores change for every pair whose tags differ, such as bipbop's 640x360 and 416x234 rungs.
- **Who**: owner
- **Date**: 2026-10-23

### D-017 Headless scoring through a separate mirage_vmaf tool

- **Decision**: Mirage's scorer runs without the GUI through a separate small executable, `mirage_vmaf`, built from the same `VMAFAnalyzer.cpp`. The player isn't changed for this.
- **Alternatives**: a `--vmaf-score <ref> <dis>` mode in the main `mirage` binary. It would have to branch before GLFW starts, because `main()` creates the window before it parses most flags.
- **Rationale**: it leaves the player untouched, §6's bench / sweep modes can live there later, and the repository already has a standalone of this kind (`snapshot_diff`).
- **Who**: owner
- **Date**: 2026-10-23

### D-018 Inputs of the committed §5 delta report

- **Decision**: the committed §5 delta report covers the four video rungs of Apple bipbop 16x9 (1280x720, 960x540, 640x360, 416x234), each scored against gear5 (1920x1080), over every frame.
- **Alternatives**
  - The same rungs, first 300 frames only.
  - Both: 300 frames while iterating, full length as the acceptance output.
- **Rationale**: it matches the Phase 0 baseline and gives the most complete evidence.
- **Who**: owner
- **Date**: 2026-10-23

### D-019 §5 pass threshold

- **Decision**: a frame fails the §5 check if |Mirage − FFmpeg| > 0.01. The delta report also gives the maximum and mean per-frame |Δ| and the number of frames over the threshold, as the work order asks.
- **Alternatives**: a stricter threshold, e.g. 0.001. That is measurable, because Mirage will write scores at full precision.
- **Rationale**: it is the work order's §5 target.
- **Who**: owner
- **Date**: 2026-10-23

### D-020 Phase 1's open packages: the agent's recommendations adopted

- **Decision**: the owner adopts every recommendation labeled as the agent's in `docs/PHASE1_DECISIONS_PENDING.md` as of `63b40e2`, and those of `docs/plans/frame-alignment.md`. The choices those recommendations left to the owner, #7's failure-rate definition, threshold and action, the owner made from the options the agent gave. D-021 to D-033 record each decision.
- **Owner's words**: "Yea I see you have recommendations, then we can run with your recommendations"; for #7, "All failures", "1%" and "Warn".
- **Not covered, still open**: the source clips and encoding parameters of D-011; D-008's question whether legal or the company's open-source process has to confirm the license; the player's own JSON export (difference 9 of the pending document, which had no firm recommendation).
- **Alternatives**: deciding each package separately.
- **Who**: owner
- **Date**: 2026-10-23

### D-021 D-016 in practice for a yuv420p reference: FFmpeg 8.1.1's rules, and a refusal for matrices libswscale can't convert

- **Decision**
  - For a yuv420p reference, D-016 means what the code does since `0444859` (option 1 of the package "D-016: untagged streams, and matrices libswscale can't convert"): the distorted frames get the reference's matrix and range tags, a missing tag included; when the reference has no range tag, they keep a limited or missing range and a full range becomes unspecified; in the pixels a missing matrix is taken as BT.601's and a missing range as limited; the primaries and the transfer are never converted, the chroma siting is dropped and interlaced frames are scaled as progressive.
  - A pair in which either input has a matrix libswscale has no coefficients for, such as YCgCo, is refused, in `mirage_vmaf` and in the player, as FFmpeg refuses it (option (a)).
  - `mirage_vmaf`'s report records the run-time versions of the FFmpeg libraries, libswscale and libavfilter among them, next to libvmaf's (D-006).
  - After any FFmpeg upgrade, the color tag cases are run through the delta tool again before new scores are used.
  - The paper states that an untagged input is taken as BT.601 with limited range.
- **Alternatives**: converting nothing when either input lacks a tag, or making the handling of untagged inputs configurable; for a matrix libswscale lacks, scoring without converting and warning, as before D-016.
- **Rationale**: D-016's rationale is matching a plain `ffmpeg -lavfi libvmaf` run. For yuv420p references the committed runs show Mirage doing so on every frame (`eval/consistency/color-cases-after/`, `diag-after-300/`, `acceptance-full/`), and FFmpeg gives no score to match for a pair it refuses (`eval/consistency/color-cases-before/refused/`, `format-cases-before/refused/`).
- **Who**: owner, adopting the agent's recommendation (D-020)
- **Date**: 2026-10-23

### D-022 References that aren't yuv420p: convert the reference, as FFmpeg's graph does

- **Decision**: when the reference's frames aren't yuv420p (10-bit, 4:2:2, 4:4:4, yuvj420p and the other formats FFmpeg's §5 graph has to convert), Mirage converts the reference to the distorted frames' color matrix and range, with `sws_scale_frame()` and the flags of the scale filter FFmpeg inserts for it (bicubic), and leaves the distorted frames' color as it is; the distorted frames are still scaled with the chosen scaler (D-024). With D-026, this conversion is also what brings a 10-bit reference to 8 bits. The acceptance test is the reference format cases (`eval/consistency/format-cases-before/`, `format-cases-after/`): after the change every case is expected to pass, `j01` with its scores from before D-016. Until it is implemented, P-030's warning stays.
- **Alternatives**: following D-016's wording, converting the distorted frames and only keeping a yuvj420p reference's range; refusing such references; today's behavior with the warning.
- **Rationale**: D-016's rationale is parity with plain FFmpeg, and for these references FFmpeg's graph converts the reference (`eval/consistency/format-cases-before/checks.txt`, check 2). Since D-016, Mirage's scores differ from FFmpeg's for every such reference whose tags differ from the distorted input's, and for a full range reference with the same tags (`eval/consistency/format-cases-after/main/delta.md`).
- **Who**: owner, adopting the agent's recommendation (D-020)
- **Date**: 2026-10-23

### D-023 A frame exactly at the §5 threshold passes

- **Decision**: D-019 stands: a frame fails if |Mirage − FFmpeg| > 0.01, so a frame at exactly 0.01 passes. The paper's method text states this boundary, which differs from the work order's "< 0.01".
- **Alternatives**: failing a frame when |Mirage − FFmpeg| ≥ 0.01, as the work order words it.
- **Rationale**: the two differ only for a frame at exactly 0.01.
- **Who**: owner, adopting the agent's recommendation (D-020)
- **Date**: 2026-10-23

### D-024 The default scaler is bicubic (#3)

- **Decision**: bicubic scales the distorted frames to the reference's size by default, in the player and in `mirage_vmaf`, where `--scaler` keeps bilinear and lanczos as options. The §5 delta tool's default becomes bicubic as well, for both sides. This resolves D-003. The full-length §5 report of D-018 is made again with it; the bilinear report stays committed as the record it is. The paper states the scaler.
- **Alternatives**: bilinear, the default until now and the setting of the committed §5 runs other than the scaler runs; lanczos.
- **Rationale**: it is the work order's suggestion (§1.3) and what FFmpeg's scale filter uses when no scaler is named (`eval/consistency/ffmpeg-scale-default/checks.txt`), so the scores are what a reader gets from a plain `ffmpeg` command with a plain `scale` filter. Each of the three scalers passes §5 when both sides use it (`eval/consistency/scalers-300/checks.txt`, check 3), and no score so far is paper data (D-005). Against bilinear, bicubic raises the scores by 6.775801 to 11.113910 on average per pair over the first 300 frames (`eval/consistency/scalers-300/scaler_effect.md`).
- **Who**: owner, adopting the agent's recommendation (D-020)
- **Date**: 2026-10-23

### D-025 The default model stays vmaf_v0.6.1 (#4)

- **Decision**: libvmaf's built-in vmaf_v0.6.1 stays the default model. The other built-in models and model files stay options, recorded in each report (`--model`, `--model-file`). A model chosen from the reference's resolution may come later as an option, once the owner sets its resolution limit.
- **Alternatives**: vmaf_v0.6.1neg; vmaf_4k_v0.6.1; a rule by resolution now.
- **Rationale**: FFmpeg's libvmaf filter uses it unless told otherwise (`eval/consistency/ffmpeg-libvmaf-filter/checks.txt`), and every committed §5 run used it apart from the other models' runs in `eval/consistency/models-300/`.
- **Who**: owner, adopting the agent's recommendation (D-020)
- **Date**: 2026-10-23

### D-026 Frames are scored at 8 bits for now (#5)

- **Decision**: every input stays converted to 8-bit yuv420p before scoring. Once D-011's ladders exist, a 10-bit SDR ladder is scored at 8 bits and at its own bit depth, on both sides, and the owner decides again with that measurement.
- **Alternatives**: the inputs' own bit depth when both have more than 8 bits; configurable.
- **Rationale**: FFmpeg's §5 graph scores at 8 bits as well (`format=yuv420p` on both inputs), and no ladder of 10-bit SDR rungs encoded from one source is at hand to measure the difference (MEASUREMENT PENDING). How a 10-bit reference reaches 8 bits is D-022's conversion.
- **Who**: owner, adopting the agent's recommendation (D-020)
- **Date**: 2026-10-23

### D-027 Pooling definitions (#6)

- **Decision**
  - Mean: libvmaf's pooled mean.
  - Harmonic mean: libvmaf's (`VMAF_POOL_METHOD_HARMONIC_MEAN`), the shifted form `n / sum(1 / (x + 1)) - 1` that FFmpeg's log reports too.
  - Minimum: libvmaf's, over every frame; the paper states that it is the first frame's score, whose motion features are 0. Also reported, under its own name: the minimum without the first frame.
  - Percentiles p1, p5, p10, p25 and p50: computed by Mirage with linear interpolation (Hyndman and Fan's definition 7), in the analyzer that the player and `mirage_vmaf` share, so the player's p5 changes from `sorted[n * 5 / 100]` to this definition too.
- **Alternatives**: for the percentiles, today's `sorted[floor(n * p / 100)]` or nearest rank; the plain harmonic mean, with a rule for frames at 0; the minimum over every frame only.
- **Rationale**: the three percentile definitions differ by at most 0.000276 over every frame of the four pairs, and by up to 0.093440 over 300 frames (`eval/pooling/acceptance-full/pooling.md`, `eval/pooling/bipbop16x9/pooling.md`); with linear interpolation, the default of common analysis tools, readers recomputing the percentiles from the per-frame scores get the same values. libvmaf's harmonic mean is defined when frames score 0 and is what FFmpeg reports. libvmaf's minimum keeps parity with FFmpeg, and the minimum without the first frame is the one that says something about the encode.
- **Who**: owner, adopting the agent's recommendation (D-020)
- **Date**: 2026-10-23

### D-028 Frames are paired by timestamp (§1.4, #7)

- **Decision**
  - `docs/plans/frame-alignment.md` is approved (D-007), with its recommended choices:
    - matching rule A, the reference's timeline, with the plan's tolerance of half the reference's frame duration;
    - timestamps measured from each input's start, as `ffmpeg` does without `-copyts`;
    - for a frame-rate mismatch, scoring on the coarser of the two grids (option (b));
    - at a discontinuity, pairing stops and the rest of the input counts as failed (option (a)), until D-011's ladders show what real discontinuities look like;
    - a new libvmaf context after each gap, so that no motion feature spans one;
    - the report's `alignment` fields and the list of failures as the plan proposes, ahead of §7's schema;
    - the §5 delta tool compares the two sides by timestamp.
  - #7, chosen by the owner from the options given:
    - the failure rate is failed / (paired + failed), counting unmatched reference frames, extra and duplicate distorted frames and frames without a timestamp;
    - the threshold is 1%, the work order's suggestion;
    - above it the pair is still scored, with a warning in the report, on stderr and in the player's VMAF panel, and `mirage_vmaf` exits with status 0.
  - Failures are always counted and listed.
- **Alternatives**: rule B (FFmpeg's framesync rule), or A with B's pairing reported next to it; absolute timestamps; options (a) or (c) for frame-rate mismatches; (b), (c) or (d) for discontinuities; motion across gaps, or stand-in frames; for #7, unmatched reference frames over all reference frames, a threshold of 0.1% or any failure, and refusing or flagging the report above the threshold.
- **Rationale**: rule A follows the reference variant's timeline, which §3.1 uses for attribution, and never scores a pair whose frames don't match; where it differs from FFmpeg's rule B, the delta tool reports the difference instead of hiding it. The work order rules out silent scores; with a warning every score stays available and the failures are visible.
- **Who**: owner: the plan's choices adopting the agent's recommendation (D-020); #7's definition, threshold and action chosen by the owner
- **Date**: 2026-10-23

### D-029 Reference modes in mirage_vmaf (§1.2)

- **Decision**
  - `explicit-pair` stays the `reference_mode` of a pair given on the command line; §7's enumeration gains it when the schema is written.
  - `mirage_vmaf` gets ladder scoring as the §1.2 package designs it: top-rung by default (D-002), a mezzanine optionally; each video playlist scored once; entries without video skipped and listed as skipped; one failed rung fails the run, as P-006 does for a pair; one report per reference mode, with a `pairs` list, so that the two modes never share a report.
  - §1.2's acceptance, both modes on one ladder with the difference documented, waits for D-011's clips.
- **Alternatives**: another name, or letting the user declare `top-rung` or `mezzanine` for a pair; ladder scoring that mirrors the player's `start_manifest`, every entry with its errors recorded; ladder scoring deferred to Phase 2.
- **Rationale**: a pair given on the command line is neither of §7's two modes; the design keeps the two modes' results apart and gives a failed rung the exit status a failed pair has.
- **Who**: owner, adopting the agent's recommendation (D-020)
- **Date**: 2026-10-23

### D-030 A config file for mirage_vmaf

- **Decision**: `mirage_vmaf --config FILE` reads settings as `name = value` lines with the long options' names, through the same option table as the command line, which overrides the file; the report records the file's path and SHA-256 next to the effective settings. The eval tooling is exempt from the work order's config-file constraint: each run's `run.cmd.txt` records every option.
- **Alternatives**: JSON; TOML, which needs a parser the repository doesn't have; a config file for the eval tooling as well.
- **Rationale**: no new dependency, and nothing can be set in one place but not the other.
- **Who**: owner, adopting the agent's recommendation (D-020)
- **Date**: 2026-10-23

### D-031 The rest of the build strategy (§8, #11), the README and vcpkg.json

- **Decision**
  - #11a: glad's generated OpenGL loader, three files, is committed, for example under `third_party/glad/`, and built as a plain static library, with a script that regenerates it with glad 2.0.8 in the pinned venv and compares the bytes, and with its license terms (WTFPL or CC0-1.0, and Apache-2.0) stated next to it. The player's build then runs no Python.
  - #11b: headless Linux. `mirage_vmaf`, `mirage_tests` and the eval tooling build and run on Linux; the player stays macOS-only. A CMake option configures without the player's dependencies, with a Linux preset, Linux instructions in `docs/BUILD.md` and a §5 run on Linux.
  - #11c: a Docker image for Linux: a base image pinned by digest; FFmpeg 8.1.1 and libvmaf built from release sources checked by SHA-256, at the versions of the committed measurements; `mirage_vmaf` built from the repository; `eval/run_all.sh` as its command. Whether its scores equal those measured on Apple Silicon is its first measurement.
  - `README.md`: its build part becomes a short pointer to `docs/BUILD.md`, and its other stale facts are corrected from the repository's files and committed records.
  - The root `vcpkg.json`, which the build doesn't use, is removed.
- **Alternatives**: generating glad at build time as now, or pinning its environment; macOS only, or full Linux support with the player; a Nix flake, both, or neither; correcting the README in place, or leaving it; keeping `vcpkg.json`, or making it a pinned second route.
- **Rationale**: the glad step is the only build step that failed in either build check, and its output is the same in every build so far (`eval/build_check/macos-2026-10-23-6a6661f.txt`); every committed score comes from `mirage_vmaf` and the eval tooling, which need only FFmpeg and libvmaf; Homebrew can't install the measured versions, and a container can; the build steps belong in one place that the build checks verify.
- **Known limit**: the machine of the measurements has no container runtime, so the image and the Linux build can be written there but not run; their runs are MEASUREMENT PENDING until one is available.
- **Who**: owner, adopting the agent's recommendation (D-020)
- **Date**: 2026-10-23

### D-032 Smaller Phase 1 items

- **Decision**
  - The subtitle test writes its SRT fixture to a temporary file at run time, as the other media tests generate their inputs; a change to the test only.
  - For the intermittent `Demuxer: seamless video and audio switches on a local file`, the agent writes a plan to find out whether the test's timing or the track switch is at fault (D-007); nothing on the decode path changes before the owner approves it.
  - Two findings of the review are fixed before merge: the analyzer's leak when an input opens but has no video stream or its decoder fails to open, and the tests' fixed file names in the shared temporary directory. The other low findings are left for later.
  - The committed delta runs keep FFmpeg's verbose logs raw, the CDN servers' public addresses included.
  - The paper's method text states that the §5 tool adds `scale=W:H:flags=<scaler>` to FFmpeg's distorted input, since FFmpeg's libvmaf filter refuses inputs of different sizes (difference 3 of the pending document).
  - D-009 gets a correction note and D-016 a note citing the committed runs, as D-001 has its correction.
- **Alternatives**: as the packages list them.
- **Who**: owner, adopting the agent's recommendation (D-020)
- **Date**: 2026-10-23

### D-033 The process choices P-006 to P-032 are confirmed

- **Decision**: the agent's measurement and process choices P-006 to P-032 are confirmed as their entries state them.
- **Who**: owner, adopting the agent's recommendation (D-020)
- **Date**: 2026-10-23

### D-034 What implementing D-020 to D-033 left open: the agent's recommendations adopted

- **Decision**: the owner adopts every recommendation labeled as the agent's in `docs/PHASE1_DECISIONS_PENDING.md` as of `b2d2824`, as D-020 adopted those of `63b40e2`. D-035 to D-041 record each decision.
- **Owner's words**: "yea just go with the recommendations", in answer to the agent's summary of the open items and its recommendations.
- **Not covered, still open**: D-011's source clips and encoding parameters, for which the agent's recommendation is that the owner choose them; D-008's question whether legal or the company's open-source process has to confirm the license, which has no recommendation, and with it the license texts next to glad's loader (P-053).
- **Alternatives**: deciding each item separately.
- **Who**: owner
- **Date**: 2026-10-26

### D-035 D-022 where FFmpeg changes the distorted frames' color: FFmpeg's negotiation

- **Decision**: where D-022's wording and FFmpeg 8.1.1's negotiation differ, for a distorted input without a range tag, or not in plain YUV, against a reference that isn't yuv420p, Mirage follows FFmpeg's negotiation, as the code does since `22e2874` (option 1 of "D-022's wording and FFmpeg's negotiation"). A committed delta run of both kinds of input shows what the two tools do with them.
- **Alternatives**: D-022's wording, with a rule for distorted frames that aren't YCbCr; refusing such pairs.
- **Rationale**: D-022's rationale is parity with a plain `ffmpeg -lavfi libvmaf` run, and its wording describes the committed cases, in which the two agree.
- **Who**: owner, adopting the agent's recommendation (D-034)
- **Date**: 2026-10-26

### D-036 Network reads with a time limit in the analyzer

- **Decision**: the analyzer that `mirage_vmaf` and the player share sets FFmpeg's `timeout` and `rw_timeout` to 5 s on network inputs, the values of `src/FfOpen.cpp`, and gives each input an interrupt callback on its stop token, so that a read that waits longer fails and a cancel interrupts a read; `src/VMAFLadder.cpp` reads a master playlist with the same limits (option 2 of "A network read without a time limit").
- **Alternatives**: no limit, as before; the player's reconnect and segment retry options as well; the limit as an option of `mirage_vmaf` and its config file.
- **Rationale**: a read that waits longer becomes a failure that the report and the §5 check show, instead of a process that waits until the §5 tool's 6 h limit (P-062, P-065), and the player's cancel interrupts a read. A limit changes no score of a run whose reads succeed.
- **Who**: owner, adopting the agent's recommendation (D-034)
- **Date**: 2026-10-26

### D-037 The minimum without the first frame, and a second minimum without the first pair of every libvmaf context

- **Decision**: the report keeps D-027's minimum without the first frame, and adds, under a name of its own, the minimum without the first pair of every libvmaf context; for a pair scored in one context the two are the same (option 4 of "D-027: the minimum without the first frame").
- **Alternatives**: D-027's value only; another name for it; the first pair of every context left out instead.
- **Rationale**: in `eval/consistency/align-cases-d028/main/a01_dropped_distorted/` D-027's value is the score of the first pair of the second context, which has no motion to a frame before it; the second value carries D-027's reason, a minimum that says something about the encode, to every such pair.
- **Who**: owner, adopting the agent's recommendation (D-034)
- **Date**: 2026-10-26

### D-038 D-006 outside Homebrew: the libvmaf package version from the build

- **Decision**: where the library's path names no version, a build gives the libvmaf package version as a CMake cache variable, which the Dockerfile sets to the release it builds, and `run_delta.py` takes the same as an option for FFmpeg's side (option 2 of "D-006 outside Homebrew").
- **Alternatives**: `unknown`, with the run-time version, as before; pkg-config's version, which is the run-time version.
- **Rationale**: whoever builds libvmaf knows the release, and D-006 asks for both versions.
- **Who**: owner, adopting the agent's recommendation (D-034)
- **Date**: 2026-10-26

### D-039 The plan for the intermittent Demuxer test is approved

- **Decision**: experiments 1 to 3 of `docs/plans/demuxer-switch-test.md` run on the machine of the measurements, as the plan describes them; experiment 4, scripted runs of the player, only if experiments 1 or 2 point at the switch.
- **Rationale**: the experiments change no code under `src/`; what they show decides whether the test or `Demuxer` would change, each by a later decision.
- **Who**: owner, adopting the agent's recommendation (D-034)
- **Date**: 2026-10-26

### D-040 Items kept as they are

- **Decision**: these stay as the code and the documents have them, each the agent's recommendation in `docs/PHASE1_DECISIONS_PENDING.md`:
  - the warning for frames in a pixel format outside `vmafcolor::verified_formats()` (option 1 of "The warning that remains of P-030");
  - a reference whose frames change size ends the analysis with an error (option 1 of "A reference whose frames change size", P-063);
  - what a config file accepts (D-030; P-040);
  - the values D-028's pairing leaves open (P-043, P-044) and the delta tool's comparison by timestamp (P-047);
  - §5 as FFmpeg's plain graph where the inputs' frames don't line up (option 1 of "What the alignment cases show where the two rules differ"), with the timestamp jumps of case (4) decided again with D-011's ladders;
  - the values D-029's ladder scoring leaves open (P-050);
  - the headless configuration and the Docker image as they are (P-054, P-055), Debian's packages to be pinned from `snapshot.debian.org` once a container runtime shows that the image builds;
  - the player's own JSON export until §7's schema (difference 9);
  - the commit messages that state a wrong count or rest on no record, left as they are and disclosed in `docs/AI_CONTRIBUTIONS.md`.
- **Who**: owner, adopting the agent's recommendation (D-034)
- **Date**: 2026-10-26

### D-041 The process choices P-033 to P-065 are confirmed

- **Decision**: the agent's measurement and process choices P-033 to P-065 are confirmed as their entries state them.
- **Who**: owner, adopting the agent's recommendation (D-034)
- **Date**: 2026-10-26

### D-042 Phase 2's survey: the agent's recommendations adopted

- **Decision**: the owner starts Phase 2 (§2, ladder orchestration) on the branch `vmaf/phase-2`, made from `vmaf/phase-1` before Phase 1 is merged, and adopts every recommendation of `docs/PHASE2_SURVEY.md` (P2-1 to P2-11). D-043 to D-049 record each decision.
- **Owner's words**: "yep go on", to starting the Phase 2 survey on a separate branch; "yep go with recommendations", to the survey's recommendations.
- **Who**: owner
- **Date**: 2026-10-26

### D-043 The pool scores whole pairs, in mirage_vmaf's ladder mode only

- **Decision**: the pool of §2 runs in `mirage_vmaf --ladder` only; the player's VMAF panel keeps scoring a manifest's pairs one after another, until §4 decides scoring next to playback (P2-1). Each worker scores one pair, as a pair is scored today, so nothing within a pair changes (P2-2).
- **Alternatives**: the pool in the player as well; frames of one pair spread across workers.
- **Who**: owner, adopting the agent's recommendation (D-042)
- **Date**: 2026-10-26

### D-044 The pool's default size, and libvmaf's threads

- **Decision**: by default the pool scores the machine's physical cores minus one pairs at a time, at least one, the work order's default; each pair's libvmaf keeps its 4 threads, so that Phase 1's §5 parity holds as measured (P2-3). How the wall time changes with the pool's size is a measurement of Phase 5's benchmarks.
- **Alternatives**: libvmaf on 1 thread per pair; a default that counts libvmaf's threads.
- **Who**: owner, adopting the agent's recommendation (D-042)
- **Date**: 2026-10-26

### D-045 The memory limit: the process's resident memory, no default limit yet

- **Decision**: with a memory limit, a pair starts only while the process's resident memory, read from the system during the run, plus what a running pair uses stays under the limit; running pairs aren't stopped, and a pair that needs more than the limit on its own runs alone, with a warning. There is no default limit until the measurements of one pair's memory and of the ladder before the pool (the survey's M2 and M3) show what a pair uses (P2-4).
- **Alternatives**: an estimate per pair from its frame sizes and queue depths; a default limit as a share of the machine's memory.
- **Who**: owner, adopting the agent's recommendation (D-042)
- **Date**: 2026-10-26

### D-046 Discontinuities: each discontinuity sequence paired on its own

- **Decision**: after the survey's M5 shows what the analyzer gets at an `EXT-X-DISCONTINUITY`, the pairing pairs the k-th discontinuity sequence of the reference with the k-th of the distorted input, each measured from its own start, with a new libvmaf context for each, the sequences taken from the playlists' `EXT-X-DISCONTINUITY` tags where there are any, else from the timestamp jumps (P2-5). This changes D-028's option (a), which D-040 kept until discontinuities were measured. Rungs whose segments differ in duration need nothing of their own unless M5 shows timestamps that don't line up (P2-6).
- **Alternatives**: D-028's rule as it is; `ffmpeg`'s correction of timestamp jumps.
- **Who**: owner, adopting the agent's recommendation (D-042)
- **Date**: 2026-10-26

### D-047 A cancel or a failed pair leaves a report of the complete pairs

- **Decision**: `mirage_vmaf --ladder` stops on SIGINT or SIGTERM, or at a pair that fails; the pairs still running are stopped; it writes a report of the pairs that were complete, marked as cancelled or failed, with the pairs not scored listed, and exits with status 1 (P2-7). The report lists the pairs in the plan's order, whatever order they finish in, and records the pool's size, the memory limit and each pair's start and end times, so that it is the same report at every pool size apart from the times (P2-8).
- **Alternatives**: no report unless every pair is complete, as P-006 and D-029 have it until now.
- **Who**: owner, adopting the agent's recommendation (D-042)
- **Date**: 2026-10-26

### D-048 The pool's options

- **Decision**: `--jobs N` and `--memory-limit SIZE`, on the command line and in a config file (D-030) (P2-9).
- **Who**: owner, adopting the agent's recommendation (D-042)
- **Date**: 2026-10-26

### D-049 Phase 2's acceptance on Apple's advanced HLS sample, from a local copy

- **Decision**: §2's acceptance runs on Apple's advanced HLS sample: the ladder at the pool sizes 1, 2, 4 and the default, the first 300 frames of each pair, every per-frame score compared across them at full precision, and one run over every frame at the default size for the peak memory against the limit; D-011's ladders, once chosen, as a second acceptance (P2-10). The runs across pool sizes read a local copy of the sample's playlists and segments, kept outside the repository with their SHA-256s committed, and one run reads Apple's CDN as a check (P2-11).
- **Alternatives**: waiting for D-011's ladders; every run from the CDN.
- **Who**: owner, adopting the agent's recommendation (D-042)
- **Date**: 2026-10-26

### D-050 Discontinuity sequences pair only where their jumps are at the same place

- **Decision**: the k-th discontinuity sequences of the two inputs pair only where the jump that starts them is at the same place in both: where both inputs' (k − 1)-th sequences end within a frame of the coarser input of each other, in their own times. Where they don't, pairing stops at that sequence and every frame after it counts as failed, as D-028's rule counts the frames after a discontinuity (option 2 of "Discontinuity sequences that don't line up" in `docs/PHASE2_DECISIONS_PENDING.md`). Jumps at the same place pair as D-046 has them, and the sequences stay those of P-068, found where the timestamps jump; the playlists' tags (option 5) aren't read.
- **Owner's words**: "Pair only aligned jumps (Recommended)", the owner's answer to the agent's question of 2026-10-27.
- **Alternatives**: D-046 as P-068 implements it; a jump forward taken as a gap, not a sequence (options 3 and 4); the sequences from the playlists' tags.
- **Rationale**: RFC 8216 (§6.2.4) has matching content in variant streams carry matching timestamps and discontinuity sequence numbers, so a tag's jump is at the same place in every rung of a ladder that follows it. Jumps at different places come from frames missing in one input, as when segments are skipped, and D-046's pairing paired those inputs' later sequences 12.012 s apart in M5's gaps (P-070).
- **Who**: owner, adopting the agent's recommendation
- **Date**: 2026-10-27

### D-051 The memory limit counts each pair at what a pair uses plus 10%

- **Decision**: with a memory limit, a pair starts only while the memory before the run, plus what a pair uses and 10% more for each running pair and the new one, stays within the limit; the rest of D-045's rule and P-072's warm-up stay as they are (option 2 of "The memory limit's peak"). The acceptance's runs check that the peak then stays under the limit.
- **Owner's words**: "10% margin (Recommended)".
- **Alternatives**: D-045's rule with P-072's warm-up as it is; a pair counted at the most one pair has used in the run; an estimate from the inputs' frame sizes and the queues' depths (D-045's alternative).
- **Rationale**: one pair gains about 3% after its first 30 frame pairs (P-071, `warm_up.txt`), and with the rule as it was the peak at 1 GiB was 5.4% over the limit (P-072).
- **Who**: owner, adopting the agent's recommendation
- **Date**: 2026-10-27

### D-052 No default memory limit

- **Decision**: `mirage_vmaf --ladder` has a memory limit only when `--memory-limit` gives one; there is no default. This settles what D-045 left until M2 and M3 were measured.
- **Owner's words**: "No default (Recommended)".
- **Alternatives**: a default limit as a share of the machine's memory.
- **Rationale**: by M2 one pair of the advanced sample with two 1080p60 inputs peaked at 292995072 bytes over 300 frame pairs, and at the default size 7 pairs at once peaked at 2009759744 bytes, on a machine with 38654705664 bytes (P-071).
- **Who**: owner, adopting the agent's recommendation
- **Date**: 2026-10-27

### D-053 The memory limit's margin is 25%, and the report gives what a pair was measured to use

- **Decision**: D-051's margin becomes 25%: each pair, running or new, is counted at what a pair uses plus 25%. The report gives what the rule measured a pair to use, so that a run shows how far its pairs went beyond it, and D-049's run over every frame is repeated to check the peak (option 2 of "The memory limit over every frame" in `docs/PHASE2_DECISIONS_PENDING.md`).
- **Owner's words**: "25% margin (Recommended)", the owner's answer to the agent's question of 2026-10-27.
- **Alternatives**: D-051's 10%; a count that grows with a pair's length; an estimate from the inputs' frame sizes, the queues' depths and their length.
- **Rationale**: with 10%, D-049's run over every frame from Apple's CDN peaked 2.1% over 1 GiB; one pair over every frame peaked at 345407488 bytes, 21% above one pair's peak after 30 frame pairs of the local copy (P-073).
- **Who**: owner, adopting the agent's recommendation
- **Date**: 2026-10-27

### D-054 The audit's questions: the agent's recommendations adopted

- **Decision**: the owner adopts every recommendation labeled as the agent's in `docs/PHASE2_DECISIONS_PENDING.md` as of `d9c690a`: those on the questions the audit of 2026-10-28 raised, and the confirmation of P-067 to P-077. D-055 to D-061 record each decision.
- **Owner's words**, translated by the agent: "yea, I think they can all go by your recommendations", in answer to the agent's summary of the questions, each with its recommendation.
- **Not covered, still open**: the reviews' asks that touch decided items, which the pending document lists for information without a recommendation; options are written for them only if the owner asks.
- **Alternatives**: deciding each question separately.
- **Who**: owner
- **Date**: 2026-10-29

### D-055 A segment the hls demuxer can't read is tried again, and one it still goes on without fails the pair

- **Decision**: the analyzer gives FFmpeg's hls demuxer `seg_max_retry` 10, the player's value (`src/Demuxer.cpp`), so that a segment that can't be opened is tried again before the demuxer goes on to the next one; a segment it still goes on without fails the pair, as a read error does, so that no report is complete without it, and with it a ladder run fails (D-047) (options 2 and 3 of "A segment the hls demuxer skips" in `docs/PHASE2_DECISIONS_PENDING.md`). This changes D-036, which left the player's segment retries out. A gap at the same place in both inputs' timestamps, reported and scored in a new libvmaf context (option 4), is for later, for gaps that are in the source itself.
- **Alternatives**: the segment skipped, as D-036 has it, so that only the pairing's counts can show it; the retries alone; the skip taken as a failure alone; the gap reported.
- **Rationale**: with D-036's 5 s limit a segment whose request waits longer is skipped, and the read returns no error, so the pair ended complete, with exit 0. A segment lost in one input shows only as frames that don't pair, which warn above 1% (D-028), and since each input's times are measured from its own start (D-028), a first segment lost in one input offsets every pair; one lost in both at the same place leaves no failure. FFmpeg's side of the §5 check still skips such a segment.
- **Who**: owner, adopting the agent's recommendation (D-054)
- **Date**: 2026-10-29

### D-056 An rtmp input gets FFmpeg's rw_timeout alone

- **Decision**: an rtmp URL is opened with FFmpeg's `rw_timeout` alone, without `timeout`, which FFmpeg's own rtmp protocol takes as the time to wait for an incoming connection, and which makes it listen on the URL's host and port instead of connecting to them (`ffmpeg -h protocol=rtmp`): in `src/VMAFNet.h`, `src/FfOpen.cpp` and `src/Demuxer.cpp` alike, the player keeping the analyzer's rule. `--help`, P-066's statement of the limits and the tests follow, and a test on a local rtmp server checks it end to end (option 2 of "The options of an rtmp input"). This changes D-036's `timeout` for rtmp inputs.
- **Alternatives**: `timeout` and `rw_timeout` for every network input, as D-036 words it; rtmp refused by `mirage_vmaf`, as a protocol it doesn't support.
- **Rationale**: D-036's intent, that a read that waits longer fails, then holds for rtmp: with `timeout` an rtmp input listened instead of connecting, and its 5 s weren't a limit on its reads.
- **Who**: owner, adopting the agent's recommendation (D-054)
- **Date**: 2026-10-29

### D-057 The report gives each input's discontinuity sequences, and the frames D-050 counts keep D-046's reasons

- **Decision**
  - The report gives each input's discontinuity sequences, where each starts and how many frames it has, so that frames missing at the start of a sequence show as an offset between the two inputs' sequences of the same rank; no pair changes (option 2 of (a) of "Frames missing at a sequence's start, and the reasons of the frames D-050 counts"). A check in the pairing of the sequences' first timestamps, which would fail the frames an input lacks (option 3), waits for a committed case that shows such an offset.
  - The frames D-050 counts keep D-046's reasons, as P-073 implements them: the other input's frame within a frame of the coarser input of the first input's jump is an unmatched reference or extra distorted frame, and where one input ends instead of jumping pairing doesn't stop, and the other input's frames are unmatched or extra; a test covers an input that ends (option 1 of (b)).
- **Alternatives**: (a) the limitation stated in `--help` and the method notes only; the pairing checking the sequences' first timestamps now. (b) those frames counted as after a discontinuity, as D-028's rule counts them.
- **Rationale**: each sequence after the first is measured from its own first frame (D-046), so an input that lacks the first frames after a jump that is at the same place in both inputs pairs offset by the frames it lacks, and the frames that don't pair warn only above 1% (D-028); the report shows the offset without changing a score.
- **Who**: owner, adopting the agent's recommendation (D-054)
- **Date**: 2026-10-29

### D-058 The report gives the memory limit's measure at each pair it let start, and the limit stays a rule for starting pairs

- **Decision**
  - The report's `pool.pair_memory` gives each admission of the memory limit's rule, the pair it let start with what the rule counted a pair at then, instead of the largest measure alone (option 3 of (a) of "What `pool.pair_memory` gives, and what `--memory-limit` is").
  - `--memory-limit` stays a rule for starting pairs, as D-045 to D-053 have it: running pairs aren't stopped, and the peak can pass the limit (option 1 of (b)).
- **Alternatives**: (a) the largest measure, as P-074 has it; the measure of the first pairs once they had warmed up. (b) a cap, a running pair that would take the process over it paused, or stopped and started again later; each pair in a process of its own, measured and limited on its own.
- **Rationale**: D-053 has the report give what the rule measured a pair to use "so that a run shows how far its pairs went beyond it", which a measure kept at its largest can't show, and the largest can be read from each admission's; with D-053's margin the run over every frame stayed under the limit (P-075), and a cap would stop pairs that have done much of their work.
- **Who**: owner, adopting the agent's recommendation (D-054)
- **Date**: 2026-10-29

### D-059 A run with a memory limit whose memory can't be read is refused

- **Decision**: with a memory limit, a ladder run whose resident memory can't be read before its first pair fails then, and a reading that fails later holds the next pair back until one succeeds (option 3 of "A memory limit when the memory can't be read").
- **Alternatives**: pairs started as the warm-up allows, and nothing said, as P-067 implements it; the same, with a warning on stderr and in the report.
- **Rationale**: a run that was given a limit doesn't run without one.
- **Who**: owner, adopting the agent's recommendation (D-054)
- **Date**: 2026-10-29

### D-060 The decision log, the records and the documents after the audit

- **Decision**
  - A pending P-entry is append-only: what is found after it goes in dated lines of its own before its **Who**, and the text above them stays as written (option 1 of "Whether a pending P-entry may grow").
  - `eval/streams/local-advanced-2026-10-26/` stays as committed, and `eval/streams.md` says what its SHA256SUMS checks, and how (option 1 of "The streams record's checksums").
  - `docs/PHASE2_SURVEY.md` is a snapshot as of its last commit, its header pointing to `docs/PHASE2_STATUS.md` for the measurements since (option 1 of "`docs/PHASE2_SURVEY.md`, a snapshot or updated").
  - The line of the agent's recommendation that `34e6faa` left out of the package of P-033 to P-065 is restored in `docs/PHASE1_DECISIONS_PENDING.md` on `vmaf/phase-1`, in a new commit, with the citations of "hard rule 4" for the differences list corrected there, so that Phase 1's PR carries them (option 1 of "The recommendation line of P-033 to P-065 in Phase 1's pending document").
  - From now on the files other than `docs/AI_CONTRIBUTIONS.md` say "agent" alone, in bylines and **Who** lines, and that file alone names the model; what is written stays (option 2 of (a) of "The model's name, and the survey's rendering of §2"). The survey's rendering of §2, the requirements in its own words with no passage of the work order quoted, is within D-013 (option 1 of (b)).
- **Alternatives**: as the pending document lists them for each.
- **Who**: owner, adopting the agent's recommendation (D-054)
- **Date**: 2026-10-29

### D-061 The process choices P-067 to P-077 are confirmed

- **Decision**: the agent's measurement and process choices P-067 to P-077 are confirmed as their entries state them, with their corrections; D-050, D-051 and D-053 change what P-068 and P-072 implement.
- **Who**: owner, adopting the agent's recommendation (D-054)
- **Date**: 2026-10-29

### D-062 Phase 1's PR states D-055's and D-056's limits, and Phase 2's brings the fixes

- **Decision**: D-055 and D-056 stay on `vmaf/phase-2`, which brings them to `main` with Phase 2's PR; `vmaf/phase-1` gets neither, and Phase 1's PR states both as known limits of its analyzer: an rtmp URL gets FFmpeg's `timeout`, with which the input listens on the URL's host and port instead of connecting to them, and a segment FFmpeg's hls demuxer goes on without, after one try, leaves the pair complete (option 1 of "D-055 and D-056 on Phase 1's branch" in `docs/PHASE2_DECISIONS_PENDING.md`).
- **Owner's words**: "No, PR states them (Recommended)", the owner's answer to the agent's question.
- **Alternatives**: D-056 alone on `vmaf/phase-1`; both on `vmaf/phase-1`, each with its tests and a new unit test record.
- **Rationale**: neither changes a committed measurement (`eval/run_all/2026-10-29-d055/`), rtmp inputs are outside the work order's scope, and a port would change Phase 1's code after its records were made.
- **Who**: owner, adopting the agent's recommendation
- **Date**: 2026-10-30

### D-063 Every step is rerun on macOS 26.6.2 with the long runs

- **Decision**: the committed measurements are rerun on macOS 26.6.2 with the long runs, at the time the owner sets for them: every step of `eval/run_all.sh` with the Phase 2 program, the four over every frame included, in place of the rerun of `acceptance-full` and `pooling-full` left for another time, with the machine on AC power and its lid open (option 1 of "The committed measurements on macOS 26.6.2").
- **Owner's words**: "With the long runs (Recommended)".
- **Alternatives**: the rerun now, on its own; none before the PRs, each record stating its macOS version.
- **Rationale**: one rerun of every step checks the Phase 2 program and the new macOS together; on 26.6.2 the 300-frame steps that read Apple's CDN found everything as committed (P-078).
- **Who**: owner, adopting the agent's recommendation
- **Date**: 2026-10-30

### D-064 The process choice P-078 is confirmed

- **Decision**: the agent's measurement and process choices P-078 are confirmed as the entry states them.
- **Owner's words**: "Confirm (Recommended)".
- **Who**: owner, adopting the agent's recommendation
- **Date**: 2026-10-30

### D-065 The repository is public again before the submission

- **Decision**: `zzzniloaix/Mirage` is public again before the submission, as the owner intended. D-012's rationale says it would be made public again for the submission; the agent found it public (GitHub's `private: false`) on 2026-10-30, when it opened Phase 1's PR, and asked whether that was intentional.
- **Owner's words**: "yes making it public was intentional".
- **Implications**
  - D-008's question, as `docs/PHASE1_DECISIONS_PENDING.md` words it, is whether legal or the company's open-source process has to confirm GPL-3.0-or-later "before the repository is made public again". It stays open as whether they have to confirm it, and it is the owner's to check.
  - When the repository was made public again isn't in any committed record.
- **Who**: owner
- **Date**: 2026-10-30

### D-066 Phase 2's PR waits, and Phase 3 starts on a branch of Phase 2's

- **Decision**: Phase 2's PR isn't opened yet; the agent goes on with the work order's later phases, from Phase 3, with a team of agents it leads, until the feature is done. Phase 3's branch, `vmaf/phase-3`, is made from `vmaf/phase-2`, as D-042 made Phase 2's from Phase 1's, and its PR comes after Phase 2's (hard rule 5). Phase 2's PR is opened when the owner says.
- **Owner's words**: "we dont have to open a PR right now, you can lead a team with several agents to do the VMAF until you are all done with the feature", after the agent's report that Phase 2's PR was drafted.
- **Alternatives**: Phase 2's PR first.
- **Overtaken** (2026-11-02): the owner opened Phase 2's PR, #4, from `vmaf/phase-2` at `75cf6e0`, and merged it into `main` that day, as `35dd397`; `main` was merged into `vmaf/phase-3` then (`59a8e20`). The rest of this decision stands.
- **Who**: owner
- **Date**: 2026-10-30

### D-067 The process choices P-066, P-079 and P-080 are confirmed, with the AI rows, and D-053's margin stays

- **Decision**: the agent's measurement and process choices P-066, P-079 and P-080 are confirmed as their entries state them, and so are the parts of `docs/AI_CONTRIBUTIONS.md` on Phase 1 and Phase 2 as of `da0ffb8`. D-053's margin of 25% stays. In the acceptance check over every frame from Apple's CDN at 1 GiB (P-080, `eval/ladder/acceptance-c673738/README.md`) the process peaked at 1068269568 bytes, 5472256 bytes (0.51%) under the limit and 29908992 bytes above what the rule counted for the three pairs it had let start; Phase 2's PR and the paper state that margin as it was measured.
- **Owner's words**, translated by the agent: "All as recommended (Recommended)", the owner's answer to the agent's question.
- **Alternatives**: confirm them and revisit D-053's margin before Phase 2's PR, with a larger margin or a longer warm-up and the check over every frame run again; review the records first.
- **Rationale**: D-058 keeps the limit a rule for starting pairs, not a cap on the process's memory; another margin would need another run over every frame, and the margin measured can be stated as it is.
- **Who**: owner, adopting the agent's recommendation
- **Date**: 2026-10-30

### D-068 §3's sessions: the ladder's scores joined with a session's log

- **Decision**: §3's timeline takes a session's scores from the ladder's, which §2 scores once, each variant over its full length on the reference's timeline. A session is the variant played over each span of media time, with the HTTP timing of its segments, and its curve is, at each frame, the score of the variant played then. Sessions come from a scripted plan of switches, which the tests use, and later from a log the player records. The render and decode paths don't change for it.
- **Owner's words**, translated by the agent: "Offline scores + session log (Recommended)", the owner's answer to the agent's question.
- **Alternatives**
  - Decode each session again in the order it was played, and score its frames against the reference: the scores of the frames as decoded in sequence, a switch's artifacts included, at the cost of a full decode and scoring for each session, and of a resolution change within a stream.
  - Wait for Phase 4 and score in the player while it plays, recording the network and the switches live: the closest to playback, but it needs D-007's plan first, and the network's timing differs at each run.
- **Rationale**: Mirage has no ABR (gap report, "Existing data sources for §3.1"), and §2's ladder scores give each variant's score at each frame of the reference; a session can be attributed again without scoring again.
- **Limits**: a session's scores assume that the player decoded the frames the offline decode did; frames dropped at a switch show only as the decoder's events, not in the scores.
- **Who**: owner, adopting the agent's recommendation
- **Date**: 2026-10-30

### D-069 §3.2's two attribution tests use synthetic content, and the evaluation's ladders public source clips

- **Decision**: the two attribution tests of §3.2, a stream with an encoding degradation on a known segment and one whose score drops at an ad boundary, make small synthetic ladders within the tests, through FFmpeg's libraries: one with a segment encoded at a deliberately low quality, the other with a low-quality "ad" at an `EXT-X-DISCONTINUITY` with `EXT-X-CUE-OUT` and `EXT-X-CUE-IN`. They run in ctest, with nothing to download. The ladders of the paper's evaluation are encoded later from public source clips (D-011), whose clips and encoding parameters the owner picks then.
- **Owner's words**, translated by the agent: "Synthetic for the tests, public source clips for the evaluation (Recommended)".
- **Alternatives**: synthetic content for the evaluation too, the simplest to reproduce, but synthetic pictures aren't natural video and VMAF's behavior on them doesn't stand for real content; D-011's clips for the tests too, the most realistic, but the tests would depend on a download and an encode and run slowly, and the media wouldn't be committed, only the scripts and SHA-256s.
- **Rationale**: tests that make their own inputs are reproducible wherever the build is, with no license question.
- **Who**: owner, adopting the agent's recommendation
- **Date**: 2026-10-30

### D-070 Phase 3 reads SCTE-35 from HLS playlist signaling

- **Decision**: §3.1's SCTE-35 events (cue-out, cue-in, splice point, ad duration) come from HLS playlists: `EXT-X-CUE-OUT`, `EXT-X-CUE-OUT-CONT`, `EXT-X-CUE-IN`, `#EXT-OATCLS-SCTE35`, and the `SCTE35-OUT`, `SCTE35-IN` and `SCTE35-CMD` attributes of `EXT-X-DATERANGE`, whose splice_info_section is decoded (splice_insert, time_signal, break_duration, the splice time). DASH's `EventStream` and SCTE-35 carried within MPEG-TS segments are left as interfaces.
- **Owner's words**, translated by the agent: "HLS playlist signaling (Recommended)".
- **Alternatives**: HLS and DASH's `EventStream` (`urn:scte:scte35:2013:xml`, `urn:scte:scte35:2014:xml+bin`), which `ManifestParser` can read, but mirage_vmaf doesn't score DASH ladders, so their events wouldn't reach a timeline with scores; both, and SCTE-35 within MPEG-TS segments (stream type 0x86), which needs a data stream read while scoring, and whether FFmpeg's hls demuxer gives that stream is unverified.
- **Rationale**: mirage_vmaf scores HLS ladders (§2); this covers the streams it can score.
- **Who**: owner, adopting the agent's recommendation
- **Date**: 2026-10-30

### D-071 Phase 3's first round of questions: the agent's recommendations adopted

- **Decision**: the owner adopts the agent's recommendation on each of the 27 questions of round 1 in `docs/PHASE3_DECISIONS_PENDING.md` as `0f926d8` has them (Q01 to Q08, Q17 to Q20, Q22 to Q35 and Q43): the answers that the work packages on the path to §3.2's two acceptance tests need before they start. D-072 to D-081 record each decision. Q01 and Q08 are marked D-007; the answers chosen change neither the scorer nor the render and decode paths, so neither needed a ruling or a plan under D-007. Round 2's nine questions are asked later.
- **Owner's words**, translated by the agent: in each of the agent's eleven questions, the option marked as its recommendation: "(B) A separate timeline document" for Q01, "(a) A demux-only pass in the timeline build" for Q08, "(c) Reference frames and the playlist time" for Q02, "(c) The pairs' curves, a session's drops clipped to its spans" for Q22, and "The whole group as recommended" for Q03 to Q07, Q17 to Q20, Q23 to Q27, Q28 to Q30, Q31 and Q32, Q33 to Q35, and Q43's eight items; and "Ask later" for round 2.
- **Not covered, still open**: the questions of rounds 2 and 3 (17); P-081 and the design's 28 proposed process choices, which are recorded from P-082 on as their packages start.
- **Alternatives**: deciding each question separately.
- **Who**: owner
- **Date**: 2026-11-02

### D-072 The timeline is a document of its own, versioned, naming its ladder report by two hashes

- **Decision**
  - The timeline's events and its attributions are written in a separate timeline document, one per build, for one ladder report and at most one session. Scores are read from the report, not copied, so the scoring run's output and the committed records stay as they are. That §7 puts both arrays in `mirage_vmaf`'s output is a difference to report (Q01 (B)).
  - Its layout, as schema version 1, is that of the design's §8 with the event types of its §5.9: §7's names (`timeline`, `attributions`, `interval`, `drop_magnitude`, `overlapping_events`), extended with positions on the reference's frames, spans, ids and seconds; `overlapping_events` as groups in §3.1's order of sources, each event with its offsets in seconds and in frames; the detection's parameters and the report's provenance copied; the aligner's unpaired frames filed under `vmaf`, a difference to report (Q04 (a)).
  - It carries an integer `schema_version`, from 1, and a JSON Schema file under `docs/schema/`; `tool_version` and `git_commit` come with Phase 5, and the eval tooling records the commit when it runs, as P-006 has it (Q05 (a)).
  - It names its ladder report by the SHA-256 of the report's bytes and by the SHA-256 of a canonical digest of what attribution reads, which redaction leaves unchanged (Q06 (c)).
- **Alternatives**: the two arrays in the ladder report, as §7 lists them, each new session then scoring again or rewriting the scored file; the session's curve copied into the document; the per-variant events recorded in the report by the analyzer while it scores, a D-007 matter; §7's literal shapes only; the layout declared provisional until Phase 5; `tool_version` and `git_commit` now, or no version at all; one of the two hashes.
- **Rationale**: D-068 scores a ladder once for many sessions; the committed records and their checks stay valid; a new format costs nothing to version from its first day.
- **Who**: owner, adopting the agent's recommendation (D-071)
- **Date**: 2026-11-02

### D-073 One time base: events on the reference's frames, offsets in its playlist time; a wall clock for observed events only

- **Decision**
  - Events are placed and compared on the reference's frames, as integers, and each keeps its media key, the report's discontinuity sequence and the PTS. Offsets are printed in seconds of the reference's playlist time, each frame at its segment's EXTINF sum plus its PTS offset within the segment, and where the reference has no segment map (a mezzanine, a refused map) in the frame index times the frame duration. Wherever the map exists both are computed at every scored reference frame and compared, and each frame's PTS is compared with the frame grid of its playlist discontinuity sequence; each run of frames beyond half a frame goes into the document's warnings (the design's §4.2). Offsets in seconds of that axis, not PTS differences, are a difference from §3.1 to report (Q02 (c)).
  - Only observed events have a wall clock: a session fetch's requests, and later the player's log, as microseconds on one steady clock from a UTC time sampled at the session's start. Offline events (scores, playlist tags, the decoder's facts) have none, a difference to report (Q03 (b)).
- **Alternatives**: raw reference PTS for everything; seconds of the report's sequences laid end to end; the frame index times the frame duration everywhere, the agent's close second, the better choice for playlists with whole-second EXTINF; the observation time with no common anchor; dates from `EXT-X-PROGRAM-DATE-TIME` for offline events too.
- **Rationale**: raw PTS repeat where an ad restarts at the main content's origin (50 PTS values each name two reference frames of testgen's ad ladder, `eval/phase3-survey/design-evaluation/runs/09_axes.txt`); the playlist time stays right after a missing frame or a change of frame rate, where the frame index's seconds don't (`eval/phase3-survey/design/runs/seconds-check.txt`), and its limit at a sequence's first frame is stated and tested (`eval/phase3-survey/review-3/runs/seconds-check-sequence-start.txt`).
- **Who**: owner, adopting the agent's recommendation (D-071)
- **Date**: 2026-11-02

### D-074 Each scored frame's segment, and the keyframes, come from a demux pass of the timeline build

- **Decision**: the timeline build reads each scored media playlist again, demuxing without decoding; it places every packet in its segment by its byte position, checks each frame against the report's PTS, and takes the keyframes and the corrupt flags from the packets' flags. The scorer and the report don't change (Q08 (a)).
- **Alternatives**: the analyzer recording them while it scores, which changes its reading of its inputs and the report, a D-007 and D-068 matter; PTS against EXTINF sums, FFmpeg's own rule, with no extra read.
- **Rationale**: exact on every playlist probed, 200 of 200 frames on each of 15 playlists (`eval/phase3-survey/design-evaluation/runs/03_segmap.txt`, `04_join_check.txt`), where FFmpeg's rule placed 145 and 193 of 200 packets (`eval/phase3-survey/design-library/runs/map-by-pos-*.txt`); the PTS check makes a failure visible. Its time on real ladders: MEASUREMENT PENDING.
- **Who**: owner, adopting the agent's recommendation (D-071)
- **Date**: 2026-11-02

### D-075 A rung is named by its master entry and URI, with both of its BANDWIDTH ranks

- **Decision**: in every output a rung's identity is its master entry's index and its URI, and both its ascending and its descending BANDWIDTH rank are printed as labels (1 the lowest, 1 the highest) (Q07 (d)).
- **Alternatives**: the entry and the URI only; one of the two ranks.
- **Rationale**: the identity never changes, and printing both ranks imposes no reading of a numbered rung that the work order doesn't give.
- **Who**: owner, adopting the agent's recommendation (D-071)
- **Date**: 2026-11-02

### D-076 Playlist and cue events: the cue-in ends a break, D-070's tags only, no inferred ad boundaries, DASH as an interface

- **Decision**
  - An ad break ends at its cue-in; without one, at the duration its tag gives (`EXT-X-CUE-OUT`'s value, `EXT-X-DATERANGE`'s `DURATION` or `END-DATE`), then `PLANNED-DURATION`, then the message's `break_duration`, then `segmentation_duration`. Every value is kept (Q17 (a)).
  - Phase 3 reads D-070's list of tags only: `#EXT-X-SCTE35`, `#EXT-X-SPLICEPOINT-SCTE35` and Adobe's `#EXT-X-CUE` are kept as raw `tag` events, a difference to report (Q18 (a)).
  - An `EXT-X-DISCONTINUITY` without cue tags is a `discontinuity` event, never an inferred ad boundary (Q19 (a)).
  - DASH periods: a `period` event type is reserved and the design's cue interface (§5.5) declared, with no reader, a difference to report (Q20 (a)).
- **Alternatives**: the tag's duration first, Google Video Stitcher's rule, or the message's `break_duration` first; the other signalings read as well; discontinuities taken as ad boundaries, always or as an option; an MPD's periods and EventStreams read.
- **Rationale**: the cue-in is where the media changes back, and keeping every value shows where they disagree; D-070 decided the list; the evaluation mustn't claim SCTE-35 where none was signalled; with no DASH scoring, DASH events would reach no curve.
- **Who**: owner, adopting the agent's recommendation (D-071)
- **Date**: 2026-11-02

### D-077 Drop detection: on the pairs' curves, against a trailing median, T = 6 by default, W and N required

- **Decision**
  - Detection runs on each scored pair's curve; a session's drops are its pairs' drops clipped to the spans that played each variant, under the design's three rules for them (§6.3) (Q22 (c)).
  - The baseline is the median of the last W points that weren't low, used once W/2 such points exist; the first W/2 points of a curve therefore can't be low, which the document's detection record states (Q23 (a)).
  - W and N count points of the curve; points without a score are skipped, nothing invented at them (Q24 (a)).
  - The first pair of each libvmaf context (D-037) gets no special case (Q25 (a)).
  - T is 6 by default, the work order's suggestion; W and N have no default until they are measured on real video, and must be given. `mirage_vmaf timeline` detects only when W and N are given; otherwise its document has `detection: null` and no attributions, and it says why on stderr (Q26 (a) 1, (b) 2). The acceptance tests pin their own parameters, T = 6, W = 50 and N = 12 (the design's P-R).
  - An attribution gives `drop_magnitude`, the baseline minus the drop's minimum, and `mean_drop`, the baseline minus the drop's mean (Q27 (c)).
- **Alternatives**: the pairs' curves only; the session's curve with a baseline of its own; the session's curve only; the mean of the same points, the median of the last W points low or not, or one median per curve; W and N in reference frames or in seconds; a libvmaf context's first frames left out of the curve or of the baseline; all three parameters required, or all three set from the synthetic sweep; detection always run, or an option to turn it off; one of the two magnitudes.
- **Rationale**: the prototype's trailing median found both acceptance drops exactly, with no drop in either control, for every T from 3 to 40 and N from 1 to 24 of its grid, at W = 10, 25, 50 and 100 (`eval/phase3-survey/design-evaluation/runs/05_detection_sweep.txt`); against a session's own baseline, whether a switch is a drop changed between T = 5 and T = 5.5 on one plan (`eval/phase3-survey/review-adversarial/runs/switch-t-sweep.txt`); leaving a context's first frame out moves the ad's drop off its cue by one frame (`eval/phase3-survey/design/runs/detection-semantics-ad.txt`); nothing measured on real video sets W and N.
- **Who**: owner, adopting the agent's recommendation (D-071)
- **Date**: 2026-11-02

### D-078 Attribution: the curve's own inputs, strict overlap with optional margins, no ranking

- **Decision**
  - An attribution lists the events of its curve's own inputs: for a pair, the distorted variant's and the reference's; for a session, those of the variant played in each span, the reference's and the session's own (Q28 (a)).
  - An event meets an interval [a, b) of reference frames when it is a point f with a ≤ f < b, or a span [s, e) with s < b and e > a. Margins before and after, zero by default, can widen the interval (Q29 (c)).
  - The events come in groups in §3.1's order of sources, by offset within a group, with no ranking (Q30 (a)).
- **Alternatives**: every scored variant's events, or the distorted input's only; points exactly at the end listed and flagged, or closed intervals; a ranking by a heuristic, or a likely-cause field.
- **Rationale**: another rung's copies of a tag stay out of a curve's answer, and the reference, whose timeline every curve is on, stays in; overlap is the claim, and a ranking would be a causal model that needs an evaluation of its own.
- **Who**: owner, adopting the agent's recommendation (D-071)
- **Date**: 2026-11-02

### D-079 Two subcommands of `mirage_vmaf`, and a JSON reader written in the repository

- **Decision**: `mirage_vmaf timeline` builds, detects and writes a document, reading the media once; `mirage_vmaf attribute` queries a document without reading media, printing text by default and JSON with `--format json`; their options are the design's §7's, each also a config-file setting (D-030); `mirage_vmaf`'s existing command lines keep their meaning (Q31 (a)). The JSON reader is written in the repository and builds a document tree, with no new dependency, as D-030 chose for the config file; it reads large arrays as a stream only if a measurement of a full report's load says it must (Q32 (a)).
- **Alternatives**: one subcommand that builds and queries; a separate program; a third form of `mirage_vmaf`'s options; a streaming reader from the start; a header-only library through FetchContent.
- **Rationale**: the build does its reading once, and queries are offline, cheap and deterministic; no dependency is added.
- **Who**: owner, adopting the agent's recommendation (D-071)
- **Date**: 2026-11-02

### D-080 The acceptance tests' synthetic content

- **Decision**: the tests encode D-069's ladders with libx264 when the build's FFmpeg has it and with FFmpeg's MPEG-2 encoder otherwise, recording which (Q33 (c)). Acceptance test 2's ad restarts its timestamps at the main content's origin, and two more ad ladders, one from 1 s and one with continuous timestamps, are made in the same test's process (Q34 (d)). The rest of the content is as testgen's prototype measured it: the fractal-noise source, the calm ad, continuity counters marked at the splice, no binary SCTE-35 in the ladders, the generator compiled with optimization in every build type, and top-rung mode (Q35 (a)).
- **Alternatives**: libx264 only, the tests skipped without it, or MPEG-2 only; one arrangement of the ad's timestamps; each item of testgen's list decided on its own; the existing tests' ramp source and MPEG-2 helpers, whose ladder fails D-002's BANDWIDTH order.
- **Rationale**: an acceptance test that skips shows nothing; both encoders gave clear drops on the intended frames where they were run (`eval/phase3-survey/design-evaluation/runs/10_attribute_final.txt`); with MPEG-2, the ad from 1 s and the continuous ad are MEASUREMENT PENDING, as are the three ad ladders' time in a Debug build.
- **Who**: owner, adopting the agent's recommendation (D-071)
- **Date**: 2026-11-02

### D-081 The ladder timeline's eight defaults

- **Decision** (Q43, option 1 of each item)
  - (a) A live media playlist fails the build, which names it.
  - (b) Ladder reports are read in `75cf6e0`'s layout and later only: older layouts and pair reports are refused, naming what is missing, and relative paths are taken from the current directory, as `mirage_vmaf` takes its inputs.
  - (c) A variant whose frames don't all match the demux pass gets no segment map: its segment-bound events are left out, with a warning.
  - (d) An unpaired frame sits at the next paired frame of its input, by index.
  - (e) A playlist that several master entries name is ranked by the highest of their BANDWIDTHs.
  - (f) A tag that several rungs' playlists carry is kept once per variant.
  - (g) A drop runs from its first low point's reference frame to the frame of the curve's next point, half-open; an interval given in seconds starts and ends at the first reference frames at or after its two ends on the axis.
  - (h) A corrupt packet sits at the flagged packet's frame, with the next segment boundary in its payload.
- **Alternatives**: the other options of each item, as `docs/PHASE3_DECISIONS_PENDING.md` lists them under Q43.
- **Rationale**: each default keeps what the data shows, places nothing it can't place exactly, and says in the document what it left out.
- **Overtaken in part** (2026-11-17, D-124 (g) 4): `mirage_vmaf attribute` reads a document's relative report path as D-121 (a) has the panel read it, from the current directory where the file is there, else from the document's directory.
- **Who**: owner, adopting the agent's recommendation (D-071)
- **Date**: 2026-11-02

### D-082 The owner's name comes off the repository's text and its new commits; the public history isn't rewritten

- **Decision**: from 2026-11-02 the commits carry the GitHub user name as their author's name, with the GitHub noreply address as before, and the owner's name is taken out of the repository's text. It was only in this log's **Who** lines, which `0f926d8` changed on `vmaf/phase-3` (the header's note); the branches already pushed keep those lines until `vmaf/phase-3`'s changes reach them. The public history isn't rewritten: a one-line `.mailmap` maps the noreply address to the user name, so that `git log`, `git shortlog` and `git blame` show it for every commit (PR #3, from the branch `chore/mailmap`, open). The five commits of `vmaf/phase-2` after `475ace3` (`c673738`, `83e1e25`, `7d78a79`, `da0ffb8`, `75cf6e0`), whose author fields carry the owner's name, were pushed as they are on 2026-11-02; Phase 2's PR still waits (D-066).
- **Owner's words**, given in another session of the agent and translated there: "Change it, of course it has to change", on the commits' author name; "ok", to the plan above; "Push it", to pushing `vmaf/phase-2`.
- **Alternatives**: a rewrite of the public history, as D-012's did for the commits' e-mail addresses; the five commits renamed before their push.
- **Rationale**: the five commits' ids are cited in committed records (`eval/ladder/acceptance-c673738/`, D-067's "as of `da0ffb8`"), which renaming them would break, and the `.mailmap` covers how every commit is shown.
- **Who**: owner
- **Date**: 2026-11-02

### D-083 The engineer-tools panels go in as built (D-007's plan for them)

- **Decision**: the D-007 plan in `plan/engineer_tools_decisions_pending.md`, section 1, is approved with its option 1, the panels as built. Every upload keeps a reference to the frame on screen until the next one (`upload_frame` in `run_session`); `VideoRenderer::interpretation()`, `AudioDecoder::set_tap` and the `LoudnessTap` in `MediaSession` stay; L measures the decoded audio before the resampler. The panels work only while they are open: S and B on threads of their own, L on the audio decoding thread.
- **Owner's words**, translated by the agent: "As it is now (Recommended)", for which of the plan's three options the panels take.
- **Alternatives**: keep the reference only while P, S or X is open, so that nothing changes per frame while they are closed, and opened while paused they show nothing until the next upload; leave the panels out of the player, as tools of their own that read files, like `mirage_vmaf`, which lose the frame on screen and the audio being heard.
- **Rationale**: while the panels are closed, each frame shown costs one reference taken and dropped and a loop over its side data, and each decoded audio frame one relaxed atomic load; in exchange P, S and X show the frame on screen as soon as they open, paused or not.
- **Measured** (2026-11-03): a 1080p60 H.264 clip decoded by VideoToolbox, 30 s per run, the panels closed and all five open in turn, two runs of each: 1808 and 1809 frames presented closed, 1810 and 1810 open, 0 or 1 late frame dropped per run, no audio underrun (`plan/engineer_tools_runs/gui-2026-11-03/`).
- **Who**: owner, adopting the agent's recommendation
- **Date**: 2026-11-03

### D-084 The conformance checks keep their thresholds and error classes

- **Decision**: the HLS and DASH conformance checks go in with the thresholds the code has (`src/HlsConform.h`: `kPeakSlack` 0.01, `kOverDeclared` 1.50, `kAverageSlack` 0.10, `kRateSlack` 0.002, `kDurationSlack` 0.050 s; `src/DashConform.h`: `kTimeSlack` 0.050 s, `kTimeBad` 0.500 s, `kAlignSlack` 0.100 s, `kAlignBad` 0.500 s, and a quarter and half of a nominal @duration) and with the findings that count as errors as they are. The other questions of the plan's section 2 stay open: a note for a @bandwidth between the two rates the DASH check computes, whether the Conformance tab sizes every segment by default, and how the player reaches the DASH check for an MPD it cannot play.
- **Owner's words**, translated by the agent: "Use the current values for now (Recommended)".
- **Alternatives**: change some of them before the merge.
- **Rationale**: the values are the agent's; each is one line to change after the merge.
- **Decided** (2026-11-03, after the merge; the owner adopting the agent's recommendation each time): the three questions left open above.
  - A @bandwidth between the DASH check's two rates gets no note; the text report gives both rates, a column "safe" next to "needs". Owner's words, translated by the agent: "Add a safe column, no note (Recommended)". Alternatives: a note on each such Representation; as it was, the safe rate in the JSON only. In the committed runs such a @bandwidth is common (`plan/engineer_tools_runs/dashcheck/`: every Representation of `akamai_bbb`), so a note would be noise.
  - The Conformance tab keeps sizing every segment by default. Owner's words: "Keep sizing by default (Recommended)". Alternative: only the segments read, a lower bound for the peak.
  - The player reaches the DASH check through a URL field in the Conformance tab, which runs it in the player's process with nothing playing; the open path is untouched. Owner's words: "Add a URL input box to the check tab (Recommended)". Alternatives: open MPDs in the player (another FFmpeg build and the open path: a D-007 plan); the command line only.
- **Who**: owner, adopting the agent's recommendation
- **Date**: 2026-11-03

### D-085 One PR for the engineer tools

- **Decision**: the panels, the HLS conformance check and the DASH conformance check go to main in one PR, the three in their order.
- **Owner's words**, translated by the agent: "One PR (Recommended)".
- **Alternatives**: three PRs, one per part, each based on the one before until that one merges.
- **Rationale**: one review and one merge; D-083 covers the only part that changes the player's render, decode and audio path.
- **Who**: owner, adopting the agent's recommendation
- **Date**: 2026-11-03

### D-086 A variant refused under D-081 (c) keeps none of the demux pass's frame facts

- **Decision**: a variant whose frames don't all match the demux pass, which D-081 (c) leaves without a segment map and its segment-bound events, also keeps none of the pass's keyframes, corrupt packets or PTS: its media holds only the reason it was refused, with D-081 (c)'s warning (Q45, a question the implementation of WP06 raised).
- **Owner's words**, translated by the agent: "Leave them out too (Recommended)".
- **Alternatives**: keep its keyframe and corrupt-packet events, placed by the pass's frame order.
- **Rationale**: those positions are in a frame order that the report contradicts, and D-081 places nothing it can't place exactly; D-069's ladders are never refused.
- **Who**: owner, adopting the agent's recommendation
- **Date**: 2026-11-04

### D-087 Cue-outs don't nest

- **Decision**: a cue_out that another cue_out follows before any cue_in has no cue_in: it ends at the duration it declares, under D-076's order, or makes no ad_break and gets a warning; the later cue_out pairs with the next cue_in. No ad_break spans another, as a vendor's early notice before the cue-out proper would otherwise make (Google Video Stitcher's `X-TYPE="EABN"`) (Q46, a question the implementation of WP04 raised).
- **Owner's words**, translated by the agent: "They don't nest (Recommended)".
- **Alternatives**: each cue_out paired with the first cue_in after it, so that two breaks end at the same cue_in, one spanning the other, as the design's §5.5 reads literally.
- **Rationale**: a break that spans another would list the second's cues as the first's; a cue_out without its own cue_in keeps its declared duration.
- **Overtaken** in part (2026-11-10, D-109 (e)): in SCTE 35's hierarchy of advertising segments, a Break that declares a duration makes an ad_break around those of the levels below it, so that one ad_break spans another there; the rest of this decision stands.
- **Who**: owner, adopting the agent's recommendation
- **Date**: 2026-11-04

### D-088 A backward seek waits for a video keyframe at or before its target (D-007's plan for it)

- **Decision**: the D-007 plan in `plan/engineer_tools_player_fixes.md`, section 1, as written. After a backward seek on an input with video, the demuxer queues nothing until it has read a video keyframe at or before the frame to show. It seeks to the keyframe `KeyframeIndex` knows for certain; otherwise it seeks again from further back, 1, 2, 4, 8 … s, down to the media's start. Seeks in MP4 and Matroska, which land on keyframes from the container's index, read as before.
- **Owner's words**, translated by the agent: "Check where it lands, and go back if it doesn't work (Recommended)".
- **Alternatives**: index every keyframe at open by reading the whole input once (exact, but a full read before the first seek, and not for network inputs); no fix, so the player does what FFmpeg's command line does.
- **Rationale**: on an MPEG-TS, a backward seek lands on a packet at or before its target that need not be a keyframe, and a seek after the last keyframe but one showed no frame (`plan/engineer_tools_runs/seek-2026-11-03/`). The check costs packets read again where the landing is wrong, and nothing where it is right.
- **Who**: owner, adopting the agent's recommendation
- **Date**: 2026-11-03

### D-089 The UI shows positions from the video's start, with a PTS mode

- **Decision**: the plan's section 2. The UI shows positions: PTS minus the video stream's start time (else the container's, else 0; 0 for live). A fourth timecode mode shows the absolute PTS. The QA flags `--ui-sub-at`, `--speed-seq seek:` and `scrub:` take positions. The demuxer, the decoders, the clocks, the logs, the HUD's and the frame inspector's PTS rows, `B` and the Alignment tab keep the PTS.
- **Owner's words**, translated by the agent: "Count from the video's start, and add a PTS mode (Recommended)". The option said that the QA flags would take positions too.
- **Alternatives**: positions from the container's start, which `ffmpeg -ss` and VMAF count from; absolute PTS everywhere, with the bar spanning the start to the start plus the duration.
- **Rationale**: the first frame reads 0 and is frame 0, as the frame inspector numbers it, and the PTS is one click away.
- **Who**: owner, adopting the agent's recommendation
- **Date**: 2026-11-03

### D-090 The renderer: constants at the container's depth, the frames' own tags, buffers bound at their depth (D-007's plan for them)

- **Decision**: the plan's section 3, with 3.1 (b), 3.2 (a) and 3.3.
  - The HW path's YUV→RGB constants come from the container's code values. The software path's SDR output gets `SWS_FULL_CHR_H_INT`, so that the two paths agree.
  - `upload()` follows each frame's own colour tags and reconfigures the renderer when the interpretation changes.
  - VideoToolbox's buffers are bound by their planes' bytes per element. A buffer the HW path cannot bind is copied to the CPU and converted by sws.
- **Owner's words**, translated by the agent: "Fix all of it as recommended (Recommended)".
- **Alternatives**:
  - 3.1: (a) the HW constants alone; (c) software frames converted on the GPU.
  - 3.2: (b) both programs built at open; (c) tag changes reported only; (d) a primaries uniform.
  - 3.3: a table of fourccs, or a packed shader for 'y416'.
- **Rationale**: 10-bit white fell short of white, and 8-bit greys were tinted. After a tag switch, PQ frames were drawn with the SDR program. 'x422', 'x444', 'sv44' and 'y416' were garbled or not drawn (`plan/engineer_tools_runs/investigate-2026-11-03/render/results.txt`, [C1] to [C10]).
- **Who**: owner, adopting the agent's recommendation
- **Date**: 2026-11-03

### D-091 Decode errors shown, a failed reopen handled, the stream's downmix levels, the W strip over both channels (D-007's plan for them)

- **Decision**: the plan's section 4, as recommended.
  - 4.1, option (1): `Decoder` counts decode errors. They show in the I panel's Decode line, in `--av-report` and in the startup watchdog, with `--no-hw` named next to VideoToolbox's errors. There is no fallback to software.
  - 4.2: `push`, `pull` and `flush` do nothing without a codec context, and a track switch whose decoder cannot be opened says so.
  - 4.3, (C) with (A): the stereo downmix follows the downmix levels a stream carries. The LFE is left out unless the stream gives its level, and the output is not normalised.
  - 4.4: the W strip takes the peak of both channels, and its comment says 1.0 s.
- **Owner's words**, translated by the agent: "All as recommended (Recommended)".
- **Alternatives**:
  - 4.1 (2) to (4): a fallback to software after N failures in a row, with or without decoding the current GOP again, or until the next keyframe.
  - 4.3: (B) the LFE at a fixed level; (D) a control for it; `rematrix_maxval` 1 or a limiter for the normalisation.
  - 4.4: two buffers, or peaks taken in the audio callback.
- **Rationale**: for an engineer's player, seeing a failure matters more than hiding it. FFmpeg's own downmix and its AC-3 decoder leave the LFE out (`plan/engineer_tools_runs/investigate-2026-11-03/audio/results.txt`, 2b).
- **Who**: owner, adopting the agent's recommendation
- **Date**: 2026-11-03

### D-092 The timeline document's open forms: the axis's per-frame values, a pair's number, missing values, and the rest as built

- **Decision**: four choices WP08's review left to the owner (Q48 to Q51):
  - (a) **The axis's per-frame values** (each reference frame's playlist-time ticks and media key, which WP08 adds to design §8's axis so that `attribute` places intervals and margins without the media) are written as stretches whose step is a rational, the frame duration in ticks, with a phase: the k-th frame of a stretch has the value first + floor((phase + k × num) / den). A frame that doesn't follow starts a new stretch, so the values stay exact whatever the input; where a frame isn't a whole number of ticks, as at 24000/1001 and 60000/1001 fps on MPEG-TS's 90 kHz clock, the document still grows with segments, not frames (Q48).
  - (b) **A pair's number** in the document, in `variants[].pair`, in curve references and in `--curve pair:<k>`, is the report's own `pairs[].index`, the plan's; the code maps it to the pair's position among the report's complete pairs (Q49).
  - (c) **A value a variant doesn't have is null**: as WP08 built it for the bandwidth, both ranks and the playlist of a variant without master entries or one that isn't a rung, and also for the segment map of a variant without a playlist (a mezzanine reference), where WP08 wrote `"ok"` (Q50).
  - (d) **WP08's other forms stay as built** (Q51): `axis.runs`, every run of design §4.2's check, structured, with its warning flag, the warnings' texts staying in `axis.warnings`; a curve as `{"kind": "pair", "index": k}`; rationals as `"num/den"` strings; `overlap.scope` `"curve-inputs"`; the runs' tests `"clocks"`, `"playlist-grid"` and `"report-grid"`; the stretches' member names; `detection.curves` as the curves detection ran on, with `session_rules` null; all six groups of overlapping events, empty ones included; and a strict reader, which requires every key, refuses unknown keys and recomputes every value in seconds, so that any addition takes a new `schema_version`.
- **Owner's words**, translated by the agent: (a) "Rational-step stretches (Recommended)"; (b) "The report's numbers (Recommended)"; (c) "All null (Recommended)"; (d) "All as built (Recommended)".
- **Alternatives**: (a) one value per frame; only what the ladder report doesn't hold, the axis restored from the document and the report together, so that `attribute` would always need `--report`, which design §7 makes optional; WP08's stretches with a whole step. (b) The position among the complete pairs, as WP08 built it. (c) `"none"`, or `"ok"` as built, for a mezzanine's segment map. (d) Each item asked on its own.
- **Rationale**: (a) Where a frame isn't a whole number of ticks the muxer's PTS step alternates, so WP08's whole-step stretches cover at most 4 frames at 24000/1001 and 2 at 60000/1001 (WP08's test of the axis's stretches where a frame isn't a whole number of ticks, `tests/test_timeline_doc.cpp`). The review measured such documents with a probe that isn't committed and found them larger than one value per frame would be; its figures are left out. A rational step keeps the document exact and self-contained. (b) The report's number is the one a reader of the report sees, and it doesn't shift when a pair fails. (c) The document writes only what its inputs show. (d) As the agent recommended.
- **Who**: owner, adopting the agent's recommendation
- **Date**: 2026-11-05

### D-093 A seek finds no keyframe before its target: D-088's tries go on to the media's start, with no cap

- **Decision**: D-088 stays as written. When no flagged keyframe lies at or before a seek's target, the tries go back to the media's start, and everything up to the target is decoded. The owner first chose a cap at 16 s and then withdrew it.
- **Owner's words**, translated by the agent: on 2026-11-04, "Back off 16 s at most (Recommended)". On 2026-11-05, told that the agent's description of the cap was wrong: "Withdraw the cap, back to D-088 (Recommended)".
- **Alternatives**:
  - the cap at 16 s, after which the try's position is read again without waiting (the first choice);
  - a cap at 16 s or the longest keyframe interval seen, whichever is longer;
  - the cap with the decoder's `output_corrupt` flag, so that the frames FFmpeg marks as possibly corrupt are shown.
- **Rationale**:
  - A code review of the merged branch found the case. In an H.264 MPEG-TS whose I-frames are neither IDR nor marked by a recovery point SEI, FFmpeg flags only the first frame as a keyframe, so a seek in it decodes from the start, and the cost grows with the target's position.
  - The agent first said that with the cap, the target's frame would show whenever an I-frame lay within the 16 s. A unit test then showed otherwise.
  - With three references, x264's default, FFmpeg 8.1.1's H.264 decoder makes no frame from such an I-frame. With one it starts there. With `output_corrupt` it makes frames, but flags nearly all of them as corrupt, and D-091's counts (the I panel's Decode line, `--av-report`) would count each one (`plan/engineer_tools_runs/review-2026-11-05/`).
  - With three references only an IDR starts it, here the first frame, so only reading from the start lands on the target (`tests/test_demuxer_seek.cpp`).
- **Who**: owner, adopting the agent's recommendation (both times)
- **Date**: 2026-11-04 (the cap), 2026-11-05 (withdrawn)

### D-094 The seek bar spans from the video's first frame to the media's end

- **Decision**: the duration the UI shows, and the seek bar's span, run from where positions count from (D-089: the video stream's start) to the media's end, which is the container's start plus its duration. Everywhere else the container's duration stays as it is.
- **Owner's words**, translated by the agent: "From the video's first frame to the end (Recommended)".
- **Alternatives**: the container's duration, as ffprobe gives it, as before.
- **Rationale**: avformat counts the container's duration from its earliest stream, often the audio, while the bar starts at the video's first frame. So when the audio starts first, the bar ran past the media's end: the playhead could not reach it, and the remaining time did not reach 0. On FFmpeg's MPEG-TS of AAC and H.264, the audio starts at 1.458667 s, the video at 1.48 s, and the container lasts 6.021333 s (`plan/engineer_tools_runs/review-2026-11-05/`). The same code review found it.
- **Who**: owner, adopting the agent's recommendation
- **Date**: 2026-11-04


### D-095 Bugs found on the way are fixed without asking: the agent plans, audits and fixes them

- **Decision**: a small bug the agent finds on the way, in a check or a review, is fixed without asking the owner first. The agent writes the plan D-007 asks for, audits the plan itself, then fixes, tests and records the bug, and reports what it did. By the agent's reading, three things stay the owner's: design choices, outward actions (a push, a PR), and anything hard to undo.
- **Owner's words**, translated by the agent: "If you have bugs, just fix them. Make a plan yourself, audit the plan yourself, fix it yourself. Small things like this you don't need to ask me about."
- **Alternatives**: the owner approving each fix of the render or decode path first, as D-007 had it.
- **Rationale**: the agent had asked whether to plan fixes for two findings of the scripted checks, the scrub preview's landing on an MPEG-TS and a one-code colour offset, and the owner answered this way.
- **Who**: owner
- **Date**: 2026-11-05

### D-096 The HLS check matches break markers across renditions, reads encrypted segments without their key, and writes its report as a page

- **Decision**: `mirage_hlscheck` and the Conformance tab check where each variant, audio and subtitle playlist marks its breaks (`src/HlsMarkers.h`): `EXT-X-DATERANGE`, and the tags named by `--marker-tag`, matched by ID. A tag should come before the segment nearest the break, an interstitial or SCTE-35 `START-DATE` should fall on a segment boundary, a rendition carrying a tag should mark every break; `--markers-only` reads the playlists alone. SAMPLE-AES, SAMPLE-AES-CTR and ISO-23001-7 segments are read without their key (container, timestamps and the clear NAL headers; nothing decoded); AES-128 ones are only sized. `--html FILE` writes the report as one self-contained page (`src/HlsReportHtml.h`).
- **Owner's words**, translated by the agent: "start doing it now", after the agent's account of why the check could not read an encrypted stream and what the marker check would add; for the page, "the HLS report is still not good, can you make it more stylish and readable", and after looking at it, "looks OK, commit it".
- **Alternatives**: decrypt the segments, which needs keys and a licence server this repository has no business with; leave the marker check to a script outside the repository; a text report only.
- **Rationale**: the playlists of a protected stream are readable, and so are everything but the samples of a SAMPLE-AES segment: the timing and alignment checks need no key. A page reads better than the terminal table and can be attached to a ticket as it is.
- **Pending**: `kMarkerSlack`, the 50 ms within which a marker counts as on a boundary, is the agent's value; the owner has not decided it.
- **Who**: owner, adopting the agent's recommendation
- **Date**: 2026-11-04 and 2026-11-05

### D-097 The player shows the marker check: a URL mode, marker cards, the Alignment timeline

- **Decision**: in this order, (1) the Conformance tab checks an HLS master given by URL or path as well as the one playing, so a stream the player cannot open (DRM) is still checked, the result kept across media like the DASH mode's (D-084); (2) a Break markers section above the findings, a card per splice point with each rendition's marker, offset and a seek to three seconds before the break, a marker-tag field, a Markers only switch, tags with an ID offered as candidates, and Export HTML; (3) the Alignment tab's timeline draws each splice point and where each rendition marks it. The open path is untouched; playing DRM content is not part of this repository.
- **Owner's words**, translated by the agent: "start in this order", for the agent's proposal of these three steps, URL mode first.
- **Alternatives**: the findings in the existing list only; ticks on the seek bar (offered as a later addition); a fallback in the open path for DRM streams, which needs a D-007 plan.
- **Rationale**: the URL mode is what lets a DRM stream be checked in the player at all, without the open path; the cards give the numbers, the timeline shows the offset at a glance.
- **Measured** (2026-11-05): on the package `tests/hlsmarkers_demo.sh` makes, the tab's JSON report is the command line's byte for byte, the master playing and by URL (`plan/engineer_tools_runs/hls-markers-2026-11-05/`).
- **Who**: owner, adopting the agent's recommendation
- **Date**: 2026-11-05

### D-098 The marker PR is stacked on PR #6, its records after it opens

- **Decision**: PR #7 (`feat/hls-markers`) holds the marker work alone, based on PR #6's branch `feat/engineer-tools-followups`, and is retargeted to `main` once #6 merges. The player fixes it was first written over stay on their own branch. Its records (D-096 to D-098, `docs/AI_CONTRIBUTIONS.md`, the run record) come in a commit after the PR opened.
- **Owner's words**, translated by the agent: "Stack on PR #6 (Recommended)"; "Open PR now, records later (Recommended)".
- **Alternatives**: push the player fixes too and stack two PRs; wait for #6 to merge and open against `main`; the records before the PR.
- **Rationale**: the two commits apply to PR #6's branch without a conflict, and on `main` they do not; a PR of the marker work alone reviews on its own. The one change the move needed: the seek takes a playlist position, as the Manifest tab's tags do on that branch.
- **Who**: owner, adopting the agent's recommendation
- **Date**: 2026-11-05

### D-099 The axis's playlist-time ticks get a whole multiplier; WP08b's and WP09a's other choices stay as built

- **Decision**: three answers on choices that WP08b and WP09a's review left to the owner (Q52 to Q54):
  - (a) A stretch's values follow first + s × floor((phase + k × num) / den), with s a whole multiplier, 1 unless the values are kept in a unit s times finer than the clock the frames follow. The playlist-time ticks, which build_axis() keeps in a multiple of the reference's time base (8 and 4 axis ticks per PTS tick at 24000/1001 and 60000/1001 fps on a 90 kHz clock, as WP08b's test of the stretches where a frame isn't a whole number of ticks asserts), then follow their segment's PTS, with s that multiple and num/den the frame duration in PTS ticks, so that they too grow with segments, as D-092 (a) intends. The stretches gain a member for s (Q52).
  - (b) WP08b's other encoding choices stay as built (Q53): where several steps and phases hold the same frames, the step that covers the most frames, the frame duration on a tie, the smallest phase, and 0/1 for a one-frame stretch; whole steps for the keys of an axis without a frame duration (an axis without seconds); and a variant without a playlist whose segment map isn't Variant's default is written as given, for the reader to refuse, rather than written null.
  - (c) WP09a's eight choices stay as built (Q54): `attribute --format json` writes a timeline document whose command is "attribute"; ranks are counted among all the master's video playlists, each URL at the highest BANDWIDTH of its video entries, equal BANDWIDTHs sharing a rank, RESOLUTION and CODECS from the entry with the highest BANDWIDTH, the first of equal ones; a segment with no paired frame after it ends one past its last paired frame, and one before a segment that isn't placed spans the gap to the next paired frame; the payload names of context_start, unpaired_frame, keyframe and corrupt_packet as built; attribute's margins are zero unless given, --auto takes its own W and N with T defaulting to 6, drops are numbered from 1 across the curves in turn, and without --curve every pair's curve is answered; arguments the document can't satisfy exit with status 2, and a lone --window or --min-points on timeline means no detection (exit status 0, a line on stderr); one warning per variant for undecoded SCTE-35 messages, per kind and input for frames after the last paired frame, and per segment not placed; options recorded under their config-file names with dashes, margins as "num/den", and --auto written `auto = on` in a config file.
- **Owner's words**, translated by the agent: (a) "Add a whole multiplier (Recommended)"; (b) "All as built (Recommended)"; (c) "All as built (Recommended)".
- **Alternatives**: (a) the playlist-time ticks written per segment as following the keys' PTS, the axis's own rule, with the formula as fallback; kept as WP08b built them, growing with frames at those rates; one value per frame for those ticks. (b), (c) each item asked on its own.
- **Rationale**: (a) A PTS rounded by one tick moves those ticks by s, while the floor term of D-092 (a)'s formula moves by 0 or 1 a frame, so no rational step alone follows them; the multiplier keeps them exact and self-contained, and all three kinds of values grow with segments. (b), (c) As the agent recommended.
- **Overtaken** in part (2026-11-11, by D-106 as WP09c builds it): the build decodes the playlists' SCTE-35 messages, so the one warning per variant for messages it doesn't decode is gone; the rest of this decision stands.
- **Who**: owner, adopting the agent's recommendation
- **Date**: 2026-11-05

### D-100 The timeline document's writer also tries a coarser clock and a sequence's own step; the tie and the reader's scales stay as built

- **Decision**: three answers on choices WP08b's review left to the owner (Q55 to Q57):
  - (a) Where PTS were rounded to a clock coarser than their time base (90 kHz PTS of a millisecond timestamp, as an FLV, RTMP or Matroska source remuxed into MPEG-TS without re-encoding gives), the writer also tries, for the keys and for the playlist-time ticks, a scale above 1 that divides every difference from a stretch's first value, with the frame duration in units of that many PTS ticks, so that such a reference too grows with segments (Q55).
  - (b) Where a sequence's frame rate isn't the axis's (an ad at another frame rate after its discontinuity, which design §4.2 expects), the writer also tries, after the axis's frame duration, the rational step the stretch's own first values give (Q56).
  - (c) Two choices stay as built (Q57): where the frame duration in the axis's ticks with scale 1 and the frame duration in PTS ticks with a scale above 1 hold the same frames (6006/1 with scale 1 or 3003/1 with scale 2 at 30000/1001 fps on a 90 kHz clock), the one tried first, with scale 1; and the reader takes any scale from 1 on both kinds of stretch, and scale 1 alone on frames without a PTS.
  - Only the writer changes for (a) and (b): the reader already takes such steps and scales, so documents stay at schema version 1 and every value stays exact.
- **Owner's words**, translated by the agent: (a) "The writer also tries a coarser clock (Recommended)"; (b) "Also try the sequence's own step (Recommended)"; (c) "All as built (Recommended)".
- **Alternatives**: (a), (b) as built, the document growing with frames for such sources, the limit stated in the format document. (c) Each item asked on its own: for the tie, 3003/1 with scale 2, D-099 (a) read literally; for the reader, scale 1 alone on key stretches, which a later writer giving keys a scale would need a new schema_version for.
- **Rationale**: (a), (b) WP08b's review found sources common in practice, PTS on a millisecond clock and ads at another frame rate, for which WP08b's writer starts a stretch every few frames; it measured both with probes that aren't committed, so their figures are left out. The reader already takes what makes them grow with segments, so no document becomes unreadable. (c) As the agent recommended.
- **Who**: owner, adopting the agent's recommendation
- **Date**: 2026-11-06

### D-101 A sequence at another frame rate on a coarser clock, and WP08c's other choices, stay as built

- **Decision**: two answers on what WP08c's review left to the owner (Q58, Q59):
  - (a) A sequence at another frame rate than the axis's whose PTS were rounded to a coarser clock, as an ad at 24000/1001, 30000/1001 or 60000/1001 fps on a millisecond clock, whose frame of 1001/24, 1001/30 or 1001/60 ms has a denominator above 8, follows none of D-100's steps over all its frames, so that its stretches grow with its frames: this stays as built, the limit stated in `docs/TIMELINE_FORMAT.md`, `src/TimelineDoc.h` and `src/TimelineDoc.cpp` (Q58).
  - (b) WP08c's other choices stay as built (Q59): D-100 (b)'s steps tried for every window of 2 to 8 values, in units of the factor the stretch's first differences share where they share one; that factor taken from the first 8 differences and refined where D-100 (a)'s step stops at a value it doesn't divide; the frame durations first, then the whole step, then D-100's steps, which are taken only where they hold more frames; no step of D-100's that is a whole number, and whole steps alone on an axis without a frame duration; a step of D-100's that can hold a value off every step with the frames around it, and the shortest window on a tie among D-100 (b)'s steps; and D-092 (b) as built: a curve read back placed at its pair's rank among the variants' numbers, a report whose pairs aren't in the plan's order or whose `pairs[].index` is beyond an int refused by the timeline build, and a curve reference that names no pair written null for the reader to refuse.
  - Nothing changes: documents stay at schema version 1, and every value comes back exactly.
- **Owner's words**, translated by the agent: "Q58: option 1; Q59: option 1".
- **Alternatives**: (a) D-100 (b) also trying longer windows, so that the steps of the common frame rates up to 60 fps on a millisecond or a 1/600 s clock, whose denominators go up to 100, are found, at up to that many steps per stretch. (b) Each item asked on its own.
- **Rationale**: (a) As the agent recommended: the case needs a coarser clock and an ad at another frame rate at once, the stretches grow with the ad's frames only, and the limit is stated; longer windows would have the writer try many more steps for every stretch to cover it. WP08c's review measured the case with a probe that isn't committed, so its figures are left out. (b) As the agent recommended: none of them changes a value read back.
- **Who**: owner, adopting the agent's recommendation
- **Date**: 2026-11-06

### D-102 A missing break marker is graded as a misplaced one of its kind

- **Decision**: take a rendition that marks the other breaks with a tag but not this one, where its timeline reaches the break. It gets the grade of a misplaced marker of the same kind.
  - A missing tag asked for with `--marker-tag` (a packager's own) is an error, as one a segment off is.
  - A missing `EXT-X-DATERANGE` is a warning, as a `START-DATE` off a segment boundary is.
  - Both were warnings under D-096. A stream with a missing tag now makes `mirage_hlscheck` exit with status 1.
- **Owner's words**, translated by the agent: "Grade it as a misplaced one of its kind (Recommended)".
- **Alternatives**:
  - always an error, a missing `EXT-X-DATERANGE` included;
  - a warning by default, raised by an option (`--missing-marker error` and a chip in the tab);
  - a warning, as before.
- **Rationale**: a player that splits a rendition from the others at that rendition's own tag has no break there at all. That is at least as bad as a break one segment out. The owner reported the case on 2026-11-06, from an encrypted package with about 110 audio renditions (`plan/hls_markers_usability.md`, section 4).
- **Who**: owner, adopting the agent's recommendation
- **Date**: 2026-11-06

### D-103 Phase 3's second round of questions: the agent's recommendations adopted

- **Decision**: the owner adopts the agent's recommendation on each of round 2's questions in `docs/PHASE3_DECISIONS_PENDING.md`: its nine, Q10 to Q12, Q14 to Q16, Q21, Q41 and Q44 with each of Q44's seven items, and Q47, which building round 1 added to the round. D-104 to D-107 record each decision. Q10 and Q41 are marked D-007: Q10 (a) includes the owner's approval to compile NetworkLogger into `mirage_vmaf` unchanged, installed for the session fetch only, which changes neither the scorer nor the render and decode paths; Q41 (a) changes no code.
- **Owner's words**, translated by the agent: "Do them all as recommended", after the agent had listed the ten questions with their options and its recommendations.
- **Not covered, still open**: round 3's 8 questions; the 14 differences from the work order to report; the confirmation of P-081, P-082 and P-084, and the design's process choices, recorded as their packages start.
- **Alternatives**: deciding each question separately.
- **Who**: owner
- **Date**: 2026-11-06

### D-104 A scripted session's per-segment HTTP timing: its files fetched after scoring, timed by NetworkLogger

- **Decision**:
  - (a) The timeline build fetches a scripted session's files after scoring, in play order: the master; each played variant's media playlist once, the first time a span plays it (Q44 (g)); and each span's segments. It fetches one file at a time, each request starting once the file before it has been read, unpaced (Q44 (f)), and tries each file once, a failure being recorded as a failed request (Q44 (c)). NetworkLogger, compiled into `mirage_vmaf` unchanged and installed for the fetch only, times each file: its status, request sent, first byte, end and bytes (Q10 (a)). A fetch that is redirected is one event per fetched file, its times from the first request's start to the last one's end, its status the last one's, the chain in its payload (Q44 (d)).
  - (b) The component keeps the code's name, NetworkLogger, and the difference from the work order's name is reported, as `eval/phase3-survey/design.md` §11, item 1 has it (Q41 (a)).
- **Owner's words**: D-103's.
- **Alternatives**: (a) the same fetch timed by avio alone; the times declared in the plan; no timing for scripted sessions; the fetch plus a recorder of what the scoring reads saw, paced by scoring (Q10). Retries as the scorer's demuxer makes them, or an option for them; one event per request of a redirect chain; a fetch paced to the plan's media time, or one with a buffer like a player's; a playlist fetched at the start of every span that plays it (Q44 (c), (d), (f), (g)). (b) The component renamed throughout, or a wrapper named after the work order (Q41).
- **Rationale**: as the agent recommended: the fetch uses the component the work order names and gives every field it lists, and a test can make one segment slow with a delayed local server; it records what one sequential client got, as quick as its server allows, its events marked as the fetch's; a player waits for a whole redirect chain; a VOD playlist doesn't change during a session; the component exists and is tested under its name, and the work order's rule is to report a difference.
- **Who**: owner, adopting the agent's recommendation (D-103)
- **Date**: 2026-11-06

### D-105 The session plan: versioned JSON of segment ranges, its spans on the reference's frames, the reference's spans unscored

- **Decision**:
  - (a) A scripted session's plan is a file of its own, recorded by path and SHA-256: versioned JSON that lists its spans in play order as `{entry, first_seq, last_seq}`, a master entry with the first and last media sequence numbers it plays (Q11 (a)). Each span starts where the one before it ended on the reference's frames, and a plan whose spans leave a gap or overlap is refused, naming the frames (Q44 (a)).
  - (b) In top-rung mode, where a session's plan plays the top rung, which is the reference and has no score, the session's curve has no points and no detection, and the document marks the span `scored: false` (Q12 (a)).
  - (c) A session's requests sit on the media axis: a segment request on its segment's media span, a playlist request at the first frame of the first span that plays its variant, and the master's at the session's first frame (Q44 (b)).
- **Owner's words**: D-103's.
- **Alternatives**: (a) versioned JSON with spans in seconds on the axis; text lines; the player's `--qa-switch` syntax (Q11). Gaps and overlaps allowed and shown (Q44 (a)). (b) The top rung taken as 100; sessions in mezzanine mode only; the top rung scored against itself once (Q12). (c) Playlist and master requests without a media position (Q44 (b)).
- **Rationale**: as the agent recommended: segment ranges are exact for HLS and give the fetch list directly, and JSON reuses the reader Phase 3 has; in a scripted plan a gap or an overlap is a mistake; an unscored span claims nothing that wasn't measured and needs no change to §2; a request off the axis could never be listed.
- **Who**: owner, adopting the agent's recommendation (D-103)
- **Date**: 2026-11-06

### D-106 Decoded SCTE-35 messages: placed by their tag's position, the break types counted, a bad CRC kept and marked

- **Decision**:
  - (a) A cue that carries an SCTE-35 message is placed by its tag's position, at the segment the tag precedes; a splice time its message gives becomes a `splice_point` event of its own, placed on the carrying variant's own frames; every anchor is recorded, with a warning where one falls outside the tag's segment (Q14 (a)).
  - (b) A splice_insert is a cue-out or a cue-in by its out_of_network_indicator, and a time_signal is one with the segmentation types of breaks, advertisements, placement opportunities and ad blocks, 0x22 to 0x23, 0x30 to 0x37 and 0x44 to 0x47 of SCTE 35 2023r1's Table 23; every other message is a `message` event and a cancellation a `cancel` event, and `--cue-types` sets the types (Q15 (a)).
  - (c) A message whose CRC_32 fails is kept, marked `crc_valid: false`, with a warning; `--bad-crc drop` drops such messages (Q16 (a)).
  - (d) A message in the same segment as an `EXT-X-CUE-OUT` is that cue's message: the two make one `cue_out` event, the decoded message in its payload (Q44 (e)).
  - (e) Of an `EXT-X-DATERANGE` that is malformed, each `SCTE35-*` attribute that is itself a well-formed hexadecimal sequence is handed on to the decoder, with a warning (Q47, option 2).
- **Owner's words**: D-103's.
- **Alternatives**: (a) the splice time where the message has one; START-DATE through PROGRAM-DATE-TIME for a DATERANGE; a configurable precedence (Q14). (b) splice_insert only; MediaPackage v1's default set; every Start/End pair of Table 23 (Q15). (c) Such messages dropped, or kept silently (Q16). (d) Each its own cue (Q44 (e)). (e) Strict, a malformed DATERANGE handing on no message and one without `ID` or `START-DATE` malformed too; or as WP04 built it (Q47).
- **Rationale**: as the agent recommended: position is where stitched media changes segment and every form of cue has one, while a frame-accurate time stays visible as its own event; the types cover the break hierarchy the standard defines, and every other message stays on the timeline, so that a program or chapter boundary can still be attributed; vendors and the RFCs publish messages whose CRC fails, and an event the attribution leaves out can't explain a drop; a message and an `EXT-X-CUE-OUT` in one segment are one signal written twice, where two cue-outs would claim two breaks; the messages are what D-070 asks Phase 3 to read, and a vendor's malformed date says nothing about its message.
- **Who**: owner, adopting the agent's recommendation (D-103)
- **Date**: 2026-11-06

### D-107 SCTE-35 test vectors: only the sections the tests build, until the owner settles the licences

- **Decision**: Phase 3's tests commit only SCTE-35 sections that they build from field values, with their CRC; the decoder is checked against the published messages during development, outside the repository (Q21 (a)). This holds until the owner settles the published messages' licences, as D-008's question waits for the owner.
- **Owner's words**: D-103's.
- **Alternatives**: also scte35-go's own test cases, under Apache-2.0 and without its copies of SCTE's samples, and futzu/threefive's examples, under MIT; also the standard's samples and the RFCs' examples; also vendors' documentation examples (Q21).
- **Rationale**: as the agent recommended: it needs no licence judgement, and the decoder is still checked during development against the published messages that decode with a valid CRC.
- **Who**: owner, adopting the agent's recommendation (D-103)
- **Date**: 2026-11-06

### D-108 A session's fetch of local files refused, no switch where the entry doesn't change, the session's other choices as built

- **Decision**: three answers on what WP00b, WP07 and WP07's review left to the owner (Q60 to Q62):
  - (a) A session's fetch whose files aren't http or https URLs, with no `--fetch-base`, is refused: `timeline` exits with status 2, the message naming `--fetch-base` and `--fetch off` (Q60, option 2).
  - (b) Where two consecutive spans of a plan name the same entry, no variant_switch is placed at their boundary; two entries that name one playlist still switch, the master's entry being what changes (Q61, option 2).
  - (c) The session's other choices stay as built (Q62): a session whose files weren't fetched has no UTC anchor, its document writing `sessions[].wallclock_anchor_utc` null; the anchor's text is RFC 3339 UTC to the microsecond, with the zone `Z`; a plan span through a segment the timeline doesn't have refuses the whole plan, naming the span and the segment; the plan file's layout, every member required and any other refused; round 2's payloads, until WP09b's schema fixes them; and `--fetch-base` taking each URL's path after the master's directory, a URL outside it refusing the whole fetch.
- **Owner's words**, translated by the agent: "Do them all", in answer to the agent's three open items: the pull request of the marker card's fix, PR #11, and Q60 to Q67, which it had asked on 2026-11-09 with their options and its recommendations and listed again with its recommendations on 2026-11-10. The agent took the answer as adopting each recommendation, said so in its reply, and asked the owner to say at once if it was not meant so.
- **Alternatives**: (a) as built, the format document saying that a local file's duration is its open's; the session skipped, with a warning; the fetch timing a local file's read itself (Q60). (b) As built; such plans refused (Q61). (c) Each item asked on its own.
- **Rationale**: as the agent recommended: (a) the network events then come from network requests alone, NetworkLogger's row of a local file ending at its open, and an argument the fetch can't honour is refused, as D-099 (c) refuses arguments the document can't satisfy; a fetch that timed local reads itself would put rows NetworkLogger didn't time beside those it did. (b) An event that changes nothing can't explain a drop, and a plan may well split one entry's segments into spans.
- **Who**: owner, adopting the agent's recommendation
- **Date**: 2026-11-10

### D-109 Decoded messages: one cue_out per signal, a tag's OUT and IN one break, a CONT's repeat no splice point, durations in ticks, WP05's other choices as built

- **Decision**: five answers on what WP05 and its review left to the owner (Q63 to Q67):
  - (a) The cue-out messages of one variant and one segment that share their section's bytes, their splice_event_id or their segmentation_event_id make one cue_out, and one splice_point per splice time; the others' records go into its payload (Q63, option 2).
  - (b) An SCTE35-IN in the `EXT-X-DATERANGE` of its SCTE35-OUT makes no cue_in of its own: its record goes into the cue_out, and the break ends at the tag's DURATION or END-DATE, by D-076 (Q64, option 2).
  - (c) A message that an `EXT-X-CUE-OUT-CONT` carries makes no splice_point and no anchor warning; it is still decoded into that tag's payload (Q65, option 2).
  - (d) Beside each break_duration and segmentation_duration of a payload, a member `<name>_ticks` gives its 90 kHz ticks as a whole number, which `pair_breaks()` reads before the seconds; the seconds stay as they are (Q66, option 2).
  - (e) WP05's other choices stay as built (Q67): the levels of SCTE 35's hierarchy of advertising segments count alike, so that a Break that declares a duration makes an ad_break around those of the levels below it, and one that declares none makes no ad_break, with a warning; of several segmentation descriptors of a cue's role, the first that gives a duration declares it; base64 only with its padding, and a value that starts with 0x or 0X read as hex; a section whose table_id isn't 0xFC or whose protocol_version isn't 0 left undecoded, and a message that doesn't decode a warning only; a time_signal with an End and a Start type a cue_in, then a cue_out, at one frame, and a cue_in that joins an `EXT-X-CUE-OUT` taking that cue's line where its own is later or null; only cue-out messages merged into a plain cue of their segment; a splice time before its sequence's first frame outside the sequence, and a media PTS with no segment searched only where the playlist has one sequence; none of a malformed `EXT-X-DATERANGE`'s other attributes read beside its well-formed SCTE35-* ones, and an SCTE35-IN's in point taken from its own tag alone; whether each type of SCTE 35's Table 23 starts or ends a break taken from the type's name; and the payloads' layout and member names (`src/Scte35Events.h`).
  - The first of (e)'s choices is an exception to D-087, which says that no ad_break spans another: a Break that declares a duration spans the ad_breaks of the levels below it (D-087's dated line).
- **Owner's words**: D-108's.
- **Alternatives**: (a) as built, each cue-out message a cue_out of its own; one cue_out per segment, whatever its messages (Q63). (b) As built, the tag's cue_out and cue_in at one frame making an ad_break of no frames; its cue_in placed at its END-DATE, or START-DATE plus DURATION, through the playlist's `EXT-X-PROGRAM-DATE-TIME` (Q64). (c) As built; one splice_point per variant, splice time and event id, whatever carries it (Q65). (d) As built, the limit stated in the format document; `pair_breaks()` reading the seconds back as the nearest whole number of 90 kHz ticks (Q66). (e) Each item asked on its own; for its first, time_signal cues paired by segmentation_event_id within their level, or cues from the outermost level present alone (Q67).
- **Rationale**: as the agent recommended: (a) it is D-106 (d)'s reason, one signal written twice, where two cue-outs would claim two breaks; one cue_out per segment would also merge two signals that only share a segment. (b) The tag declares its break's duration, which D-076 then uses; placing the cue_in by its date is what D-106 (a) chose not to do. (c) A CONT's message repeats its break's, whose splice time the break's own message already places, and a repeat's splice time lies before its tag's segment by its nature, so the warning tells nothing. (d) Every value stays exact, and D-076's order holds for every duration; reading the seconds back would guess the clock from a number. (e) The alternatives for the first item would pair otherwise than D-087's rule does, or need a rule for which level is outermost where breaks differ.
- **Who**: owner, adopting the agent's recommendation
- **Date**: 2026-11-10

### D-110 Decoded messages after WP05b: a break held only where its tag declares its end, a tag's other out and in messages folded, a break of no frames kept with a warning, a folded cue-in's anchors unchecked, one event per signal, WP05b's other choices as built

- **Decision**: six answers on what WP05b and its review left to the owner (Q68 to Q73):
  - (a) The cue_out that takes an `EXT-X-DATERANGE`'s SCTE35-OUT holds the tag's cue-in message, its break ending at its declared duration and no later cue_in ending it (D-109 (b)), only where the tag itself declares DURATION or END-DATE and no plain `EXT-X-CUE-OUT` takes its messages; otherwise the cue-in message's record still goes into the cue_out, which pairs as D-076 has it, the next cue_in ending it (Q68, option 2).
  - (b) A cue-in message of an `EXT-X-DATERANGE` goes into the cue_out of a cue-out message of the same tag, whichever of SCTE35-OUT, SCTE35-IN and SCTE35-CMD carries each, as D-109 (b) folds an SCTE35-IN, with (a) for the tag's duration (Q69, option 2).
  - (c) An ad_break of no frames is kept, with a warning that it has no frames (Q70, option 3).
  - (d) The anchors of a folded cue-in message, its in point and its splice times, are recorded and not checked against the tag's segment, with no warning, as D-109 (c) has a CUE-OUT-CONT's message; its splice times still make splice_points (Q71, option 2).
  - (e) One event per signal there too: where a plain `EXT-X-CUE-OUT` takes the messages of a signal, one splice_point per splice time of the signal; and the cue-in messages of one variant and one segment that share their section's bytes, their splice_event_id or their segmentation_event_id make one cue_in, the others' records in its payload (Q72, option 2).
  - (f) WP05b's other choices stay as built (Q73): of D-109 (a)'s three ways, the segmentation_event_id is that of a descriptor that makes each message a cue-out, of a Start type of the cue types and not cancelled; a signal's cue_out is its first message's, taking the durations it has null from the others; its cue_in is the first of its messages' that ends a break, at the cue_out's line where its own is later; an SCTE35-IN whose tag's SCTE35-OUT makes no cue_out, or whose own classes aren't cue_in alone, is a cue_in of its own; a held break's ad_break has the tag's line as its cue_in_line and the duration's name as its end, its cue_out a member `held_cue_in_line`; a CUE-OUT-CONT's message keeps its anchors; `pair_breaks()` reads a `<name>_ticks` member beside every duration of `kDurationNames`, a whole number from 0, passing over any other value for the seconds; and a cue of its own writes the ticks members null beside a null duration, which an ad_break keeps beside the seconds in its `durations`.
- **Owner's words**, translated by the agent: "Just do it all as recommended", in answer to Q68 to Q74, which the agent had asked with their options and its recommendations, and to the three ways to finish sooner it had proposed (D-112). The agent took the answer as adopting each recommendation and each of the three, said so in its reply, and asked the owner to say at once if it was not meant so.
- **Alternatives**: (a) as built; only the case of a tag that declares no duration changed (Q68). (b) As built, an ad_break of no frames; kept, with a warning (Q69). (c) As built; no ad_break, with a warning; a cue_in at its cue_out's frame ending nothing (Q70). (d) As built; checked against the segment where the break ends (Q71). (e) As built; only the splice_points changed (Q72). (f) Each item asked on its own (Q73).
- **Rationale**: as the agent recommended: (a) D-109 (b) answered for a tag that declares its break's duration; where it declares none, or where a plain `EXT-X-CUE-OUT` marks the break, D-076's cue-in is still where the media changes back, and no break that was made before is lost. (b) It is D-109 (b)'s case, one tag declaring one break; which attribute carries each message doesn't change what the tag declares. (c) The playlist does say that a break starts and ends there, and the warning says why a drop that starts at that frame doesn't list it (D-078); leaving the break out would hide one the playlist declares, and letting such a cue_in end nothing would make one it doesn't. (d) The anchor lies outside the tag's segment by its nature, so the warning tells nothing. (e) It is D-109 (a)'s reason, one signal written twice, where two events would claim two.
- **Who**: owner, adopting the agent's recommendation
- **Date**: 2026-11-11

### D-111 WP09b's choices as built

- **Decision**: WP09b's choices stay as built (Q74, option 1): (a) a session's id, `sessions[].id` and the `<id>` of `--curve session:<id>`, is its place among the document's sessions as text, `"0"`; (b) `detection.session_rules` is an object of five named rules, written exactly where detection ran on a session's curve and null otherwise; (c) exit status 2 for a plan that can't be read, isn't a plan or doesn't fit the ladder, and for a fetch under `--fetch-base` whose URL lies outside the master's directory; (d) `--fetch-base` takes an http or https URL only, and is refused with `--fetch off`; (e) the options record has the session's three options only where `--session` is given; (f) with a session, detection runs on every pair's curve, then the session's; (g) `attribute` without `--curve` answers every curve, each pair's, then the session's, `--drop K` counting their drops in that order; (h) a build stopped by SIGINT or SIGTERM exits with status 1 and writes no document; (i) the reader refuses a plan without a session and a session without a plan, more than one session, a span that doesn't fit the variants or the axis or fails D-105 (a)'s contiguity or (b)'s scored flag, an anchor in another form, a network event without a wall clock, a wall clock in a session without an anchor, and an offline event that names a session; (j) the text answer for a session, in the form of design §6.4's prototype.
- **Owner's words**: D-110's.
- **Alternatives**: each item asked on its own; for (h), exit status 1 with a document of what was fetched before the stop, as `mirage_vmaf --ladder` writes a report of its complete pairs (D-047), or 128 plus the signal.
- **Rationale**: as the agent recommended: each records only what the inputs show or follows a decided rule, D-108 (a)'s for the refusals with status 2 and D-092 (d)'s for the reader; for (h), a document of what was fetched before the stop would hold a session whose requests the attribution can't rely on.
- **Who**: owner, adopting the agent's recommendation
- **Date**: 2026-11-11

### D-112 Finishing sooner: round 3's questions asked now, WP16 and WP17 left out, Phase 4's survey begun beside round 3

- **Decision**: three ways to finish the work order sooner, which the agent proposed when the owner asked how long it would still take:
  - (a) Round 3's questions are asked now, before round 2's last packages are merged, so that round 3's packages can start when round 2 ends (`eval/phase3-survey/design.md` §12 starts a round's packages once all of its questions are answered).
  - (b) Round 3's conditional and later packages, WP16 and WP17, are left out of Phase 3. This answers Q09 with (c), decode errors not in Phase 3 and a difference to report, the option the agent's recommendation names where the owner neither rules on (a) nor approves its plan, and Q13 with (a), the player's own session log not in Phase 3, as the agent recommends.
  - (c) Phase 4's survey and its plan under D-007 begin now, beside round 3, reading the code only; nothing of Phase 4 is built before the owner has answered its questions and approved its plan (D-007).
- **Owner's words**: D-110's.
- **Alternatives**: round 3's questions asked when round 2 ends; WP16 and WP17 built where the answers to Q09 and Q13 call for them; Phase 4 surveyed after Phase 3, in the work order's order of phases.
- **Rationale**: the waits for the owner's answers have been the longest between rounds; neither WP16 nor WP17 is on the path of §3.2's two tests or of the composite example; and a survey reads code and changes nothing, so it can run beside the packages that build.
- **Who**: owner, adopting the agent's proposal
- **Date**: 2026-11-11

### D-113 Round 2's last answers: `--cue-types` and `--bad-crc` recorded wherever a playlist carries a message, blanks after `--cue-types`' commas, a held break whose duration can't be placed ended at its cue_in, the rest as built

- **Decision**: eight answers on what WP09c, WP11b, WP05c and WP09d and their reviews left to the owner (Q75 to Q82):
  - (a) The options record names `cue-types` and `bad-crc`, their defaults included, wherever a playlist of the ladder carries an SCTE-35 message; a document whose playlists carry none keeps its bytes (Q75, option 2).
  - (b) `--cue-types` takes blanks after its commas, on the command line and in a config file, and the options record keeps its canonical form without them (Q76, option 2).
  - (c) WP09c's other choices stay as built (Q77): the options record writes `cue-types` as canonical ranges, ascending, in upper-case hex after `0x`, each run of consecutive types one range, and `bad-crc` as `keep` or `drop`; attribute's text gives a line of its own to each splice_point, message and cancel, a decoded cue's line naming its own tag's line and form and the cue_out it joins, and a line is marked where a message's CRC_32 fails, a cue's line also where a message it holds fails; of a plain cue and a decoded one that share a frame, an end, a source, a type and a variant, the plain one is numbered first; the decoded messages' warnings come after the variants' and the pairs' and before the pairing's; and an option wider than the help's option column has its help on the next line.
  - (d) Under `--fetch-base`, a URL with dot segments is fetched at its resolved path, a refusal's message giving the URL resolved beside the URL where the two differ (Q78, option 1, as built).
  - (e) A folded cue-in message's splice time that lies outside its tag's discontinuity sequence makes no splice_point, and design §5.1's warning says that the splice_point is left out (Q79, option 1, as built).
  - (f) `pair_breaks()` ends a held break whose declared duration it can't place, a duration with no exact AVRational or an end for which the axis gives no frame, at the cue_in it is given, as D-076 has it, so that the break isn't lost (Q80, option 3).
  - (g) WP05c's other choices stay as built (Q81): a tag declares DURATION or END-DATE where the decoder reads it as a finite duration from 0; a cue_out that carries `held_cue_in_line` with no declared duration holds nothing and pairs as any cue_out; a tag with two cue-out messages that aren't one signal gives its cue-in messages to the cue_out of its first cue-out message; a folded cue-in message's anchors are computed and recorded as a CUE-OUT-CONT's message's are; a cue-in signal makes one splice_point per splice time; a signal's cue_in holds the first message's record and the other cue-in messages' records in `messages`, none of their durations; and a cue-in message that shares bytes or ids with one that its own tag's cue_out takes is still a cue_in of its own.
  - (h) `--fetch` and `--fetch-base` given without `--session`, on the command line or in a config file, are refused with exit status 2 (Q82, option 1, as built).
- **Owner's words**, translated by the agent: "All as recommended", in answer to Q75 to Q82, round 3's Q36 to Q40 and Q42 and Phase 4's P4-Q1 to P4-Q24, which the agent had asked with their options and its recommendations, having said that such an answer would also count as the approval under D-007 that the D-007 questions among them ask for, and to the agent's offer to update PR #10's description. The agent took the answer as adopting each recommendation, said so in its reply, and asked the owner to say at once if it was not meant so.
- **Alternatives**: (a) as built, each only where it is given; both where either is given; both always (Q75). (b) As built; decimal ids too; a word for the empty set (Q76). (c) Each item asked on its own (Q77). (d) The URL's text after the directory, for the server to resolve; every URL with dot segments refused under `--fetch-base` (Q78). (e) No warning; the time placed in the discontinuity sequence where the break ends (Q79). (f) As built, no ad_break and the break lost, with a warning; such a tag not held, the decoder taking as declared only a duration that `pair_breaks()` can end a break at (Q80). (g) Each item asked on its own (Q81). (h) Accepted and ignored, with a warning (Q82).
- **Rationale**: as the agent recommended: (a) every document then names each setting that shaped its events, and the documents the two options didn't shape keep their bytes. (b) The design's own spelling of the default is then accepted, and the record stays canonical. (d) Every URL that passes D-108 (c)'s check is then fetched at the path of the file the report names. (e) An event the timeline leaves out is said to be left out, and placing the time in another sequence would need the break's end before its messages are read. (f) It is D-110 (a)'s reason, the cue-in still being where the media changes back where the tag's duration can't be used, and it covers both causes in one place. (h) An option that can't act is an argument error, as D-099 (c) refuses arguments the document can't satisfy and D-111 (d) refuses `--fetch-base` with `--fetch off`. (c), (g): each records only what the inputs show or follows a decided rule.
- **Overtaken in part** (2026-11-13, D-120 (b), (c)): a playlist carries a message for (a) only where the build decodes at least one; (b)'s blanks are spaces and tabs, any number of them, after a comma only.
- **Who**: owner, adopting the agent's recommendation
- **Date**: 2026-11-12

### D-114 Round 3: the panel's plan approved under D-007, docked above the control stack; a click in an ad no seek reaches offers the segment before it; L toggles the panel; the document its only setting; a click outside a drop queries its segment; the tag ruler retired with the panel; the differences acknowledged as stated

- **Decision**: round 3's six remaining answers (Q36 to Q40 and Q42):
  - (a) `eval/phase3-survey/design.md` §10 is approved as the written plan that D-007 asks for §3.3's panel, an ImGui panel that reads a timeline document and its ladder report, its loading and math in ImGui-free files tested in ctest. The panel is docked above the control stack, full width beside the seek bar and lowest in the bottom stack, and it is built after the headless packages (Q36, option (a)). This is the owner's approval under D-007.
  - (b) A click on a low point inside an ad whose timestamps restart, which no seek reaches, says that the frame isn't reachable by a seek and offers a seek to the start of the segment before the discontinuity, from which playing reaches the frame; nothing of the render or decode path changes, and the difference from §3.3 is reported (Q37, option (a), for Phase 3).
  - (c) L toggles the timeline panel (Q38, option (a)), the key the agent suggested if one was wanted, the owner naming no other.
  - (d) The panel's only setting is the document to load, `--timeline <document>` and a prefs.txt line, prefs.txt counting as the player's config file, so that the panel shows the document's drops and never disagrees with the CLI (Q39 (a), item 1); a click outside a detected drop queries the clicked frame's segment of the clicked curve's variant, the frame alone where the variant has no segment map (Q39 (b), item 2).
  - (e) The player's GL tag ruler and ManifestParser's cue defects are left as they are and reported now; the ruler is retired for the panel's playlist lane with the UI package, which changes `src/DebugHUD.{h,cpp}` (Q40, (a) now and (c) with WP13).
  - (f) The differences from the work order that no option of Phase 3 removes are acknowledged as stated, in `docs/PHASE3_DECISIONS_PENDING.md` and in Phase 3's PR, with no document rewritten to fit them; the factual error of `docs/VMAF_GAP_REPORT.md:230-231` stays reported and unedited (Q42, option (a)).
- **Owner's words**: D-113's.
- **Alternatives**: (a) the panel as a tab of the network sidebar, or as a floating window; not in Phase 3, §3.3 reported as deferred (Q36). (b) Play to the frame, then pause, a new kind of request in the render loop; another way to position the hls demuxer, a change of `src/Demuxer.cpp`; each with a written plan of its own under D-007 (Q37). (c) E; no key, the View menu, the overlays popover and `--ui-overlays` only (Q38). (d) A D-030-style `--config` for the player; the panel detecting again with settings of its own; the clicked frame alone, [f, f + 1); a window of ±K frames around it (Q39). (e) ManifestParser fixed, which changes a tested behaviour and the player's display (Q40). (f) Acknowledged, and the gap report corrected with a dated line by WP15b; some differences reopened (Q42).
- **Rationale**: as the agent recommended: (a) a timeline belongs beside the seek bar it shares a clock with (`eval/phase3-survey/ui.md` §2.6), and the headless packages carry the paper's claim first. (b) It touches no render or decode path; the other two can follow with their own plan. (c) L reads as line, the timeline. (d) It adds the least new mechanism, the panel and the CLI can't disagree, and a segment is the unit in which playlist, SCTE-35 and network events occur, which needs no setting. (e) The headless work doesn't need them, and the panel's lane replaces the ruler without editing a tested parser. (f) Each follows from decided items or facts of the code, and reporting them is the work order's rule; correcting a Phase 0 document is a separate call.
- **Overtaken in part** (2026-11-17, D-124 (b)): E toggles the timeline panel, not L, which `main`'s engineer tools bound to the loudness meters (D-083) after Q38's list of free letters was made.
- **Who**: owner, adopting the agent's recommendation; for (a), the owner's approval under D-007
- **Date**: 2026-11-12

D-115 to D-119 are on a branch not yet merged; whoever merges later puts the entries in number order.

### D-120 fMP4 segments acknowledged as stated; a playlist carries a message for D-113 (a) only where one decodes; `--cue-types`' blanks as built

- **Decision**: the owner's answers to the three questions that building WP15b and WP09e raised (Q83 to Q85):
  - (a) An fMP4 playlist's variant, which the demux pass refuses a segment map, is acknowledged as stated: it is reported as built, in the differences' item 15 and in Phase 3's PR, as D-114 (f) has the others; if D-011's ladders, once chosen, are fMP4, the agent asks again about a package that maps `EXT-X-MAP` (Q83, option (a)).
  - (b) For D-113 (a), a playlist carries an SCTE-35 message only where the build decodes at least one, whatever `--bad-crc` then does with it: an empty tag, or text that isn't base64, carries none (Q84, option 2). A follow-up of WP09e's puts it in.
  - (c) `--cue-types` takes spaces and tabs after a comma, any number of them, and refuses a blank anywhere else with its item, as WP09e built it (Q85, option 1).
- **Owner's words**, translated by the agent, the answer's part on the questions: "I think going with all the recommendations is fine", in answer to Q83 to Q85 and to Phase 4's P4-Q25 and P4-Q26 (D-119, on `vmaf/phase-4`), which the agent had asked with their options and its recommendations. The agent took the answer as adopting each recommendation, said so in its reply, and asked the owner to say at once if it was not meant so.
- **Alternatives**: (a) a follow-up package that maps `EXT-X-MAP` by counting the initialization section's bytes into the segment they come before (Q83). (b) As built, every message a tag hands on; only a message that makes an event (Q84). (c) Spaces alone; exactly one blank after a comma (Q85).
- **Rationale**: as the agent recommended: (a) none of Phase 3's inputs has an `EXT-X-MAP`, and the panel's packages come first. (b) The two options act only on messages that decode, `--cue-types` on their types and `--bad-crc` on their CRC, so these are the documents they shape, and it still names them where `--bad-crc drop` drops every message. (c) The blanks are those the code's other readers take, and design §7's spelling is accepted.
- **Who**: owner, adopting the agent's recommendation
- **Date**: 2026-11-13

### D-121 The panel's loading, clicks, seeks and axis: a relative report path from the current directory, else the document's; a click's margins the document's; a segment's last frames offered its start; a variant's playlist opened alone matched by its path among equal bytes; an axis without seconds in frames

- **Decision**: the owner's answers to the five questions that building WP12 raised (Q86 to Q90; `docs/PHASE3_DECISIONS_PENDING.md`):
  - (a) A timeline document's relative ladder report path is read from the current directory where the file is there, else from the document's directory (Q86, option (c)). A follow-up of WP12's, WP12b, puts it in.
  - (b) A click outside a detected drop queries its segment with the margins the document's attributions were made with, as WP12 built it (Q87, option (a)).
  - (c) A segment's last frames, which a seek to their PTS doesn't show (the last on the tests' MPEG-2 segments, the last two on D-069's libx264 ladders), are offered their segment's start, as D-114 (b) has it for an ad's frames, as WP12 built it; the differences' item 14 names them too (Q88, option (a)).
  - (d) A variant's media playlist opened alone is matched by its address, else by its playlist's SHA-256, preferring among the variants whose playlists have those bytes the one whose URL ends with the same path (Q89, option (b)). WP12b puts it in.
  - (e) A document's axis without seconds is placed in reference frames, the panel labelling frame numbers, as WP12 built it (Q90, option (a)).
- **Owner's words**, translated by the agent: "All as recommended", in answer to Q86 to Q90 and to Phase 4's P4-Q27 to P4-Q32, which the agent had asked with their options and its recommendations.
- **Alternatives**: (a) the current directory alone; the document's directory alone (Q86). (b) No margins, Q29's default (Q87). (c) Sought by their PTS anyway; the panel only saying why (Q88). (d) As built, the first variant with those bytes; not matched, the document then counted as another stream's (Q89). (e) No plot (Q90).
- **Rationale**: as the agent recommended: (a) attribute's rule is kept where the current directory holds the file, and the report is found beside its document where the player was started elsewhere. (b) The panel's answers agree with the drops it shows from the same document. (c) The user still reaches the frame, and the panel never shows a frame other than the one clicked. (d) The match is kept where the bytes say the playlist is the ladder's, and the rung the path names is taken where the bytes can't tell. (e) The curves, the events and the drops are still shown, each where it belongs.
- **Who**: owner, adopting the agent's recommendation
- **Date**: 2026-11-16

D-122 and D-123 are on a branch not yet merged; whoever merges later puts the entries in number order.

### D-124 The panel's last questions: a session's span that isn't scored outside the data; E for the panel; no playhead where its sequence isn't known; the switch's reposition reported; a rung's playlist by its absolute path; `attribute`'s report found as the panel finds it; the rest as built

- **Decision**: the owner's answers to the seven questions that building WP12's fix, WP12b and WP13 raised (Q91 to Q97; `docs/PHASE3_DECISIONS_PENDING.md`, "Questions raised by the implementation"), each as the agent recommended:
  - (a) A session's span that isn't scored, in top-rung mode a span that plays the reference (D-105 (b)), is outside the data on the panel: no curve is drawn over it and no point is picked in it, the view taking the session's spans that aren't scored from the document, where WP12's view had the point before the span stand for its frames (Q91, option (b)). A follow-up, WP12c, puts it in.
  - (b) E toggles the timeline panel, as built, L staying the loudness meters' (D-083), so that no key the player has changes (Q92, option (a)).
  - (c) Where the PTS on screen lies in more than one discontinuity sequence and nothing has told the panel which since it first saw the player's frames, the panel draws no playhead and says why, until a seek, a switch or a jump of the PTS tells it, or the PTS on screen lies in one sequence only (Q93, option (c)). A follow-up, WP13b, puts it in, with a case of the panel's scripted QA that opens it inside such an ad.
  - (d) `--timeline` opens the panel, as `--ui-net` opens the network sidebar, and a document from prefs.txt doesn't, as built (Q94, option (a)).
  - (e) A variant switch inside an ad whose timestamps restart at the main content's origin, after which the player plays the main content again from where the switch's seek lands, is reported in Phase 3's PR, beside the differences' item 14 and Q40's defects, the Demuxer unchanged (Q95, option (a)).
  - (f) WP13's other choices, as built (Q96, 1): a click picks within 4 px of a curve and a marker is hovered within 5 px, markers closer than 6 px drawn as one, with their count; prefs.txt's `timeline=` line written only by the panel's Open..., `--timeline` replacing it for the run without writing it; the lanes showing the reference's events, those of no variant, each shown curve's variant's, the variant on screen's and a shown session's own; the score axis VMAF's 0 to 100, fixed; `--timeline-report`'s seconds counted from the launch, as `--align-report`'s are; a click picking once ImGui's double-click time has passed without a second click; and the panel's height not kept.
  - (g) The readings of D-121 (a) and (d), and `attribute`'s report path (Q97): 1, the directory that holds the report is one with anything at the path, as built (option (a)); 2, a rung's playlist opened by a path relative to its own directory is matched by that path made absolute against the current directory before its components are compared, so that it names its rung (option (b)); 3, the warning where the path picks the variant, as built (option (a)); 4, `mirage_vmaf attribute` reads a relative report path as D-121 (a) has the panel read it, from the current directory where the file is there, else from the document's directory (option (b)). WP12c puts 2 and 4 in.
- **Owner's words**, translated by the agent: "All as recommended, then", in answer to Q91 to Q97 and to Phase 4's P4-Q33 to P4-Q43 (D-123, on `vmaf/phase-4`), which the agent had asked with their options and its recommendations as they were raised, and then listed as the answers it was waiting for.
- **Alternatives**: (a) The point before the span standing for its frames, as built (Q91 (a)). (b) L, the loudness meters moved to a key the owner names; Shift+L; no key (Q92). (c) As built, the first sequence with a frame at the PTS on screen taken; the panel fed while closed (Q93). (d) `--timeline` setting the document alone (Q94 (b)). (e) A written plan for a switch positioned by the playlist, for the owner's approval under D-007 before any code (Q95 (b)). (f) Each choice asked on its own (Q96, 2). (g) For 1, a regular file at the path, or the first of the two directories from which the file can be read; for 2, the open path compared as it was given; for 3, no warning there; for 4, the current directory only, as it is (Q97).
- **Rationale**: as the agent recommended: (a) the panel then shows no score over a span that wasn't scored, as D-105 (b) has the document claim nothing that wasn't measured. (b) E reads as events, and no key the player has changes. (c) The panel never marks a frame other than the one on screen, and the render loop does nothing for it while it is closed. (d) A document given on the command line asks to be shown, and a remembered one doesn't open the panel at every start. (e) The panel is right about the frame on screen after such a switch; the defect is the player's own, and a change of how the hls demuxer is positioned can follow with a plan of its own, like Q37's other options. (f) The choices as WP13 built them. (g) 1 keeps `attribute`'s rule wherever something is in the current directory, as D-121 (a)'s rationale keeps it; 2 takes the rung the opened file's path names; 3 says so wherever the bytes can't tell the rungs apart; 4 has one document find its report the same way in both programs, a different report in the current directory being refused by its hashes in either (D-072).
- **Decided** (2026-11-18, D-125): (c)'s readings in the playhead's tracker, a PTS that lies in no sequence taken by its nearest frames, a tie giving no playhead, and a step back or a keyframe step telling the panel by where it lands (D-125 (b)); and (g) 2's open path made absolute in the master's and the variants' address matches too (D-125 (a)).
- **Decided** (2026-11-18, D-126 (b)): a step back inside such an ad, which the player makes by the scrub decoder's seek by PTS and which then shows a frame of the main content, is reported beside (e)'s switch, the player unchanged.
- **Who**: owner, adopting the agent's recommendation
- **Date**: 2026-11-17

### D-125 The panel's questions after its follow-ups: a relative open path matched by its absolute path; a PTS in no sequence; a step tells the playhead by where it lands; the rest as built

- **Decision**: the owner's answers to the three questions that building WP12c and WP13b raised (Q98 to Q100; `docs/PHASE3_DECISIONS_PENDING.md`, "Questions raised by the implementation"), each as the agent recommended:
  - (a) A local open path relative to the current directory, and its final URL, are matched to the document's master and to each variant by their addresses as they were given and also made absolute against the current directory, lexically, as D-124 (g) 2 has them among the playlist's equal bytes, the open master's entries then made absolute the same way, so that one file matches the same way whether it was opened by its absolute path or by a relative one (Q98, option (b)). A follow-up, WP13c, puts it in.
  - (b) The readings of D-124 (c) in the playhead's tracker (Q99): 1, at the start of a stream whose first PTS an ad repeats, no playhead until the PTS lies in one sequence only, the line saying why, as built (option (a)); 2, a seek, a switch or a step whose landing can't be told tells nothing, as built (option (a)); 3, the PTS lies in a sequence where a frame of that sequence is within half a frame of it, as built (option (a)); 4, a PTS that lies in no sequence: the sequences whose nearest frames are as near as the nearest of all are taken as those it lies in, one telling it and two or more giving no playhead, and while the playhead isn't known such a PTS tells nothing (option (b)); 5, a jump tells it where exactly one of the sequences that follow those the last PTS lay in is one the new PTS lies in, as built (option (a)); 6, a step back or a keyframe step tells the panel as a seek it didn't ask for, by where it lands, and nothing where the landing can't be told, the render loop handing the panel which step it made and the PTS that step sought, as it hands the panel a seek's serial and target, how the player steps and seeks unchanged (option (a)). WP13c puts in 4 and 6.
  - (c) WP13b's choices in what the panel shows, as built (Q100): 1, the line that says why there is no playhead at the foot of the curves (option (a)); 2, where the player made no seek, the PTS on screen being the target already, the note saying why, the segment start not offered (option (a)); 3, no mark over a session's span that isn't scored but the curve's gap (option (a)).
- **Owner's words**, translated by the agent: "All as recommended", in answer to Q98 to Q100, which the agent had asked with their options and its recommendations, and whose recommendations it had begun building ahead of the answer, in a worktree of its own.
- **Alternatives**: (a) The address matches comparing the open path as it was given (Q98 (a)). (b) For 1, the session's start telling the first sequence, the render loop watching the PTS for the panel; for 2, such a seek taking the first sequence with a frame at the PTS; for 3, the PTS within a sequence's PTS range; for 4, the nearest frame's sequence as built, the nearest frame's at first sight only, or no playhead at such a PTS; for 5, narrowing by the PTS's continuity, or a jump telling nothing by itself; for 6, as built, reported in Phase 3's PR (Q99). (c) For 1, the panel's header, the axis row or the attribution card; for 2, the segment start offered, or WP13's "no seek needed" in every case; for 3, a band or a label over the span (Q100).
- **Rationale**: as the agent recommended: (a) one file then matches the same way however its path is spelled, and a playlist changed since the build keeps the warning that says so instead of making the document another stream's. (b) The panel then marks no frame other than the one on screen in each case the reviews probed, and 1 needs nothing more of the render loop; on a ladder whose ad repeats the stream's first PTS, the line at the foot of the curves says why there is no playhead for the stream's first seconds. (c) The line is where the playhead would cross the curves, the note says what the player did and why, and the panel shows nothing over a span that wasn't scored, as D-124 (a) has it.
- **Decided** (2026-11-18, D-126 (a)): (a) and (b) 6 as WP13c read them: a keyframe step hands the panel the keyframe's PTS; the panel's first sight after a step back holds the playback pipeline's state as not known; a keyframe step that finds no keyframe is tracked by its frame's PTS; the two warnings name an entry by its URL made absolute and a rung by the open path as it was given; and the panel's line keeps its words.
- **Who**: owner, adopting the agent's recommendation
- **Date**: 2026-11-18

### D-126 WP13c's readings as built; a step back inside an ad whose timestamps restart, reported

- **Decision**: the owner's answers to the two questions that building WP13c raised (Q101, Q102; `docs/PHASE3_DECISIONS_PENDING.md`, "Questions raised by the implementation"), each as the agent recommended:
  - (a) WP13c's six readings of D-125 (a) and (b) 6, as built (Q101, 1): a keyframe step hands the panel the keyframe's PTS, its seek's target, as the PTS it sought; where the panel first sees the player's frames after a step back, the playback pipeline's state is held as not known, its next frame told by where its PTS lies; a keyframe step that finds no keyframe is tracked as a frame step forward, by its PTS; where the master was matched by its address made absolute, the warning names an entry of the open master that none of the document's matches by its URL made absolute; where a rung's playlist was matched so, the warning that it has changed since the document was built names it by the open path as it was given; and the panel's line where there is no playhead, and the report's, keep "until a seek, a switch or a jump of the PTS tells it", a step telling it as a seek.
  - (b) A step back inside an ad whose timestamps restart at the main content's origin, which the player makes by the scrub decoder's seek by PTS and which then shows a frame of the main content, is reported in Phase 3's PR beside D-124 (e)'s switch, the player unchanged (Q102, option (a)).
- **Owner's words**: "all as recommended", in answer to Q101 and Q102, which the agent had asked with their options and its recommendations.
- **Alternatives**: (a) Each choice asked on its own (Q101, 2). (b) A written plan for a step back that stays in the sequence on screen, for the owner's approval under D-007 before any code (Q102 (b)).
- **Rationale**: as the agent recommended: (a) with the first three readings the panel marks no frame other than the one on screen, and the warnings and the line read as built. (b) The panel is right about the frame on screen after such a step; the defect is the player's own, as D-124 (e)'s is, and a change of how the scrub decoder is positioned can follow with a plan of its own.
- **Who**: owner, adopting the agent's recommendation
- **Date**: 2026-11-18

D-127 to D-132 are on branches not yet merged; whoever merges later puts the entries in number order.

### D-133 The evidence for a full-length paper: the scorer's time origin, the fault ladders and their detection, where the records go, the order of work, and the checks' frame-rate estimate

- **Decision**: the owner's answers to the questions the agent asked in chat on 2026-12-04 and 2026-12-07, each with its options and a recommendation, while it collected evidence on public streams for a full-length conference paper:
  - (a) **The scorer's time origin.** In ladder mode with the top rung as the reference, both inputs of a pair are measured from one common instant, so that frames of equal presentation timestamps pair: RFC 8216 §6.2.4 has matching content in Variant Streams carry matching timestamps. For an explicit pair, and for a ladder scored against a mezzanine, each input keeps an origin of its own, and that origin follows the `ffmpeg` program's rule for the streams a command enables: for a format whose timestamps may be discontinuous (MPEG-TS, HLS) it is the start of the video stream, not the container's (`correct_input_start_times()` in `fftools/ffmpeg_opt.c`, FFmpeg 8.1.1). Until now every input was measured from its container's start (D-028). This changes scores where the two inputs' audio leads their video by different amounts.
  - (b) **The fault ladders**, D-011's ladders for this paper. The main content is the first 5 minutes of Big Buck Bunny at 1080p24, the ad 32 s of the Sintel trailer, after 2 minutes. Five rungs: 1080p, 720p, 540p, 360p and 234p at 6000, 3000, 2000, 730 and 145 kb/s, libx264 at its preset medium, in segments of 4 s. One fault per ladder, on the 540p rung: a segment encoded at QP 46; the ad encoded at a tenth of the rung's bit rate; 20 transport packets cut out of a segment; and, in a scripted session, a response held for 2.3 s. Each ladder is scored against its mezzanine and against its top rung.
  - (c) **Detection in those runs**: T 6, W 50 and N 12, and a sweep over T, reported.
  - (d) **The records**: the survey of public manifests, its comparison with Apple's tools and the ladder runs are committed on a local branch from `main`, which is not pushed until the owner says so. Of Apple's tools, the tables extracted from their output are committed, not the output.
  - (e) **The order of work**: the paper's evidence first; Phase 5 goes on from 2026-12-12.
  - (f) **The checks' frame-rate estimate**: the HLS and DASH checks estimate a segment's frame rate from the median interval between its frames in presentation order, not from its first and last timestamps over its frame count. `kRateSlack` stays as D-084 has it.
- **Owner's words**, translated by the agent: "All as recommended", on 2026-12-07, in answer to the agent's list of these questions.
- **Alternatives**: (a) Every input from the start of the streams `ffmpeg` would enable, in every mode: the agent recommended this first, and withdrew it after measuring a second public stream on which it pairs worse than equal timestamps do. The container's start as before, with the difference documented. (b) Other clips and encoder settings. (c) Other values, or no sweep. (d) The tools' output committed whole; nothing committed before the paper is accepted. (e) Phase 5 first. (f) A wider `kRateSlack`; the estimate as it was, with the frame-rate findings left out of the paper.
- **Rationale**: as the agent recommended. (a) On one public test stream the rungs' video starts at the same timestamp and their audio does not, and measuring from the container's start pairs every frame of a pair several frames off; on another, the rungs' video starts differ by a frame of the faster rungs while their containers' starts are equal, and there the `ffmpeg` rule pairs worse than equal timestamps. Equal timestamps are right on both, and are what the HLS specification requires of a ladder; an explicit pair or a mezzanine has no such requirement, and there the `ffmpeg` program's result is the one a reader can reproduce. The records of these measurements are not committed yet: MEASUREMENT PENDING. (b) Openly licensed content with a lossless source, so that a mezzanine exists; an ad from other content, so that the splice is a change of content; faults of the kinds the timeline's sources can show, each at a place the layout records. (c) The values of Phase 3's acceptance tests, and the sweep shows what the count of drops owes to T. (d) The numbers a document quotes come from committed outputs (hard rule 2 of the work order); the tools' own pages and data files are large and are Apple's. (e) The paper's deadline. (f) The estimate over a whole segment turns an irregular first or last timestamp into a frame-rate finding; the median interval does not, and still tells 30 from 30000/1001.
- **Correction** (2026-12-07, after the owner's answer): the Rationale's "Equal timestamps are right on both" says more than the measurement shows, and the agent's words to the owner on 2026-12-04, that on the second stream the frames of equal timestamps score highest, were wrong: in that first measurement the agent had labelled its frame offsets one frame off. Measured again (`eval/public-ladders/time-origin-2026-12-07/summary.txt`), a rung at half the reference's frame rate scores, over its first 45 s, higher with equal timestamps than with either of the other two origins, and higher still one reference frame earlier; a rung at the reference's frame rate, whose timestamps equal the reference's frame for frame, also scores highest one frame earlier. That stream's rungs show their pictures a frame late against their timestamps. So equal timestamps are the specification's rule and what a player shows at a switch, and of the three origins they score highest there; they are not the alignment at which that stream's pictures match best. The owner is asked whether (a) stands as decided; the agent's recommendation is that it does, with the lateness reported as a defect of the stream.
- **Decided** (2026-12-10, D-134): (a) stands as decided, which answers the Correction's question, and (f)'s estimate is the one P-100 builds, with its allowance for the time base's resolution.
- **Addition** (2026-12-10): the Rationale's MEASUREMENT PENDING for the measurements behind (a) no longer holds. They are committed since 2026-12-07, in `eval/public-ladders/time-origin-2026-12-07/` (`f91dde9`), which the Correction quotes.
- **Who**: owner, adopting the agent's recommendation
- **Date**: 2026-12-07

### D-134 D-133 (a) stands after its Correction, and the process choices P-098 to P-103 are confirmed

- **Decision**
  - (a) D-133 (a) stands as decided. A ladder scored against its top rung pairs frames of equal presentation timestamps, and `mirage_vmaf` does not look for the offset at which the pictures of two rungs match best. Where a stream's rungs show their pictures late against their timestamps, as those of the stream of D-133's Correction do, the scores are those of the frames a player shows together at a switch, and the lateness is reported as a defect of the stream.
  - (b) The agent's measurement and process choices P-098 to P-103 are confirmed as their entries state them, P-100 and P-102 with their Additions. For P-100 this answers the question its Status line asked: the estimate and the allowance for the time base's resolution, as built, stand for D-133 (f).
- **Owner's words**, translated by the agent: "1 and 2: all as recommended, then", on 2026-12-10, in answer to the agent's list of 2026-12-08, whose first item was (a) with the measurements below and whose second was the six entries, a line for each.
- **Alternatives**: (a) A search of a few frames either way for the offset at which a pair scores highest, which the agent named and did not recommend. (b) None was put to the owner but to leave an entry pending.
- **Rationale**: as the agent recommended. (a) Equal timestamps are what RFC 8216 requires of a ladder and what a player shows at a switch. A search would take the pairing from the scores it is there to produce, raise the scores of rungs whose pictures are late, and leave the lateness out of the report. The measurements the list gave, to one decimal there, are means of FFmpeg's libvmaf over the first 45 s of mux's `x36xhzz` against its 1080p rung: the 512x288 rung 28.599 from each input's own start, 35.400 at equal timestamps and 41.474 one reference frame earlier (`eval/public-ladders/time-origin-2026-12-07/summary.txt`); the 848x480 rung 46.682 at equal timestamps and 63.398 two reference frames earlier (`eval/public-ladders/time-origin-2026-12-07-hq/summary.txt`). (b) Each entry states what was built or measured and where its tests or records are.
- **Who**: owner, adopting the agent's recommendation
- **Date**: 2026-12-10

### D-135 What the paper says of release 2.0.284 of Apple's tools is confirmed, and the survey's comparison is made again with that release

- **Decision**
  - (a) The two passages of the paper's draft that the runs with release 2.0.284 changed are confirmed, and with them the Addition of P-104 that records those runs: Section 2 says "the releases we ran", and the HLS paragraph of Section 5.3 says that release 2.0.284 agrees with 1.24.5 in all that the paper cites of `x36xhzz`, `pts_shift` and the four fault ladders. The rest of P-104 stays pending.
  - (b) The survey's comparison of the HLS checker with Apple's tools is made again with release 2.0.284, over every HLS URL of the list.
- **Owner's words**, translated by the agent: "Changes confirmed. Rerun all of it.", on 2026-12-10 (UTC), in answer to the agent's list of that day, whose first item was the two passages and whose second was whether to make the whole comparison again with the new release.
- **Alternatives**: (a) The passages as they were, saying that the 2.0 series was not run. (b) The comparison left with release 1.24.5, which the agent recommended: hours of runs, changes to `compare_hls.py` for the release's wording, and the numbers of Section 5.3 that follow, in the part of the paper that its reviews weigh least.
- **Rationale**: (a) as the agent recommended: the runs are committed and the two passages say what they show. (b) The owner gave no reason. The agent's reading, not the owner's words: a comparison made with the release that Apple now distributes leaves a reader no question about an older one.
- **Who**: owner; (a) adopting the agent's recommendation, (b) against it
- **Date**: 2026-12-10

### D-136 P-105 is confirmed: the first run with release 2.0.284 is not used, and the comparison is drawn from a run of the whole list in which the validator gets as far as on 2026-12-04

- **Decision**: the agent's process choice P-105 is confirmed as its entry states it: (1) no comparison is drawn from the run of 2026-12-10, which stays as a record; (2) the comparison of D-135 (b) is drawn from one run of the whole list with the first run's parameters, checked with `coverage_diff.py` against `extract-2026-12-04/`; (3) the validator's limit stays 300 s; (4) the words of release 2.0.284 are paired as the entry lists them.
- **Owner's words**, translated by the agent: "P-105 confirmed", on 2026-12-11 (UTC), in answer to the agent's report of that day, which asked for it and recommended it.
- **Alternatives**: as P-105 lists them; the one the report named beside it was a longer limit for the 23 manifests now, which the agent did not recommend.
- **Rationale**: as the agent recommended (P-105).
- **State**: the run that (2) names is not made as of this entry, and the comparison of `result-2026-12-07/`, made with release 1.24.5, is still the one the survey and the paper's draft have.
- **Who**: owner, adopting the agent's recommendation
- **Date**: 2026-12-11

### D-137 The full-length paper is submitted with the survey's comparison as it stands, made with release 1.24.5; the comparison with release 2.0.284 is not made before the submission

- **Decision**: the paper's draft goes to submission with Section 5.3 as it is: the comparison of the HLS checker with Apple's tools is that of `result-2026-12-07/`, made with release 1.24.5, and the paper says of release 2.0.284 what D-135 (a) confirmed, that it agrees with 1.24.5 in all that the paper cites of `x36xhzz`, `pts_shift` and the four fault ladders. The comparison over the whole list that D-135 (b) asked for is not made before the submission. P-105 stands for a run made later.
- **Owner's words**, translated by the agent: "Submit it as it stands, then.", on 2026-12-12 (UTC), in answer to the agent's report of that day: a check of two manifests with release 2.0.284 and the first run's parameters had again run several times longer than on 2026-12-04, one of them into the limit, so that a run of the list would be cut short as that of 2026-12-10 was; the report gave three ways on and recommended this one.
- **Alternatives**: a check of the connection at another hour, and the run if it gets as far as on 2026-12-04; a longer limit, which P-105 (3) had set aside.
- **Rationale**: as the agent recommended. The paper is due on 2026-12-18, the run that P-105 (2) names needs a connection that the agent cannot count on before then, and what the paper says holds without it.
- **What no committed record backs**: the times of the check of 2026-12-12, whose files are not committed (P-101).
- **Who**: owner, adopting the agent's recommendation
- **Date**: 2026-12-12

### D-138 The full-length paper is rewritten around manifests as descriptions of the media, and P-106 is confirmed

- **Decision**
  - (a) The paper's subject changes, and D-137's "as it stands" is set aside for it: the paper argues that a manifest is a description of the media and that descriptions are checked against each other and against the media: the renditions of one HLS master playlist, each playlist against the timestamps in its segments, and an HLS master playlist against a DASH MPD of the same presentation. The frame axis and its per-frame scores become one section, with `x36xhzz` as the case of timestamps that agree where the pictures do not. The evidence is that of `eval/alignment/` beside what the draft had.
  - (b) The title follows the subject; candidates are put to the owner with the draft.
  - (c) P-106 is confirmed as its entry states it, its pairing rules and its two thresholds included. What its **Open** line lists stays open.
  - (d) DASH on the frame axis, fragmented MP4 there, and Media over QUIC are not in this paper.
- **Owner's words**, translated by the agent: on the subject, "This is a new argument. Let us go this way.", and of decoupling the media from the manifest, "I think this idea works too; let us take this direction", on 2026-12-13; on the agent's three points of that day (the outline with the frame axis as one section, the title's direction, P-106's rules and thresholds), "I think all that you say makes sense".
- **Alternatives**: the draft of D-137 submitted as it was, with the alignment work left for a later paper, which the agent recommended first; a paper on alignment within HLS alone, where Apple's tools report the same faults.
- **Rationale**: the owner's: misaligned renditions are what a video engineer meets, and existing tools are not direct about them. The agent's reading of the evidence since: every tool run on the packages of `eval/alignment/` reports their faults, so the paper's claim is what each names and what a comparison of two formats adds, not detection alone.
- **Who**: owner; (c) adopting the agent's recommendation
- **Date**: 2026-12-13

### D-139 The paper's subject is the player; the comparison of manifests is one of its methods

- **Decision**: D-138 (a) is corrected in its emphasis. The paper is about Mirage, the player for video engineers, and how far it gets in analysing and finding playback problems. Setting manifests against each other and against the media is the method it shows that with, beside the frame axis, and is not the paper's subject. The evidence of D-138 stands; the title, the abstract, the introduction and the section on the checks are written from the player.
- **Owner's words**, translated by the agent: "Our paper is not to be rewritten as a comparison of manifests; that is a reference method to show how far our player gets in analysing and finding playback problems", on 2026-12-14, on reading the draft of the day before.
- **Alternatives**: the draft of 2026-12-13, whose title and introduction made the comparison the subject.
- **Rationale**: the owner's. The agent's note: the reviews of the abstract found a description of a tool where they looked for lessons, so the draft is ordered by the problems found, each with what follows from it, and says of each check whether it is a view of the player or a command-line tool; the comparison of HLS with DASH is the second only.
- **Who**: owner
- **Date**: 2026-12-14

### D-140 The HLS playlist that lists variants is called a multivariant playlist, not a master playlist

- **Decision**: Mirage's messages, help texts, panel labels, comments and tests say "multivariant playlist", the name of the draft revision of RFC 8216 (draft-pantos-hls-rfc8216bis) and of Apple's documentation, where they said "master playlist" or "the master". Left as they are: the fields `master` and `master_sha256` of the ladder report and of the timeline document, which are published formats; the values "master SHA-256" and "master address" of a timeline's match, which committed records and `eval/timeline/check_ui_followups.py` read; identifiers and file names (`HlsMaster.*`, `FetchedFile::Master`); the file name `master.m3u8` and the test of a URL for "master"; committed records, logs and earlier entries of this file. The scripts that classify a URL by the message "a media playlist, not a master playlist" accept both wordings, so records written before this entry are read as before.
- **Owner's words**, translated by the agent: "we can't call it an HLS master playlist, it has to be multivariant playlist" (of the paper), and then "change all the code to follow the latest RFC", on 2026-12-15.
- **Alternatives**: renaming the fields, identifiers and files as well. The agent did not: the fields are read by committed documents and scripts, and the identifiers are touched by many branches in flight.
- **Rationale**: the owner's. The agent's note: the agent found the revision as an Internet-Draft (revision 21, 2026-03), not as a published RFC, and renamed this one term only.
- **Who**: owner
- **Date**: 2026-12-15

### D-141 The DASH-IF JSON representation of the MPD: one tool, one pinned draft, written from the text

- **Decision**
  - (1) A new program without a window, `mirage_mpdjson`, converts between an XML MPD and its JSON representation, checks that an XML MPD and a JSON MPD describe the same presentation, and applies JSON MPD patches. `mirage_dashcheck` and `mirage_crosscheck` recognise a JSON MPD themselves and read it by converting it in memory.
  - (2) Only the Community Review draft is implemented: "JSON Representation of DASH MPD" v0.9, tag `v0.9-cr` of `Dash-Industry-Forum/dash-json-schema`. Output names that version. Where the text does not decide, Mirage takes the reading under which every test vector of that tag converts and converts back without a change of content, and each such choice is listed in a document in the repository.
  - (3) The C++ code is written from the specification's text and from the Python code of the agent's own exploratory implementation of 2026-12-21, which was written from the text. Nobody working on it reads the reference implementation under `tools/` of the specification's repository.
  - (4) The specification's test vectors and the MPEG-DASH XSD files are not committed. The evaluation's script downloads the pinned tag; only the records of its results are committed.
  - (5) The table of element names, cardinalities and types that XSD-valid output needs is generated from the XSD by a script. The script and the generated table are committed; the XSD is not.
  - (6) No new dependency: the repository's own JSON reader (`src/JsonRead.*`, D-079) and pugixml.
  - Order of work: JSON to XML with the tools and the check of equivalence; XML to JSON and XSD-valid output; a measurement of parse time and size; static JSON MPDs in the player, if the player plays DASH by then; the patch profile.
- **Owner's words**, translated by the agent: of the size of the work, after the exploratory implementation's report advised the smallest of three sizes, "I think we should do the largest one, so that we can say more in the issues" (the draft's community review); of the six points and the order, as the agent recommended them, "as recommended". Both on 2026-12-21.
- **Alternatives**: the smallest size (the tools read a JSON MPD and the check of equivalence, nothing else), which the agent recommended for the paper; options on the existing tools instead of a new program; following the reference implementation's behaviour where the text is unclear, which would end the independence of (3); committing the vectors or the XSD; a third-party JSON library.
- **Rationale**: the owner's for the size. The agent's notes: the draft's review is open until 2027-02-28 and its repository states no licence beyond one word in its README, which is why (4) and (5) keep its files out; whether the generated table of (5) may be committed is a point the owner may still change to the script alone; the exploratory implementation and its outputs are not in the repository, and no number from it is one of the repository's measurements.
- **Who**: owner
- **Date**: 2026-12-21

### D-142 The two defects of DASH playback in the player are fixed: the crash when an MPD is opened from several threads, and the open given up while it was going on

- **Decision**: the two defects that the record of 2026-12-22 (`plan/engineer_tools_runs/dash-playback-2026-12-22/`) left open are fixed in the player. The owner decided that they are fixed; how is the agent's, below (see the addition of 2026-12-23 at the end of this entry).
- **Owner's words**, translated by the agent: "fix those two DASH defects as well", on 2026-12-22, after the agent had listed "whether to fix the player's two DASH defects" among the decisions that were the owner's because the fix touches the open path.
- **The crash, its cause** (`plan/engineer_tools_runs/dash-open-fix-2026-12-22/crash-reports.txt`): FFmpeg's dash demuxer calls libxml2's `xmlCleanupParser()` each time it has parsed an MPD (`libavformat/dashdec.c`, `parse_manifest()`, FFmpeg 8.1.1), and that call frees libxml2's process-wide state. The player opens a DASH input three times, for playback, for the thumbnails and for the scrub preview, the last two at the same moment. All four crash reports of the player end in `xmlCleanupParser`, on the thumbnail thread or the scrub thread.
- **The crash, the means**: one process-wide lock (`src/DashGate.h`) around every call that can make the demuxer parse an MPD:
  - `avformat_open_input()` of any input that may be an MPD: every input except one with a forced format other than dash, a `data:` URL, and a name ending in an extension of another format (`.m3u8`, `.mp4`, `.ts`, `.vtt`, ...). An HLS session's opens are as before.
  - `av_read_frame()` and `avformat_find_stream_info()` on a context opened as a live MPD, which the demuxer parses again while it reads. A static MPD's reads and every seek are as before: a static MPD is parsed once, and a seek on a live one is refused by the demuxer.
  - A thread waits for the lock in steps of 20 ms and gives up when its context's interrupt callback says so.
- **The open given up, its cause**: the open watchdog (`poll_open` in `src/main.cpp`) took an open for stalled when for 20 s no request had finished and under 64 KiB had arrived. The dash demuxer opens its segments itself, not through the context's `io_open` (`dashdec.c`, `open_url()`), so the network logger has no handle to count their bytes on; and while the demuxer keeps a Representation's one file open, no request finishes. An open of 24 SegmentBase Representations therefore showed nothing moving.
- **The open given up, the means**: the logger counts one more thing, `unmetered_answers`: a response to a request it has no handle for, from a URL that had not answered before. The watchdog (`src/OpenStall.h`) takes a change of that count as movement, and does not count the time an open waits for the lock above. A request on a handle the logger has, which is every request of an HLS session, adds nothing to the new count, so an HLS open is judged as before.
- **Alternatives**:
  - For the crash: not starting the thumbnails and the scrub preview on a DASH input (a feature lost, and an open given up and a new one could still meet); the lock around every open of every input (an HLS session's helper opens would wait for each other); a build of FFmpeg without the call (the documented build uses Homebrew's).
  - For the watchdog: no watchdog on an MPD (a server that stalls would again hold an open for minutes); counting every response as movement (a request repeated on a stalled URL would then keep an open alive, which is what the watchdog is for); a longer limit (it would only move the number of Representations at which the open is given up).
- **What it costs, and what it leaves**:
  - On a DASH input the thumbnail and scrub opens now follow one another instead of running at once, and on a live MPD playback's reads wait while one of them opens.
  - An MPD named with another format's extension is opened without the lock.
  - libxml2 used by anything else in the process while an MPD is parsed is not covered; Mirage itself parses XML with pugixml.
  - One request of the demuxer that takes over 20 s to give the demuxer what it wants, with no other URL answering meanwhile, is still taken for a stall.
  - Seeks that show no frame, a switch that reads from the start, the two Periods and the other limits of the record are not touched.
- **Evidence** (`plan/engineer_tools_runs/dash-open-fix-2026-12-22/README.md`): the unit tests, the same test with the lock taken out, and `mirage_tests "[.net]"` on the record's streams. Not in it: the player's window.
- **Addition of 2026-12-23, after the window** (`plan/engineer_tools_runs/dash-open-window-2026-12-23/README.md`):
  - `tests/dash_gui.sh` was run twice. The stream of 24 Representations opened and played, and no player process crashed. The README's table and one entry of `tests/dash_gui_streams.txt` were changed after these runs and not before.
  - The first run showed the cost named above on a live MPD at its full size: the first frame came 19.7 s after the open, where the record of 2026-12-22 has it within a second, because playback's first read waited behind the two helpers' opens. **For a live MPD neither the thumbnail strip nor the scrub decoder is now opened** (`src/MediaSession.cpp`, `ThumbnailStrip::init_empty`). Neither could show anything for one: the demuxer cannot seek a live MPD, the strip had no index and no duration to sample by, and a backward step on a live stream already uses the frames kept. The alternative, giving playback's reads a turn before a helper's open, would leave the helpers reading a live MPD for the whole session, each read able to parse it again. In the second run the first frame came 112 ms after the open. A static MPD keeps both helpers, their opens one after the other.
  - The run with the lock taken out is now a committed, hidden test case, `mirage_tests "[.dash_race]"`: five runs of five ended by a signal without the lock, none of five with it (`race.txt`).
  - The owner's words of 2026-12-23, after the agent had asked whether to run the window check and had listed the means as awaiting confirmation: "put your best effort on it and make decisions by yourself". The means above, the live-MPD change included, therefore stand as the agent's under those words; the owner has not read them in detail and can reverse any of them.
- **Who**: owner (that they are fixed; that the agent decides the means); agent (the means)
- **Date**: 2026-12-22; addition 2026-12-23

### D-143 The Linux build is made on GitHub's hosted runners

- **Decision**
  - (a) The Linux build and the image that D-031 left pending (#11b, #11c) are built and run on GitHub's hosted runners, not on the machine of the measurements. A workflow, `.github/workflows/linux-build.yml`, builds the image of `docker/Dockerfile` as it is, which configures and builds the `linux-release` preset; runs `mirage_tests '~[audio]'` in it with the 900 s limit of `docs/BUILD.md`; reruns the three 300-frame steps of `eval/run_all.sh` that read Apple's CDN, the command of `eval/run_all/2026-10-29-d055/`, and compares them with the committed outputs; and uploads the build log, the test output, the rerun's outputs and the environment as one artifact per job.
  - (b) Two jobs, `ubuntu-24.04` (x86-64) and `ubuntu-24.04-arm` (arm64).
  - (c) It starts by hand, or by a push to the branch `ci/linux-build`, and on no other push. It uses no secret, a token that can only read the repository, and GitHub's own `actions/checkout` and `actions/upload-artifact` by major version tag; pinning them by commit SHA is left open.
  - (d) A result enters the repository only as the committed record of a named run, `eval/linux_ci/<date>-<runner>/`, which `eval/linux_ci/collect.sh` makes from a downloaded artifact with local paths replaced, and which a person reads and commits. Until one exists, every "not yet built on Linux" and MEASUREMENT PENDING statement of `docs/BUILD.md` and `docker/README.md` stays.
  - (e) One change to the build for it: on Linux `CMakeLists.txt` undefines the macro `unix` for `src/Scte35Events.cpp` and `src/PlaylistEvents.cpp`. GCC and Clang predefine `unix` as 1 there in the GNU dialects, and the two files name a parameter and a variable `unix`, so neither would compile. No source file changes, and the macOS build's compile commands are the same as before; renaming the three names instead is the owner's to decide.
  - (f) The number: D-141 and D-142 exist on other local branches, which are not merged here, so this entry is D-143.
- **Owner's words**: none on this decision. The owner's words to the agent on 2026-12-23 were "put your best effort on it and make decisions by yourself"; the agent took this decision under them the same day.
- **Alternatives**: a container runtime on the machine of the measurements: none is installed, and installing one was not decided; no Linux build at all, with D-031's known limit left as it is.
- **Rationale**: the agent's. The Linux build and the image have been MEASUREMENT PENDING since D-031 for want of a machine that can run them, and a hosted runner is one that a public repository can use without changing the machine of the measurements. Two architectures, because every committed measurement was made on arm64 with Apple clang, and whether another compiler or another architecture gives the same scores is the image's first question (`docker/README.md`). The default rerun is the smallest that compares the per-frame scores of both sides with committed ones: it needs the head's program alone, where five of the other steps need three older commits built on Linux and four run for most of an hour each on the machine of the measurements (`eval/README.md`); the workflow offers every step but those four when started by hand.
- **Known limits**: nothing has run. The workflow, `eval/linux_ci/run.sh` and `eval/linux_ci/collect.sh` were written and read on the machine of the measurements, which cannot run them, and a first run may fail. A hosted runner is a shared virtual machine, so its times are not measurements. Debian's packages in the image are not pinned (`docker/README.md`), nor are the two actions by SHA. The cost is a workflow and two scripts to keep, and runs that fetch sources and read public CDNs.
- **Who**: agent, under the owner's words of 2026-12-23 ("put your best effort on it and make decisions by yourself"); to be confirmed by the owner
- **Date**: 2026-12-23
- **Addition** (2026-12-25): the Known limits' "nothing has run" no longer holds. The owner agreed to the push of `ci/linux-build` on 2026-12-25, which started the workflow's first run (51741631516, at `ac7876f`), and downloaded its two artifacts; `eval/linux_ci/collect.sh` made the records `eval/linux_ci/2026-12-25-ubuntu-24.04/` and `eval/linux_ci/2026-12-25-ubuntu-24.04-arm/` from them. The image built on both runners; one unit test case failed on each, a different one, of 781 (773 passed, 7 skipped); in the rerun Mirage's scores equalled FFmpeg's on each runner and differed from those committed from macOS (`eval/linux_ci/README.md`, "The run of 2026-12-25"). The statements about Linux in `docs/BUILD.md`, `docker/README.md` and `eval/README.md` are changed to what the two records show, as (e) asks.
- **Addition** (2026-12-25, on (d)): (d) says that a person reads and commits a record. For the six records of 2026-12-25 the owner downloaded the artifacts, and the agent ran `collect.sh`, read the strings it lists (a systemd unit name and the address of FFmpeg's public mailing list, in each), ran it again with `--reviewed`, and committed the records (`docs/AI_CONTRIBUTIONS.md`). The owner has not read the records. Whether that meets (d), or (d) is to be reworded, is the owner's to say.

### D-144 The peak resident memory is not below a resident size already read; the NV12 and NV21 threads case asks for other bytes on arm64 only

- **Decision**
  - (a) `vmafproc::peak_resident_bytes()` returns the largest of `getrusage`'s `ru_maxrss`, the resident size at the call, and every figure `vmafproc::resident_bytes()` has returned in the process. It was `ru_maxrss` alone. The one caller is the ladder report's `peak_resident` (`src/VMAFLadder.cpp`).
  - (b) The test case "vmafcolor::verified: not NV12 or NV21, which libswscale converts differently with more threads" asks that one swscale thread and four give the same bytes without a change of matrix, on every machine; that they give other bytes with one, on arm64; and elsewhere, with one, only warns when they give the same. `vmafcolor::verified()` is unchanged: NV12 and NV21 stay outside the verified formats on every machine.
  - (c) Nothing else of the first hosted Linux run is changed here: the rerun's exit status 1, which says that the scores differ from those committed from macOS and that `ladder_check.py` fails on the key `alignment`, is left as the workflow reports it.
- **Owner's words**: none on this decision. On 2026-12-25 the owner downloaded the run's artifacts for the agent, which had said it would change tests and CI scripts itself and bring changes to the programs' code to the owner; (a) changes a program's code, in a figure a report prints.
- **Alternatives**: for (a), a tolerance in the test alone, which leaves a report able to print a peak below a resident size of the same process, and needs a number nothing gives; for (b), dropping the comparison of one thread with four, which the header's reason for leaving the two formats out rests on.
- **Rationale**: the agent's, from the records of the run at `ac7876f`. On arm64 `ru_maxrss` was 138,125,312 bytes, 380,928 under `/proc/self/statm`'s resident size read just before it (`eval/linux_ci/2026-12-25-ubuntu-24.04-arm/tests.txt`): the kernel's two figures are not read at one instant and need not agree to the page, and a peak is by its meaning not below a size the process has had. On x86-64 one thread and four gave the same bytes for both formats with a change of matrix (`eval/linux_ci/2026-12-25-ubuntu-24.04/tests.txt`), where on arm64, macOS and Linux, they give other bytes; the case stated as a property of libswscale what is one of libswscale on arm64.
- **Result**: on the machine of the measurements, with the change in the working tree on `38d56ae`, `mirage_tests '~[audio]'` passed: 696,086 assertions in 782 test cases, 781 passed, the optional vectors case skipped. The branch of (b) that only another architecture compiles was compiled and run there once by switching it on in a scratch edit, which is not committed. No run of this is kept as a record.
- **Known limits**: not run on Linux: whether the two cases pass there is MEASUREMENT PENDING until a run after this commit is recorded in `eval/linux_ci/`. Why the kernel's two figures differed is not examined, nor why libswscale's threads matter on arm64 and not on x86-64; "arm64" in (b) is the two machines it was seen on. With (a) the peak can exceed `ru_maxrss` by what the two figures differ.
- **Who**: agent, under the owner's words of 2026-12-23 ("put your best effort on it and make decisions by yourself"); to be confirmed by the owner
- **Date**: 2026-12-25
- **Addition** (2026-12-25): the Known limits' "not run on Linux" no longer holds. The workflow's second run, 51781948250 at `a224d06`, is recorded in `eval/linux_ci/2026-12-25-ubuntu-24.04-a224d06/` and `eval/linux_ci/2026-12-25-ubuntu-24.04-arm-a224d06/`: 781 test cases on each runner, 774 passed, 7 skipped, none failed. On x86-64 the case of (b) printed its warning for NV12 and for NV21.
- **Confirmed** (2026-12-26). The owner's words, translated by the agent: "Go with the recommendations, then", on 2026-12-26, in answer to the agent's report of that day, which listed the confirmation of P-109, P-110 and D-144 among the items waiting for her and stated no recommendation of its own beside it. The agent took the words as confirming this entry. The owner had not read the record when she answered and may reverse it.

### D-145 The hosted Linux build's default rerun passes or fails by a verdict of its own

- **Decision**
  - (a) For the default rerun of the hosted Linux build, the three 300-frame steps, the rerun phase's exit status is that of `eval/linux_ci/rerun_verdict.py`, not `eval/run_all.sh`'s. The verdict is PASS when every step ran, no command timed out or failed to start, and every comparison of Mirage with FFmpeg made in the rerun has the status PASS.
  - (b) What is not as committed, the per-frame scores on Linux against those committed from macOS among it, is listed in the verdict and in `rerun_check.md` and does not make the job red. `ladder_check.py`'s own verdict is listed the same way.
  - (c) `run.txt` keeps `eval/run_all.sh`'s status as `rerun_exit` and gets the verdict as `rerun_verdict`; `rerun_verdict.txt` has the reasons. `eval/run_all.sh` and `eval/run_all.py` are unchanged, and so is what a rerun on macOS compares.
  - (d) A rerun with other options keeps `eval/run_all.sh`'s status.
  - This replaces D-144's (c) for the default rerun, which had the job red whenever something differed.
- **Owner's words**: on 2026-12-25 the agent proposed, in Chinese, that the rerun step should pass when every step ran and Mirage equals FFmpeg on the same machine, with the difference from macOS recorded and not counted as a failure, and said that this changes what the check means; the owner answered, in Chinese, to change it as proposed.
- **Alternatives**: leave D-143's (c), with every run red while Linux's scores differ from macOS's; commit Linux's own outputs and compare a rerun with those, which needs a decision on which runner's scores are the reference and was not proposed; a tolerance on the difference from macOS, which needs a number that two runs do not give.
- **Rationale**: the two recorded runs (`eval/linux_ci/README.md`). On both runners and in both runs Mirage's scores equalled FFmpeg's, which is what the consistency record claims, and differed from macOS's, by at most 0.000006 on arm64 and 0.336439 on x86-64, with FFmpeg's own metrics differing as well; a job that is red for that says nothing about whether the build or the rerun broke.
- **Known limits**: (b) leaves `ladder_check.py`'s FAIL, on the key `alignment` alone with no frame differing, uncounted: what that check should ask is not decided here. The verdict's rule 2 holds for the default rerun's steps only. The verdict has been run on the four records' `rerun/` directories on the machine of the measurements, PASS for each, and by its own tests (`eval/linux_ci/tests/`); no run on a runner has used it (MEASUREMENT PENDING). Why x86-64's scores differ from those committed from macOS by up to 0.336439, where arm64's differ by up to 0.000006, is not examined; no record compares the two runners with each other.
- **Who**: owner, on the agent's proposal
- **Date**: 2026-12-25
- **Addition** (2026-12-25): the Known limits' "no run on a runner has used it" no longer holds. The workflow's third run, 51785459251 at `fe0f9b8`, is recorded in `eval/linux_ci/2026-12-25-ubuntu-24.04-fe0f9b8/` and `eval/linux_ci/2026-12-25-ubuntu-24.04-arm-fe0f9b8/`: on both runners `rerun_exit: 1`, `rerun_verdict: PASS`, and the job green. A verdict of FAIL has been seen in the script's tests only.
- **Corrected** (2026-12-25, after a reading of the records for the paper): this entry named "D-143's (c)" as the clause it replaces; the clause is D-144's (c). Its Known limits called 0.336439 the difference of x86-64's scores from arm64's; it is their difference from the scores committed from macOS (`eval/linux_ci/2026-12-25-ubuntu-24.04/rerun/rerun_check.md`). Both are corrected in the text above; nothing of the decision changes.

---

## Measurement / process choices (proposed by the agent, confirmed by the owner)

### P-001 The Phase 0 baseline builds the committed HEAD in a clean worktree

- **Choice**
  - In the directory created by `git worktree add --detach <scratch>/wt-head HEAD`, build commit `a4e0289` with `cmake --preset macos-release`.
  - Run the existing scoring feature with the resulting binary.
- **Alternatives**
  - Use the debug build of the main working tree directly.
  - `git stash` first, then build.
- **Rationale**
  - The main working tree has uncommitted FairPlay/AVFoundation changes that aren't part of the survey. A worktree guarantees that what's measured is a citable commit, and it leaves the working tree alone.
  - Release was chosen only to shorten the run: libvmaf and FFmpeg are prebuilt libraries, and Mirage's own code only moves and orders frames without taking part in computing scores. This is an inference from reading the code, not verified by measurement.
- **Who**: agent (Claude)
- **Date**: 2026-10-21
- **Status**: confirmed by the owner (2026-10-23)

### P-002 Apple bipbop 16x9 as the baseline ladder

- **Choice**: `https://devstreaming-cdn.apple.com/videos/streaming/examples/bipbop_16x9/bipbop_16x9_variant.m3u8`
- **Alternatives**
  - Apple's advanced sample `img_bipbop_adv_example_ts/master.m3u8`. It has 24 `EXT-X-STREAM-INF` entries (bipbop 16x9 has 6) pointing to 8 video playlists, at two frame rates, 30 and 60. The existing scorer is serial and scores every entry one by one, including duplicate entries that point to the same playlist. It wasn't chosen as the Phase 0 baseline; it's better suited to later, dedicated tests of frame-rate mismatches and duplicate entries. The original text of both masters is in `eval/baseline/inputs/`.
  - Other public streams, left for Phase 1's `eval/streams.md`.
- **Rationale**
  - Hosted by Apple, at a stable address.
  - 5 video variants plus 1 audio-only variant, which shows how the existing tool behaves when it meets an audio-only variant.
  - The variant counts and durations above all come from actually fetching the master and variant playlists (see `eval/baseline/README.md`).
- **Who**: agent
- **Date**: 2026-10-21
- **Status**: confirmed by the owner (2026-10-23)

### P-003 glad code generation through a scratch venv (Python 3.13 + jinja2 3.1.6)

- **Choice**: configure the worktree with `-DPython_EXECUTABLE=<scratch>/venv-glad/bin/python`.
- **Alternatives**
  - Fix Homebrew's Python 3.14. That changes the machine's environment and needs the owner's decision.
  - Copy the glad files already generated in the main repository. Tried, and it didn't work: ninja still insisted on re-running the generation step.
- **Rationale**
  - On this machine, importing `pyexpat` in Homebrew Python 3.14.7 fails (`Symbol not found: _XML_SetAllocTrackerActivationThreshold`), so a clean build fails at the glad generation step.
  - The venv doesn't change the system environment. The generated `gl.h` / `gl.c` / `khrplatform.h` are byte-for-byte identical to the main repository's build output (checked with `cmp`).
- **Who**: agent
- **Date**: 2026-10-21
- **Status**: confirmed by the owner (2026-10-23). This is itself a §8 reproducibility issue; see the gap report.

### P-004 Letting the existing code write its JSON report: pre-creating URL-shaped directories

- **Choice**: pre-create `https:/devstreaming-cdn.apple.com/videos/streaming/examples/bipbop_16x9/` under the run directory.
- **Alternatives**
  - Don't create them. The existing code's write to the relative path `<URL>.vmaf.json` would fail, and the baseline would have only logs.
  - Change the code. Forbidden in Phase 0.
- **Rationale**: get real output from the existing export feature without changing code.
- **Who**: agent
- **Date**: 2026-10-21
- **Status**: confirmed by the owner (2026-10-23). The export-path problem is listed separately in the gap report.

### P-005 Diagnostic comparison of the baseline scores: FFmpeg libvmaf filter, first 300 frames, two rungs

- **Choice**
  - Use the `libvmaf` filter of ffmpeg-full 8.1.1 to score the first 300 frames of the 640x360 and 416x234 rungs, then compare with Mirage's per-frame scores.
  - Keep the conditions as close to Mirage's as possible: model `vmaf_v0.6.1`, `n_threads=4`, the distorted video upscaled with `scale=1920:1080:flags=bilinear`, the reference used as is.
- **Alternatives**
  - No comparison, only the baseline numbers. The drawback is that there would be no way to judge whether 416x234's 1.1455 is credible.
  - Compare the whole clip. Too slow, and beyond Phase 0's scope; that belongs to §5.
- **Rationale**
  - Whether the baseline scores can be trusted is a question the gap report has to answer.
  - These two rungs were chosen because one is anomalous and the other is normal.
  - At 30000/1001 fps, 300 frames is a little longer than the first segment: in both rungs' playlists the first segment's `EXTINF` is 9.9766 (see `eval/baseline/inputs/`), so the compared range runs into the second segment. The pairing was checked with the frame at index 300 (counting from 0, right after the compared range): the frame counters on both rungs show 000300.
- **Who**: agent
- **Date**: 2026-10-21
- **Status**: confirmed by the owner (2026-10-23). This step is **not** the §5 implementation. §5's check tool, parameters and thresholds are still the owner's to decide.

### P-006 What mirage_vmaf records, and when it writes no report

- **Choice**
  - **PTS**: each paired frame's `best_effort_timestamp`, in seconds (`ts × num / den` with the stream's time base, which the report also gives), as the stream has it, not shifted to start at 0. `null` when the frame has none.
  - **Input parameters** (size, `pix_fmt`, color space, range, primaries, transfer): the decoder's values right after opening, the stream parameters ffprobe also shows, under FFmpeg's names. Not those of the first decoded frame.
  - **Pooled values**: only libvmaf's pooled mean and min, as the analyzer computes them today. The analyzer's p5 stays out of the report while its definition is open (#6); every per-frame score is in the report.
  - **No report, and exit status 1**, when an input can't be opened, an input stops on a read or decode error instead of reaching its end, no pair is scored, or a libvmaf call fails while scoring. Until now the analyzer took a read or decode error for the end of the input, and a failed score stayed 0. The report is written to a temporary file next to `--out` and renamed over it once complete.
  - **FFmpeg's log level** in `mirage_vmaf`: warnings and errors only. That drops FFmpeg's informational lines, such as the "Opening … for reading" line for every HLS segment.
  - The libvmaf package version is read at configure time, from the real path of the libvmaf the build links (`CMakeLists.txt`). The commit is recorded by the eval tooling when it runs, not by `mirage_vmaf`.
  - `mirage_tests` links libvmaf and runs the analyzer on clips it generates.
- **Alternatives**
  - PTS: the frame's `pts`.
  - Input parameters: the first decoded frame's values, or both.
  - Failures: write a report with an error field, or report whatever was scored, as the analyzer did before.
  - Package version: read at run time from the library that was actually loaded (`dladdr()` and `realpath()`), which can't go stale when libvmaf is upgraded without a new configure.
  - Keep `mirage_tests` free of libvmaf and test only the helpers.
- **Rationale**
  - `best_effort_timestamp` is the decoder's timestamp for the frame. It is the frame's `pts` unless FFmpeg's heuristics find the stream's `pts` unreliable.
  - The decoder's values exist even when decoding fails, and can be compared with `eval/baseline/diagnostics/ffprobe_rungs.txt`. If a stream's frames ever carry other tags than its parameters, the report needs the frames' values too; D-016's conversion is where that would show.
  - With these rules a report exists only for a complete run, so later tooling can't take a truncated run for a full one.
  - A commit read when the tooling runs can't go stale the way a value fixed at configure time can.
  - The analyzer's new features (frame limit, PTS, input parameters, how inputs ended) need tests that run the analyzer.
- **Who**: agent (Claude)
- **Date**: 2026-10-23
- **Status**: confirmed by the owner (2026-10-23, D-033)

### P-007 The build check behind docs/BUILD.md

- **Choice**
  - `eval/build_check/run_build_check.sh` builds a committed HEAD in a clean worktree, as P-001 did. First the release preset with the default Python, which stops at glad on this machine; then `mirage_vmaf` and `mirage_tests` alone; then both presets with a glad venv the script creates itself (Homebrew's Python 3.13, `jinja2==3.1.6` from PyPI). It runs the unit tests without `[audio]` and writes a record with local paths replaced by placeholders.
  - `docs/BUILD.md` states only what that record shows or what the repository's files say.
- **Alternatives**
  - Describe the build from the build directories already on the machine.
  - Reuse the venv prepared earlier on 2026-10-23, which has the same Python and packages (its `pyvenv.cfg` and `pip list`).
- **Rationale**
  - A worktree of a commit is the nearest this machine gets to a fresh clone: FetchContent downloads every dependency again, and nothing uncommitted takes part.
  - Creating the venv in the check verifies the commands `BUILD.md` gives, not only that some venv works.
  - The record backs the version numbers in `BUILD.md` (hard rule 2 of the work order).
- **Limits**: the check reuses this machine's Homebrew packages, so it isn't the clean-machine build that §8's acceptance asks for. The player's GUI isn't started.
- **Who**: agent (Claude)
- **Date**: 2026-10-23
- **Status**: confirmed by the owner (2026-10-23, D-033)

### P-008 FFmpeg's side of the §5 delta tool

- **Choice**
  - `eval/consistency/run_delta.sh` runs FFmpeg with the filter graph of Phase 0's diagnostic comparison (P-005, `eval/baseline/diagnostics/ffmpeg_libvmaf_gear2_vs_gear5_first300.cmd.txt`), with these differences:
    - `scale=W:H` takes the reference's size from ffprobe instead of the fixed `1920:1080`;
    - with `--frames N`, `trim=end_frame=N` starts both inputs' chains, instead of `-frames:v N`;
    - `-an`: no audio output;
    - `-v verbose` and `-nostats`.
  - Mirage's side is `mirage_vmaf [--frames N]` on the same two inputs. Both sides get model `vmaf_v0.6.1`, the bilinear scaler and 4 libvmaf threads by default. `mirage_vmaf` is given `--scaler` and `--model` only when its `--help` lists them; when this entry was written it had neither (P-009 makes a pair fail on any settings mismatch). It has both since `6a9aca2` and `44cd4b5` (P-017).
- **Alternatives**
  - Phase 0's `-frames:v N`.
  - FFmpeg's default log level, with the color space lines taken from a separate verbose run.
  - The reference's size from `mirage_vmaf`'s report.
- **Rationale**
  - `-frames:v` limits the output, after the filter graph, so the command doesn't fix how many pairs libvmaf has read when FFmpeg stops. With `trim`, libvmaf reads exactly N pairs, and the last of them has no successor, as in `mirage_vmaf --frames N`. That matters because libvmaf's motion2 feature for a frame also uses the next frame (`mirage_vmaf --help`; the test "the last pair of a limited run has no successor" in `tests/test_vmaf_analyzer.cpp`).
  - `-an`: only video is scored, and an audio output stream would not end where `trim` ends the video.
  - `-v verbose` makes FFmpeg log the color space and range of each filter graph input and of each scale filter's input and output, which is what D-016 is about. `-nostats` keeps the progress line out of the logs.
  - ffprobe doesn't depend on the program being checked.
- **Who**: agent (Claude)
- **Date**: 2026-10-23
- **Status**: confirmed by the owner (2026-10-23, D-033)

### P-009 How the delta tool compares, and when a pair passes

- **Choice**
  - Frame i of `mirage_vmaf`'s report is compared with `frameNum` i of FFmpeg's libvmaf log; delta = Mirage − FFmpeg.
  - A pair passes only if both programs exit with status 0 and leave their outputs; `mirage_vmaf`'s report has the settings FFmpeg was given (model, scaler, n_threads, n_subsample 1, the frame limit, yuv420p at 8 bits, the reference's size); both sides scored the same number of frames, more than none; and no frame has |delta| > the threshold (D-019; a frame exactly at the threshold passes). Anything else fails the pair, with the reason in the report.
  - The reports also give the largest and mean |delta|, the mean delta, the frames over the threshold as index runs, the five frames with the largest |delta|, both sides' pooled mean and min as libvmaf computes them and their difference, and both sides' mean over the compared frames. Pooled values aren't part of the verdict.
  - Warnings, which don't fail a pair: different libvmaf versions on the two sides; `mirage_vmaf` pairs whose two frames have different PTS; `mirage_vmaf`'s input parameters differing from ffprobe's; FFmpeg's log lacking the scale filter's line, or showing another size or other scaler flags than requested; FFmpeg's filter graph inputs having other tags than ffprobe found.
- **Alternatives**
  - Pair frames by PTS in the delta tool.
  - Also fail a pair on its pooled mean difference.
  - Make the warnings failures.
- **Rationale**
  - Mirage pairs frames in decode order, FFmpeg's libvmaf filter by timestamp. Comparing by position is right only while both pair the same frames, which the PTS warning checks from Mirage's side; FFmpeg's log has no PTS. PTS pairing in Mirage waits for the owner (§1.4, D-007).
  - With different frame counts the two sides haven't scored the same frames, so the pair can't pass. The reports flag it in capitals.
  - FFmpeg's libvmaf log gives scores with 6 decimals (for example `eval/baseline/diagnostics/ffmpeg_libvmaf_gear2_vs_gear5_first300.json`), while `mirage_vmaf` writes full precision, so differences below that resolution mean nothing.
  - The threshold rule is D-019's. The work order states the target as a per-frame difference "< 0.01"; the two differ only for a frame at exactly 0.01.
- **Who**: agent (Claude)
- **Date**: 2026-10-23
- **Status**: confirmed by the owner (2026-10-23, D-033)

### P-010 The delta tool's diagnostic relabel variant

- **Choice**: with `--diagnostic-relabel`, FFmpeg's distorted input gets `setparams` before its scale filter, setting `colorspace` and `range` to the reference's values for each of the two tags that differs between the inputs in ffprobe's stream parameters. FFmpeg's scale filter then has nothing to convert but the size. Mirage's side doesn't change. A tag the reference lacks isn't relabeled, with a warning. The reports call the variant a diagnostic, not the §5 comparison.
- **Alternatives**
  - Relabel the color space only.
  - Take the tags from `mirage_vmaf`'s report, or from FFmpeg's log.
  - Relabel the reference instead.
- **Rationale**
  - It leaves FFmpeg's color conversion as the only difference between a plain run and this one, so the two runs side by side show what the conversion changes.
  - The range is included because D-016 covers the matrix and the range, and FFmpeg's scale filter states both in its log. No bipbop 16x9 rung differs in range (`eval/baseline/diagnostics/ffprobe_rungs.txt`), so for those pairs only `colorspace` is set.
  - ffprobe's tags are the stream parameters, the same values as Phase 0's `ffprobe_rungs.txt` and `mirage_vmaf`'s input fields (P-006). The report warns if FFmpeg's filter graph inputs show other tags.
- **Who**: agent (Claude)
- **Date**: 2026-10-23
- **Status**: confirmed by the owner (2026-10-23, D-033)

### P-011 What a delta run records

- **Choice**
  - Every command it runs, in the pair's `cmd.txt` and the run's `run.cmd.txt`, with the programs shown as `<mirage_vmaf>`, `<ffmpeg>` and `<ffprobe>`. The programs run in the pair's directory with relative output paths.
  - Local paths in all outputs replaced by `<out_dir>`, `<repo>`, `<home>` and `<tmp>`, with the number of replacements per file in `delta.json`. A path that would still show local details, such as a pairs file elsewhere, appears as a placeholder only. Finally all outputs, logs decompressed, are searched for the home, temporary, output and repository paths, the system's temporary directory, the user name and the host name; a find ends the run with exit status 3.
  - Both programs' stderr logs, always xz-compressed, and their JSON outputs when larger than 1 MiB, as full-length runs make them. Empty outputs aren't kept.
  - `environment.txt`: git HEAD and `git status --porcelain` at the start and end of the run; OS, CPU, kernel, Python; `ffmpeg -version`, `ffprobe -version`; the libvmaf library FFmpeg's libavfilter links and the Homebrew package version in its real path; `mirage_vmaf`'s path, SHA-256, size, linked libvmaf and the first line of its `--help`.
  - `SHA256SUMS` over every file.
  - One scoring process at a time unless `--jobs` says more; each is stopped after `--timeout` seconds, 6 hours by default, the alarm of the Phase 0 run (`eval/baseline/README.md`).
- **Alternatives**
  - Absolute paths in the outputs.
  - Uncompressed logs, or compressing only large ones.
  - JSON outputs uncompressed whatever their size.
  - No final search of the outputs.
- **Rationale**
  - Local paths and personal details stay out of the repository (D-013, D-014), and the placeholders keep the commands readable.
  - Committed measurements must come from a citable commit (P-001): the git state and the program's SHA-256 tie the outputs to one.
  - The search catches anything the placeholders miss, such as a path an input or a program prints.
- **Who**: agent (Claude)
- **Date**: 2026-10-23
- **Status**: confirmed by the owner (2026-10-23, D-033)

### P-012 The diagnosis before D-016: first 300 frames, plain and relabeled

- **Choice**
  - Before Mirage converts color (D-016), run `eval/consistency/run_delta.sh --frames 300` twice on the four pairs of D-018: plain, and with `--diagnostic-relabel` (P-010). The outputs are in `eval/consistency/diag-before-300/plain/` and `relabel/`, with `build.txt` and `checks.txt` beside them.
  - The `mirage_vmaf` is the release build in the main working tree, at commit `ff98a13`, after `cmake --build --preset macos-release --target mirage_vmaf` reported no work to do. Its sources haven't changed since `83c8ed6`, at which it was built (`build.txt`).
  - One scoring process at a time, with the inputs fetched from Apple's CDN in each run rather than from a local copy.
- **Alternatives**
  - Every frame now, which is D-018's input for the committed report. Phase 0's full-length run of the existing scorer over the ladder took 3172.96 s of wall time (`eval/baseline/bipbop16x9/time_l.txt`), with FFmpeg's side on top of that.
  - Fewer frames, such as 30.
  - A build in a clean worktree, as P-001 did.
- **Rationale**
  - 300 frames are the range of Phase 0's diagnostic comparison (P-005), so both sides could be checked against Phase 0's outputs (`checks.txt`). At 30000/1001 fps they run into the second segment (P-005).
  - Short enough to rerun while D-016 is implemented. The committed §5 report remains the full-length one of D-018, after D-016.
  - The main working tree was clean and at HEAD, and ninja's no-op shows the binary is up to date with it, so the outputs rest on a committed, clean tree, as P-001's did, without fetching every dependency again for a worktree.
- **Who**: agent (Claude)
- **Date**: 2026-10-23
- **Status**: confirmed by the owner (2026-10-23, D-033)

### P-013 The color tag cases: synthetic clips, scored before and after D-016

- **Choice**
  - `eval/consistency/color_cases.py` makes clips of FFmpeg's `testsrc2` pattern: references at 1920x1080, distorted inputs scaled to 640x360, 10 frames at 30000/1001 fps, 8-bit yuv420p, uncompressed in Matroska, each given its tags with `setparams`. ffprobe reads every clip's tags back, and the MD5 of the decoded frames is the same for all clips of one size, so the cases differ only in their tags (`eval/consistency/color-cases-before/clips.txt`).
  - 18 cases that FFmpeg's §5 graph scores: matrices (different, equal, missing on either input or both, two names of BT.601, a BT.2020 reference), ranges (full on either input, missing on either input), both at once, and tags FFmpeg leaves alone (primaries and transfer, chroma siting, interlacing). 2 cases it refuses: a YCgCo matrix on either input.
  - Both sets go through `run_delta.sh --frames 10` in separate runs, with `TMPDIR` set to the directory that holds the clips, so that their paths show as `<tmp>`. Before D-016 with the `mirage_vmaf` built at `83c8ed6` (`color-cases-before/`); after it with the new one, on the same clips, their MD5s checked again (`color-cases-after/`).
  - The FFmpeg 8.1.1 sources (`ffmpeg-8.1.1.tar.xz` from ffmpeg.org, checked against the SHA-256 in Homebrew's ffmpeg-full formula) were read to explain the logs. The evidence is the logs.
- **Alternatives**
  - `setparams` on the bipbop streams inside FFmpeg's graph. That sets the tags the scale filter sees, but bypasses what FFmpeg's buffer source does with an untagged stream (for a missing range tag it also offers limited range), and `mirage_vmaf` would still see the streams' real tags.
  - H.264 clips encoded without color tags.
  - Reading the sources only, without runs.
- **Rationale**
  - With the same pixels in every case, the tags are the only difference between cases, so a difference in the scores comes from the conversion.
  - Files that carry the tags, or none, reach both programs the way decoded streams do, through FFmpeg's buffer source on FFmpeg's side.
  - Generated clips need no network, come out the same on every run of the same FFmpeg, and both sides score them in seconds.
- **Limits**: 8-bit yuv420p at two sizes only, the libvmaf graph of the §5 comparison only, and FFmpeg 8.1.1 only; another FFmpeg version may negotiate differently.
- **Who**: agent (Claude)
- **Date**: 2026-10-23
- **Status**: confirmed by the owner (2026-10-23, D-033)

### P-014 How Mirage converts the distorted frames (D-016)

- **Choice**
  - The distorted frames go through `sws_scale_frame()`, the call FFmpeg's scale filter makes, with a context from `sws_alloc_context()` given the bilinear flag, and with the scale filter's handling of the frames under its default options: the input frame loses its chroma location and its interlaced flag, and the output frame gets the input's properties and side data, then the negotiated matrix and range (`src/VMAFColor.h`). The reference frames keep the `sws_scale()` call they had, which converts only the pixel format.
  - The tags come from the decoded frames, pair by pair: the distorted frame's own tags, and the target that `vmafcolor::target()` derives from the reference frame's and the distorted frame's tags by FFmpeg's negotiation rules (`eval/consistency/README.md`, on `color-cases-before/`).
  - One swscale thread for the distorted frames. FFmpeg's scale filter uses the filter graph's threads, by default as many as `ffmpeg -lavfi` finds CPUs.
  - An input whose matrix libswscale has no coefficients for (`sws_test_colorspace()`) ends the analysis with an error, so `mirage_vmaf` writes no report and exits with status 1 (P-006).
  - The report's `dis_conversion` lists each distinct conversion once, with the pairs it applied to and whether swscale changed the matrix or the range in the pixels, decided as swscale decides it: different `sws_getCoefficients()` tables, full range on one side only.
  - `tests/test_vmaf_color.cpp` runs the §5 graph through libavfilter on generated frames and compares the bytes; it is skipped where libavfilter has no libvmaf filter.
- **Alternatives**
  - The legacy `sws_getContext()` with `sws_setColorspaceDetails()`: the same conversion inside swscale, but the scale filter's frame handling (chroma location, interlacing, side data) would have to be imitated by hand.
  - Mirage's own conversion matrices, which would not produce FFmpeg's bytes.
  - Tags from the decoders' stream parameters (P-006's input fields), or fixed at the first pair, as FFmpeg configures its graph from each input's first frame.
  - As many swscale threads as FFmpeg's scale filter uses.
  - For a matrix libswscale lacks: score without conversion, with a warning, as before D-016.
- **Rationale**
  - The same library call with the same parameters is how Mirage gets FFmpeg's bytes, not merely close values. `tests/test_vmaf_color.cpp` checks all three planes, with libavfilter on its default threads and Mirage on one.
  - Tags taken pair by pair are the streams' tags while those don't change, and follow a change as FFmpeg does, since `ffmpeg` reconfigures its filter graph when a frame's tags change. In every committed run they don't change (each `dis_conversion` has one entry).
  - FFmpeg refuses such a pair, so there is no FFmpeg score to match; an error says so, where a score would match nothing.
  - One thread keeps the GUI's background analysis light, and the comparison test shows the bytes do not depend on it.
- **Who**: agent (Claude)
- **Date**: 2026-10-23
- **Status**: confirmed by the owner (2026-10-23, D-033); D-021 confirms the untagged rule and the refusal

### P-015 The checks after D-016: 300 frames of four rungs, plain, and the color tag cases again

- **Choice**
  - Build the release `mirage_vmaf` in the main working tree at a clean HEAD, `5263061`, as P-012 did; `eval/consistency/diag-after-300/build.txt` records the build's output, a second build with nothing to do, and the SHA-256.
  - Run `run_delta.sh --frames 300` on the four pairs of D-018 with plain FFmpeg (`diag-after-300/plain/`), and the color tag cases again with the same program (`color-cases-after/`, P-013).
  - Afterwards, `checks.txt` compares both sides at the 6 decimals of FFmpeg's log, Mirage's scores with those before D-016 at full precision, and FFmpeg's side with that of the run before D-016, and lists the conversions.
  - The delta tool shows `mirage_vmaf`'s `dis_conversion` next to the lines of FFmpeg's scale filter, and warns when their tags differ; a warning, not a failure, like the other checks of P-009.
- **Alternatives**
  - A build in a clean worktree, as P-001 and P-007 did.
  - The full-length run of D-018 now.
  - Fail a pair when the two sides' conversions differ.
- **Rationale**
  - 300 frames are the range of the diagnosis before D-016 (P-012), so the two runs compare frame by frame. The full-length report remains D-018's acceptance output.
  - The main working tree was clean and at the commit the run records, and the build log shows what was rebuilt.
  - A difference in the conversions shows in the scores anyway; the warning names its likely cause.
- **Who**: agent (Claude)
- **Date**: 2026-10-23
- **Status**: confirmed by the owner (2026-10-23, D-033)

### P-016 The scaler and model measurements: 300 frames, both sides, one setting changed at a time

- **Choice**
  - Build the release `mirage_vmaf` in the main working tree at a clean HEAD, `8cc06a7`, as P-015 did; `eval/consistency/scalers-300/build.txt` records it, and `models-300/build.txt` is the same record.
  - D-003: `run_delta.sh --frames 300` on the four pairs of D-018, plain FFmpeg, once with each scaler of work order §1.3, `--scaler bilinear`, `bicubic` and `lanczos`, which `run_delta.sh` gives both sides (`eval/consistency/scalers-300/`). Lanczos is included because the work order lists it and it costs one more run of the same kind.
  - Work order §1.1: the same on one pair, gear2 against gear5 (`pairs/bipbop16x9_gear2.txt`), bilinear, once with each built-in model the work order names, `--model vmaf_v0.6.1`, `vmaf_v0.6.1neg` and `vmaf_4k_v0.6.1`, and once with `--model-file` and the libvmaf package's `vmaf_v0.6.1.json` (`eval/consistency/models-300/`).
  - Commit the runs, then make the comparisons and checks from the clean tree: `compare_runs.py` against the bilinear run and against the vmaf_v0.6.1 run (`scaler_effect.*`, `model_effect.*`), and `checks.txt` in each directory, each command with its output.
  - One check run of FFmpeg's scale filter without `flags=`, on FFmpeg's own test pattern, for which scaler it then uses (`eval/consistency/ffmpeg-scale-default/checks.txt`); and FFmpeg's description of its libvmaf filter, with a run on inputs of different sizes (`eval/consistency/ffmpeg-libvmaf-filter/checks.txt`).
  - The inputs are fetched from Apple's CDN in every run, as in P-012; no local mirror.
- **Alternatives**
  - Every frame, D-018's length, for the scaler runs.
  - The model runs on all four pairs.
  - The scalers measured on Mirage's side only, against Phase 0's bilinear FFmpeg outputs.
  - A build in a clean worktree, as P-001 and P-007 did.
- **Rationale**
  - 300 frames are the range of `diag-before-300/` and `diag-after-300/`, so the bilinear run can be checked frame by frame against them (`scalers-300/checks.txt`, check 4). The full-length §5 report of D-018 is a separate run.
  - D-003 asks for each scaler on both sides; with both, a scaler's effect on the scores and a disagreement between the tools can't be confused.
  - §1.1's acceptance needs observable differences and the model identifier, which one pair shows; the model file run shows `--model-file` and its SHA-256 on a file whose content is a built-in model's.
  - The main working tree was clean and at the commit every run records, as in P-012 and P-015.
- **Limits**: bipbop's rungs were rendered separately (D-011), so the size of a scaler's or model's effect on a ladder encoded from one source isn't measured here.
- **Who**: agent (Claude)
- **Date**: 2026-10-23
- **Status**: confirmed by the owner (2026-10-23, D-033)

### P-017 How mirage_vmaf takes the scaler and the model, and what its report says about them

- **Choice**
  - `--scaler NAME` takes the three scalers of work order §1.3 by the names FFmpeg's scale filter takes in `flags=`: `bilinear`, `bicubic`, `lanczos`. It sets the swscale flags of the distorted frames' scaler only, with swscale's default parameters for that scaler; the reference keeps the flags of its pixel format conversion. Without `--scaler` the scaler is bilinear, as before (D-003).
  - `--model NAME` takes any built-in model of the linked libvmaf by its version, and libvmaf says which it has: an unknown name ends the run with status 1 and no report (P-006). `--help` lists the work order's three. `--model-file FILE` loads a libvmaf model file instead; the two exclude each other. Without either the model is vmaf_v0.6.1, as before (D-004).
  - The report names the model by `model` (the version, or the file's path as given), `model_source` (`built-in` or `file`) and `model_sha256` (SHA-256 of the file's contents, read right before libvmaf reads it; `null` for a built-in model). The analyzer records them, so the GUI's results have them too.
  - The report's `reference_mode` is `explicit-pair`: `mirage_vmaf` scores the one pair its command line names, and doesn't know whether that reference is a ladder's top rung or a mezzanine.
  - `run_delta.sh --model-file FILE` gives FFmpeg `model=path=FILE` and `mirage_vmaf` `--model-file FILE`, and fails a pair unless the report has `model_source` `file` and the SHA-256 the tool computes; a path with characters that mean something in a filter graph, or white space, is refused before anything runs. For D-006, every pair report states both sides' libvmaf package versions and run time versions, and the run's report FFmpeg's run time version next to its package version.
- **Alternatives**
  - `--scaler` for the reference's conversion too, or other swscale algorithms.
  - A fixed list of model names checked by the command line.
  - One `--model` option that takes a name or a path.
  - The model file's SHA-256 computed by `mirage_vmaf` rather than recorded by the analyzer.
  - `reference_mode` left out until §7's schema, or a `--reference-mode` option with which the user declares `top-rung` or `mezzanine`.
- **Rationale**
  - FFmpeg's `flags=` names make the two sides' settings the same words, which `run_delta.sh` passes on unchanged. The reference keeps its size; in the §5 graph its format conversion isn't the scale filter that `flags=` sets, so applying `--scaler` to it wouldn't match FFmpeg either. Every reference so far is yuv420p and kept at its own size, so its conversion has no format or size to change; what the flags do to a reference in another format belongs to #5.
  - Which built-in models a libvmaf has depends on how it was built, so libvmaf is the one to ask; FFmpeg's libvmaf filter has `model=version=` and `model=path=` too.
  - A path doesn't identify a file's contents; the SHA-256 does, and `models-300/checks.txt` (check 4) shows it is the value `shasum -a 256` computes.
  - Work order §1.2 asks every output for a `reference_mode`. Its two values describe how a ladder's reference is chosen; for a pair given by hand neither is known. The work order's §7 lists only `mezzanine` and `top-rung`, which is a difference the owner decides.
- **Who**: agent (Claude)
- **Date**: 2026-10-23
- **Status**: confirmed by the owner (2026-10-23, D-033)

### P-018 The pooling measurement: candidate definitions on per-frame scores already committed

- **Choice**
  - `eval/pooling/pooling.py` computes, without changing Mirage's pooling (#6), on the full-length per-frame scores of Phase 0's baseline (`eval/baseline/bipbop16x9/report.vmaf.json`, 4 decimals) and on both sides of `eval/consistency/diag-after-300/plain`: the minimum and where it falls, the first frame's score and the minimum without the first frame; p1, p5, p10, p25 and p50 by the analyzer's current rule (`sorted[floor(n*p/100)]`), by nearest rank, and by linear interpolation (Hyndman and Fan's definition 7); the harmonic mean as `n / sum(1 / (x + 1)) - 1` and as `n / sum(1 / x)`; and, from FFmpeg's logs, libvmaf's own pooled values and the first frame's motion features.
  - It checks its own reading: the analyzer's recorded `vmaf_p5` against the current rule, libvmaf's harmonic mean against both forms, and the recorded minima. The outputs are in `eval/pooling/bipbop16x9/`, made from a clean tree, with the inputs' SHA-256.
- **Alternatives**
  - Wait for the full-length §5 run of D-018, whose scores are all after D-016.
  - More percentile definitions, such as Hyndman and Fan's definition 6.
  - Add libvmaf's harmonic mean to `mirage_vmaf`'s report now.
- **Rationale**
  - The baseline has full-length series, which show how much the definitions differ on long runs, and `diag-after-300/` has full precision and libvmaf's harmonic mean in FFmpeg's logs. The baseline's scores of 640x360 and 416x234 are from before D-016; the definitions are applied to them only as series (`eval/pooling/README.md`). The script runs on D-018's run unchanged once it is committed.
  - The three definitions are the current one, the textbook nearest rank, and the interpolation that common analysis tools use by default (NumPy's `percentile`, R's `quantile`).
  - Any new pooled value in the report would pick a definition, which is #6.
- **Who**: agent (Claude)
- **Date**: 2026-10-23
- **Status**: confirmed by the owner (2026-10-23, D-033)

### P-019 Not yet in mirage_vmaf: ladder scoring and a config file

- **Choice**: `mirage_vmaf` still scores one pair. It gets neither a ladder mode (work order §1.2: the top rung of a master playlist by default, D-002, or a mezzanine) nor a config file (the work order's engineering constraints). `docs/PHASE1_DECISIONS_PENDING.md` describes both as pending items.
- **Alternatives**
  - A ladder mode now, with the player's current behavior: every `EXT-X-STREAM-INF` entry but the top one, audio-only and repeated playlists included, as `start_manifest()` does.
  - A config file now, in a format of the agent's choosing.
- **Rationale**
  - A ladder mode could be built without touching the player and without new dependencies (`ManifestParser` and pugixml are in the tree), but it needs choices that are the owner's or §2's: which entries are scored (audio-only entries, entries that share a playlist, equal bandwidths), what a failed rung does to the run and its exit status given P-006, and how one report holds several pairs and keeps the two reference modes apart before §7's schema exists. Its acceptance, both modes on one ladder, also needs a ladder with a mezzanine, which waits for D-011's clips.
  - The config file's format is the owner's to choose (`docs/PHASE1_DECISIONS_PENDING.md`).
- **Who**: agent (Claude)
- **Date**: 2026-10-23
- **Status**: confirmed by the owner (2026-10-23, D-033); D-029 and D-030 decide the ladder scoring and the config file

### P-020 The LICENSE text, and where it was checked

- **Choice**
  - `LICENSE` is the GNU General Public License, version 3, 29 June 2007, in the revision with `https` web addresses, copied from the `COPYING` file of Homebrew's GNU m4 package.
  - It is checked against every GPLv3 text that the Homebrew packages on the machine ship: byte for byte the same as those of GnuTLS, libidn2, libtasn1, libunistring and XZ Utils as well as m4's; the texts of FFmpeg, GMP, readline and siege are an older revision that differs from it in four web addresses, and gettext's differs in one (`eval/build_check/macos-2026-10-23-6a6661f.txt`, "LICENSE", with the `diff`s).
  - `README.md` states `GPL-3.0-or-later` and points to `LICENSE` (D-008), because the license text alone doesn't say "or any later version".
- **Alternatives**
  - FFmpeg's `COPYING.GPLv3`, the older revision with `http` addresses and the same terms.
  - The text downloaded from gnu.org.
  - A license notice with an SPDX identifier at the top of every source file as well.
- **Rationale**
  - It is the revision most of the copies on the machine share: 6 of the 12 GPLv3 texts in the record, shipped by six different upstream projects, are byte for byte `LICENSE`. That checks the text against independent copies without fetching anything.
  - Notices in every source file touch every file of the player, and the work order asks only for the license file; that is left to the owner.
- **Who**: agent (Claude)
- **Date**: 2026-10-23
- **Status**: confirmed by the owner (2026-10-23, D-033). Whether legal or the company's open-source process has to confirm the license remains D-008's open question.

### P-021 How the FetchContent dependencies and the glad venv are pinned

- **Choice**
  - miniaudio and stb, which followed their `master` branch, are pinned by full commit hash to the commits the Phase 0 build fetched (`eval/baseline/environment.txt`): miniaudio `9634bedb5b5a2ca38c1ee7108a9358a4e233f14d`, stb `a7d4c2175630e1ea5b6f8dd00ab96fed0b97b96d`.
  - glad, pugixml, Catch2, Dear ImGui and nativefiledialog-extended keep their release tags. In both build checks each tag fetched the commit Phase 0 fetched (`eval/build_check/macos-2026-10-23.txt`, `macos-2026-10-23-6a6661f.txt`).
  - The glad venv of `docs/BUILD.md` step 3 and of `run_build_check.sh` installs `markupsafe==3.0.4` with `jinja2==3.1.6`: the version pip chose in the first build check.
- **Alternatives**
  - Pin the five tagged dependencies by commit hash as well, with the tag in a comment.
  - miniaudio by its tag `0.11.25`, which names the same commit (`macos-2026-10-23-6a6661f.txt`).
  - stb at `003501f6d7a8668ce8b6d875e34dd97ad0d5d5b5`, the commit the first build check and the main working tree's builds of Phase 1 fetched; it differs from the pinned one only in stb's `CONTRIBUTING.md` (the same record).
  - Copy the two single-header libraries into the repository.
  - Leave MarkupSafe to pip.
- **Rationale**
  - The commits of Phase 0's build are the ones a committed record names for the baseline; a hash can't be moved the way a tag or branch can.
  - Release tags say which version a dependency is, and the records show what they named when each build ran, so a moved tag would show in the next build check.
  - No committed score depends on either pin: `mirage_vmaf` compiles neither miniaudio nor stb (`CMakeLists.txt`), and the release `mirage_vmaf` built after the pins has the SHA-256 of the one that made the scaler and model runs (`macos-2026-10-23-6a6661f.txt`, `eval/consistency/scalers-300/build.txt`).
  - With MarkupSafe named, the venv has exactly the packages of both build checks.
- **Who**: agent (Claude)
- **Date**: 2026-10-23
- **Status**: confirmed by the owner (2026-10-23, D-033)

### P-022 The §8 build check: the clean worktree of 6a6661f, and what it stands for

- **Choice**
  - `eval/build_check/run_build_check.sh` (P-007), extended to record the dependency pins and what was fetched, the files glad generates, the SHA-256 of `mirage_vmaf`, how `LICENSE` compares with Homebrew's GPLv3 texts, and the help of `brew pin` and `brew extract`; run on a clean worktree of `6a6661f`, the commit after the pins and the `docs/BUILD.md` update, with the steps of `docs/BUILD.md`: both presets, first with the default Python, then with the venv (`eval/build_check/macos-2026-10-23-6a6661f.txt`).
  - `docs/BUILD.md` and `eval/build_check/README.md` cite the record, and say that a clean worktree on a machine that has the Homebrew packages only approximates the clean machine of §8's acceptance.
- **Alternatives**
  - A new macOS user account, a virtual machine or a hosted CI runner, starting without the Homebrew packages.
  - Following `README.md`'s quick start on its own as well.
- **Rationale**
  - Installing or removing Homebrew packages changes the owner's machine, and a hosted runner needs the repository pushed; the worktree still fetches every FetchContent dependency anew and builds nothing uncommitted (P-001, P-007).
  - The README's quick start (`macos-debug`, default Python) runs the glad step at which the record's default-Python build of the release preset stops on this machine; the README points to `docs/BUILD.md` for the rest.
- **Limits**: one machine, with its Homebrew packages, Xcode Command Line Tools and network; the player's window wasn't opened.
- **Who**: agent (Claude)
- **Date**: 2026-10-23
- **Status**: confirmed by the owner (2026-10-23, D-033)

### P-023 The stream list and its fetch: playlists only, no media kept

- **Choice**
  - `eval/streams.md` lists bipbop 16x9, which every committed run used, and Apple's advanced TS sample, which P-002 considered, with only what committed files say about them.
  - `eval/streams/fetch_streams.py` fetches each master playlist of `eval/streams/streams.txt` and every playlist its `EXT-X-STREAM-INF` entries name, keeps them with four response headers (`Last-Modified`, `ETag`, `Content-Length`, `Content-Type`), says whether each is byte for byte the copy Phase 0 kept in `eval/baseline/inputs/`, and with `--probe` records ffprobe's parameters of each video playlist's first video stream. No media is kept.
  - One run, `--probe`, from a clean tree at `a1dec9f` (`eval/streams/fetched-2026-10-23/`).
- **Alternatives**
  - Mirror the media too (for example `ffmpeg -c copy`), for runs without network.
  - Keep every response header.
  - Also fetch the audio, subtitle and I-frame playlists.
  - List the DASH-IF and Unified Streaming streams the work order names, unexamined.
- **Rationale**
  - Every committed run read the streams from Apple's CDN (P-012, P-016); scoring a local copy instead would first need a check, on one pair, that it scores exactly as the URLs do, which no run needed.
  - The four headers identify the content; the others name CDN edge servers and request times.
  - The video playlists are what the scorers read; the advanced sample's URL, its streams' parameters and its playlists' segments were in no committed file before.
  - A stream nobody examined has no committed property to list.
- **Who**: agent (Claude)
- **Date**: 2026-10-23
- **Status**: confirmed by the owner (2026-10-23, D-033)

### P-024 eval/run_all.sh: what it reruns, with which program, and what "as committed" means

- **Choice**
  - `eval/run_all.sh` reruns every committed Phase 1 measurement into a new directory outside the repository: the stream fetch, the color tag clips, the §5 runs before and after D-016, the scaler and model runs with their `compare_runs.py` summaries, the two FFmpeg default records, and the pooling measurement on the rerun of `diag-after-300`. Each `run_delta.sh` run gets the options its committed `run.cmd.txt` records, which `eval/tests/test_run_all.py` checks, together with a test that fails when a committed run has no step.
  - The runs made before D-016 use the `mirage_vmaf` of `83c8ed6`, the commit their `build.txt` names; all the others use that of the repository's HEAD. Unless given, each is built in a temporary worktree of its commit, release preset, only the `mirage_vmaf` target.
  - It compares the rerun with the committed outputs: Mirage's per-frame scores at full precision and every libvmaf metric of FFmpeg's log, frame by frame, and each pair's and run's verdict; the pairs of `compare_runs.py`'s JSON, its `settings` left out because they name a model file by its path; the series and skipped entries of `pooling.py`'s JSON; every playlist's SHA-256 and every probed stream's parameters; `clips.txt` as text; and the FFmpeg records' outputs, heap addresses in FFmpeg's error lines left out. It writes `run_all.md` and `rerun_check.md` (with JSON), and fails when anything differs.
  - The `checks.txt` of the committed run directories aren't rerun: they compare committed outputs with each other, and the comparison with the committed outputs covers the rerun. The build checks of `eval/build_check/` aren't part of it: they need their own empty directory and Python 3.13, and build everything.
  - One run from a clean tree, with both programs built by the script, verifies it (P-025).
- **Alternatives**
  - The after-D-016 runs with the programs they were made with, built at `5263061` and `8cc06a7`.
  - Leave the runs before D-016 out: only the current code makes paper data.
  - A plain shell script that reruns without comparing, or a comparison at the 6 decimals of FFmpeg's log only.
  - Rerun the commands of every `checks.txt` as well.
- **Rationale**
  - HEAD's `mirage_vmaf` is the program the paper's numbers will come from. The bilinear run of `scalers-300`, made with the program built at `8cc06a7`, has the scores of `diag-after-300`, made at `5263061`, at full precision on every frame (`eval/consistency/scalers-300/checks.txt`, check 4), so one current program can reproduce all the runs after D-016.
  - The runs before D-016 are part of the committed evidence for D-016, and only the code that made them can reproduce them.
  - Comparing at full precision shows whether the rerun reproduces the committed outputs exactly, not only within D-019's threshold.
- **Who**: agent (Claude)
- **Date**: 2026-10-23
- **Status**: confirmed by the owner (2026-10-23, D-033)

### P-025 The verification run of eval/run_all.sh, and what of it is committed

- **Choice**
  - One run of `eval/run_all.sh` with no program given, so that it built both from their commits, from a clean tree at `e2169f5`, with its output directory and `TMPDIR` in a scratch directory outside the repository.
  - Committed in `eval/run_all/2026-10-23/`: `run_all.md` and `.json`, `rerun_check.md` and `.json`, each build's `build.txt` and logs, and the output of every command, with a `SHA256SUMS`. Not committed: the rerun outputs and the two programs.
  - Two earlier runs aren't cited: the first's configure logs showed the temporary worktree's path in the form CMake gives check variables, and the second kept its build records in a directory `.gitignore` leaves out. Both were fixed before this run (`cf27231`, `e2169f5`).
- **Alternatives**
  - Commit the rerun outputs too.
  - Run with the programs already built in the main working tree.
- **Rationale**
  - The record says what was rerun, with which programs, how it compared and how long it took; the rerun outputs would duplicate the committed ones wherever they match, which the record says they all do, and most of their size is the color cases' uncompressed clips.
  - Building inside the run shows both programs come from commits, and their SHA-256s can be compared with those of the committed runs.
- **Result** (`eval/run_all/2026-10-23/rerun_check.md`, `run_all.md`): every step ran and everything compared is as committed. The program built from `83c8ed6` has the SHA-256 that the `build.txt` of `diag-before-300` and `color-cases-before` records, and the one built from HEAD that of `scalers-300` and `models-300`. 544.3 s of wall time, both builds included.
- **Who**: agent (Claude)
- **Date**: 2026-10-23
- **Status**: confirmed by the owner (2026-10-23, D-033)

### P-026 The full-length §5 run of D-018: every frame of the four pairs, four scoring processes at a time

- **Choice**
  - Build the release `mirage_vmaf` in the main working tree at a clean HEAD, `3650f83`, as P-015 and P-016 did. `eval/consistency/acceptance-full/build.txt` records the commit, the clean working tree, two builds that had nothing to do, and the program's SHA-256.
  - Run `eval/consistency/run_delta.sh` without `--frames` on the four pairs of D-018 with the defaults: plain FFmpeg, model vmaf_v0.6.1, scaler bilinear, 4 libvmaf threads, threshold 0.01 (D-019). With `--jobs 4`, four scoring processes run at a time, the two sides of two pairs (`acceptance-full/plain/`).
  - The inputs are fetched from Apple's CDN during the run, as in every committed run (P-012, P-016); no local mirror.
  - After committing the run, make `acceptance-full/checks.txt` from the clean tree, each command with its output: both sides at the 6 decimals of FFmpeg's log; the first 300 frames against `scalers-300/bilinear`, made by the same program with `--frames 300` and one process at a time; Mirage's scores against Phase 0's run of the player's analyzer at its 4 decimals; the conversions; the pairs' PTS; the checksums.
- **Alternatives**
  - `--jobs 1`, one scoring process at a time, as in every earlier committed run.
  - A build in a clean worktree, as P-007 and P-022 did.
  - A local mirror of the streams, scored once a run on one pair has shown that it scores as the URLs do.
- **Rationale**
  - How many processes run at once doesn't enter the scores: each side's libvmaf has its fixed 4 threads, and Mirage pairs frames in the order they are decoded and FFmpeg's libvmaf filter by their timestamps, neither by when they arrive; only the reports' wall times depend on the load. The run's first 300 frames have the scores of `scalers-300/bilinear`, made one process at a time (`checks.txt`, check 3).
  - The program has the SHA-256 of the one behind `scalers-300/` and `models-300/`, which builds of commits in clean worktrees reproduced (`eval/build_check/macos-2026-10-23-6a6661f.txt`, "Built programs"; `eval/run_all/2026-10-23/builds/head/build.txt`), and the main working tree was clean and at the commit the run records, as in P-012, P-015 and P-016.
  - D-018 names the streams. With a mirror, the report's inputs would be local files, and showing that a mirror scores as the URLs do takes a run on the URLs as well.
- **Who**: agent (Claude)
- **Date**: 2026-10-23
- **Status**: confirmed by the owner (2026-10-23, D-033)

### P-027 The full-length run in eval/run_all.sh, and the pooling definitions over every frame

- **Choice**
  - `eval/run_all.py` gets two steps (`8aca01a`): `acceptance-full`, which reruns `eval/consistency/acceptance-full/plain` with the options of its `run.cmd.txt` and HEAD's `mirage_vmaf` and compares it with the committed run as the other `run_delta.sh` steps do; and `pooling-full`, which runs `eval/pooling/pooling.py` on that rerun and compares it with `eval/pooling/acceptance-full/`. Both run by default; `--skip-full` leaves them out, as `--skip-before` leaves out the runs made before D-016. `--jobs` stays 1 by default.
  - `eval/pooling/acceptance-full/`: `pooling.py --delta-run eval/consistency/acceptance-full/plain`, made from the clean tree at `dfadf66` after the run was committed: P-018's measurement over every frame after D-016.
  - One run of the two steps verifies them, from a clean worktree of `e0beb49` rather than the main working tree, in which documents were committed while it ran; its record is committed as P-025's is (`eval/run_all/2026-10-23-full/`).
- **Alternatives**
  - Leave the full-length run out of `run_all.sh`, or rerun it only when an option asks for it.
  - Add the full-length run as a second source of `pooling/bipbop16x9/` instead of a directory of its own.
- **Rationale**
  - `run_all.sh` reruns every committed Phase 1 measurement (P-024), and its test fails for a committed run without a step. The full-length run is the §5 acceptance output, the one run that most needs to be reproducible.
  - Each side of each pair took longer than the whole `run_all.sh` run of 2026-10-23: from 1134.6 to 1396.7 s (the pairs' `delta.md` in `acceptance-full/plain/`), against 544.3 s (`eval/run_all/2026-10-23/run_all.md`). So rerunning the other steps alone should take one option, not a list of eleven steps.
  - A directory of its own leaves `pooling/bipbop16x9/` as committed, and each pooling step reruns from the outputs of the steps it needs.
- **Result** (`eval/run_all/2026-10-23-full/rerun_check.md`, `run_all.md`): one run, `eval/run_all.sh <out_dir> --only pooling-full --jobs 4` from a clean worktree of `e0beb49`, which built HEAD's `mirage_vmaf` itself, found everything of both steps as committed: every verdict, Mirage's per-frame scores at full precision, every libvmaf metric of FFmpeg's logs and every pooling series. The program had the SHA-256 of `acceptance-full/build.txt`. 2707.1 s of wall time, the build included.
- **Who**: agent (Claude)
- **Date**: 2026-10-23
- **Status**: confirmed by the owner (2026-10-23, D-033)

### P-028 The record of the unit test runs behind the Phase 1 PR description

- **Choice**
  - `eval/test_runs/macos-2026-10-23-8aca01a.txt`: from the clean main working tree at `8aca01a`, each command with its output and exit status: the changes to the C++ sources and CMake files since the build check at `6a6661f` (none), a debug build (nothing to do), whether the gitignored subtitle fixture is present, `mirage_tests '~[audio]'` in the form of `docs/BUILD.md` step 4 (a second run only if the first fails), and the four Python suites of `eval/`. The PR description quotes it.
- **Alternatives**
  - Paste the outputs into the PR description only.
  - A new build check in a clean worktree (P-022), whose record has the unit tests too.
- **Rationale**
  - Hard rule 5 of the work order has a PR's description show the actual output of its tests, and as a report its numbers come from committed outputs (hard rule 2).
  - The main working tree is where the measurements' programs were built. Its subtitle fixture, which `.gitignore` leaves out, lets that test pass there; the build check at `6a6661f`, whose C++ sources and CMake files are those of `8aca01a`, shows the one failure of a clean checkout (`docs/BUILD.md`, step 4).
- **Who**: agent (Claude)
- **Date**: 2026-10-23
- **Status**: confirmed by the owner (2026-10-23, D-033)

### P-029 The reference format cases: references that aren't yuv420p, scored before and after D-016

- **Choice**
  - `eval/consistency/color_cases.py --set formats` makes clips as P-013's are made, from FFmpeg's `testsrc2` pattern, 10 frames, references at 1920x1080 and distorted inputs at 640x360, tagged with `setparams`: references in yuv420p10le, yuv422p and yuv444p, losslessly in FFV1, and a full range reference losslessly in H.264 (libx264 with `-qp 0`), which FFmpeg's decoder gives as yuvj420p, each against a yuv420p distorted input with another matrix and with the same tags; a 10-bit and a full range H.264 distorted input against a yuv420p reference; and YCgCo on both inputs, as a refused case. The script checks every clip's tags and that all clips of one size made from one pixel format have the same pixels (`eval/consistency/format-cases-before/clips.txt`).
  - Both pairs files go through `run_delta.sh --frames 10`, with `TMPDIR` above the clips, from a clean worktree of `d993686`, twice: with the `mirage_vmaf` of `83c8ed6`, which converts no color (`eval/consistency/format-cases-before/`), and with that of `d993686` (`format-cases-after/`), each built in a new worktree of its commit, release preset, the `mirage_vmaf` target only (`build.txt`). `checks.txt` was made afterwards from the clean tree. `eval/run_all.sh` reruns them (steps `format-clips`, `format-cases-before`, `format-cases-after`).
- **Alternatives**
  - Real streams in these formats, such as a 10-bit HLS rung or a full range H.264 file; none is in the repository's stream list (`eval/streams.md`).
  - MJPEG for a yuvj420p reference, which is lossy.
  - More formats and tags: RGB, gray, 12-bit, 4:4:4 distorted inputs, distorted inputs without a range tag.
  - Only the current program, without a run before D-016.
  - The release build of the main working tree, as P-015, P-016 and P-026 did.
- **Rationale**
  - Lossless coding keeps the pattern's pixels, so within one pixel format the cases differ only in their tags, and the lossless H.264 clips decode to the bytes of the uncompressed yuv420p ones (the MD5s in `clips.txt`).
  - The run before D-016 shows what D-016's implementation changed for these references (`j01`, `d01`), which only the program of the other runs before D-016 can show.
  - New worktrees tie both programs to their commits; the program of `83c8ed6` has the SHA-256 of `diag-before-300/build.txt`. Running from a separate worktree kept the runs' git state clean while documents were edited in the main working tree.
- **Limits**: synthetic clips, 10 frames, and the §5 graph of FFmpeg 8.1.1 only; the formats and tags above only.
- **Who**: agent (Claude)
- **Date**: 2026-10-23
- **Status**: confirmed by the owner (2026-10-23, D-033)

### P-030 A warning for a reference that isn't yuv420p, and a corrected --help

- **Choice**
  - Until the owner decides the package "D-016: references that aren't yuv420p" (`docs/PHASE1_DECISIONS_PENDING.md`), the analyzer scores such pairs as before and records a warning in `VMAFResult::warnings` whenever the reference's decoder gives another pixel format than yuv420p (`vmafcolor::converts_reference()`), also logged as a warning. `mirage_vmaf`'s report has a `warnings` list, empty when there is none. The delta tool lists each warning of the report among its own, prefixed `mirage_vmaf: `; like those, it doesn't fail a pair (P-009). The player shows nothing new.
  - `mirage_vmaf --help` no longer says that the reference frame keeps its color: it keeps its size and color matrix, its conversion to yuv420p makes a yuvj420p reference limited range, and for a reference that isn't yuv420p FFmpeg's graph converts the reference instead.
- **Alternatives**
  - Refuse such pairs, as matrices libswscale lacks are refused (P-014).
  - No warning until the decision.
  - A narrower condition: only when the two inputs' tags differ, or when the reference is yuvj420p, the cases that fail in `eval/consistency/format-cases-after/`.
  - The warning in the player's VMAF panel as well.
- **Rationale**
  - Refusing would change what the player and `mirage_vmaf` do with such inputs, which is the owner's choice (option 3 of the package); the warning changes no score and no default, and keeps scores that can differ from FFmpeg's from passing silently.
  - The condition is the one under which FFmpeg's graph has to convert the reference's pixel format, its `format` filter taking yuv420p only; with a reference in each of four such formats, `tests/test_vmaf_color.cpp` shows the graph leaving the distorted frame's tags alone. The cases in which Mirage still agrees (`f04`, `f06`, `f08`) are synthetic, so "can differ" is what the evidence supports for any such reference.
  - The player's own code wasn't changed in Phase 1; a warning in its panel would be a change to its interface.
  - The help text has to say what the program does.
- **Who**: agent (Claude)
- **Date**: 2026-10-23
- **Status**: confirmed by the owner (2026-10-23, D-033); D-022 replaces the warning with FFmpeg's conversion of the reference once that is implemented

### P-031 Repeated runs of the intermittent Demuxer test, at the commit Phase 1 started from and at the branch's head

- **Choice**
  - Build `mirage_tests` of `37472fd`, the first commit of Phase 1, whose code is `main`'s (`a102e80`), and of `855a71b`, the branch's head when the runs were made, after which no commit changes C++ code, each in a new worktree of its commit, debug preset, the `mirage_tests` target only, configured with the glad venv of `docs/BUILD.md` step 3 as Python. Run `Demuxer: seamless video and audio switches on a local file` alone, with the alarm of `docs/BUILD.md` step 4, from each worktree, one run at a time, the two builds alternating, while nothing else scores or builds on the machine. Record each run's exit status and wall time, each failed assertion with its expansion, both builds' SHA-256, the miniaudio commit each fetched, and that the test and `src/Demuxer.*` don't differ between the two commits.
  - Two series: 150 runs of each build (`eval/test_runs/demuxer-switch-150-2026-10-23.txt`), then, because one failure in 150 at the head and none at the base couldn't tell the two builds apart, 500 more of each (`eval/test_runs/demuxer-switch-500-2026-10-23.txt`). Both are committed.
- **Alternatives**
  - No record, and the documents reduced to "reported as intermittent; no committed record".
  - The whole suite repeated, or runs in the main working tree.
  - One series only.
- **Rationale**
  - The documents said the test failed now and then on both commits, from runs whose outputs weren't committed; the owner's decision on the test needs a committed measurement.
  - The test and `src/Demuxer.*` are the same at both commits, so a difference between the builds would point at what else they link or at timing, not at the test's code.
  - Alternating the builds spreads any change in the machine's load over both; one run at a time, because the test writes its media file under a fixed name in the temporary directory.
- **Result** (the two records): of 150 runs of each build, none failed at `37472fd` and 1 at `855a71b`; of 500 more of each, 5 and 3. Every failure is one assertion, at line 441 or 491 of `tests/test_demuxer_switch.cpp`, and both lines failed at both commits.
- **Limits**: one machine and one kind of load. A few failures in some hundred runs only roughly bound a failure rate.
- **Who**: agent (Claude)
- **Date**: 2026-10-23
- **Status**: confirmed by the owner (2026-10-23, D-033)

### P-032 The records after the code changes of the review fixes: the unit tests, and a rerun of every measurement

- **Choice**
  - The unit test record of P-028 again, by the same commands, from the clean main working tree at `9855319`, after which no commit changes code or tests (`eval/test_runs/macos-2026-10-23-9855319.txt`). The PR description quotes it instead of the record at `8aca01a`.
  - `eval/run_all.sh` with no program given and `--jobs 4`, every step, the full-length ones included, from a new clean worktree of the same commit, with its output directory and `TMPDIR` outside the repository; its record is committed as P-025's and P-027's are (`eval/run_all/2026-10-23-fix/`).
- **Alternatives**
  - Keep citing the record at `8aca01a` and the earlier `run_all.sh` records, whose `mirage_vmaf` is the program before P-030's warning.
  - `--skip-full`, or `--jobs 1`.
- **Rationale**
  - P-030 changed `src/` and `tests/`, so the program at the head is not the one the committed runs after D-016 were made with; rerunning every committed measurement with it shows whether the change moved any score, and the PR's test record has to be of the code it merges.
  - `--jobs` doesn't enter the scores (P-026), and with 4 the full-length step takes about as long as in P-027's rerun.
- **Result** of the rerun (`eval/run_all/2026-10-23-fix/rerun_check.md`, `run_all.md`): every step ran, and everything compared is as committed. The program built from `9855319` has the SHA-256 of `eval/consistency/format-cases-after/build.txt`, and the one built from `83c8ed6` that of the runs before D-016. 2968.8 s of wall time, both builds included.
- **Result** of the unit tests (`eval/test_runs/macos-2026-10-23-9855319.txt`): `mirage_tests '~[audio]'` passed at the first run, 90866 assertions in 244 test cases, and the four Python suites passed, 20, 85, 7 and 16 tests.
- **Who**: agent (Claude)
- **Date**: 2026-10-23
- **Status**: confirmed by the owner (2026-10-23, D-033)

### P-033 How D-022 is implemented, and what remains of P-030's warning

- **Choice**
  - **The tags.** `vmafcolor::negotiated()` (`src/VMAFColor.h`) derives the color matrix and range that FFmpeg 8.1.1's libavfilter negotiates for both inputs of the §5 graph's libvmaf filter, from both frames' pixel formats and tags, as the FFmpeg 8.1.1 sources do it (`ffmpeg-8.1.1.tar.xz`, whose SHA-256 is the one in the installed ffmpeg-full formula; `libavfilter/buffersrc.c`, `formats.c`, `avfiltergraph.c`, `vf_scale.c`). A buffer source offers its frames' matrix and range, limited as well when the range is untagged, full range only for a yuvj format, and every matrix and range for a format that isn't plain YUV (RGB, gray, palette, XYZ, floating point). For a yuv420p reference the reference's own lists reach the libvmaf filter. For any other reference, the scale filter libavfilter inserts cuts the reference's lists off, and libavfilter reduces the shared lists to the distorted input's single entry, else the reference's, else unspecified. For a yuv420p reference the analyzer keeps `target()`, D-016's rule as implemented (D-021).
  - **The conversion.** A reference that isn't yuv420p goes through `vmafcolor::convert()`, the `sws_scale_frame()` call and frame handling of FFmpeg's scale filter, with a context from `sws_alloc_context()` given `SWS_BICUBIC` (`vmafcolor::kInsertedScaleFlags`, the inserted filter's `flags:0x00000004` in the logs of `eval/consistency/format-cases-before/`) and one thread, as the distorted frames' conversion has (P-014). A yuv420p reference keeps the plain copy it had. The distorted frames get the same tags, scaled with the chosen scaler.
  - **The report.** `ref_conversion` lists the reference's conversions in the form of `dis_conversion`, empty for a yuv420p reference. The delta tool shows it next to FFmpeg's scale filter lines and warns when its tags differ from those of the scale filters FFmpeg inserts (`auto_scale_N`), as it warns for the distorted frames (P-015).
  - **Where FFmpeg's negotiation and D-022's wording part.** D-022 leaves the distorted frames' color as it is. FFmpeg 8.1.1's graph does so whenever the distorted input's buffer source offers one matrix and one range, as in every committed case. For a distorted input without a range tag against a reference that has one, or is yuvj, both inputs get the reference's range, so a full range reference makes the distorted frames full range; for a distorted input in a format that isn't plain YUV, such as gray or RGB, both get the reference's matrix and range. The analyzer follows FFmpeg there too, as D-022's rationale, parity with plain FFmpeg, has it (the negotiation test in `tests/test_vmaf_color.cpp`). That departs from D-022's wording, and it is provisional until the owner decides between FFmpeg's negotiation and the wording for these inputs (`docs/PHASE1_DECISIONS_PENDING.md`, "A departure from a decision's wording"). The code has no switch for the wording: for these inputs it would first need the owner's definition, such as which matrix a reference gets against distorted frames that aren't YCbCr. No committed delta run has such an input (MEASUREMENT PENDING).
  - **The warning.** P-030's warning about a reference that isn't yuv420p is gone. The analyzer warns instead, once per input, when frames it converts, the distorted frames always and the reference when it isn't yuv420p, are in a pixel format outside `vmafcolor::verified_formats()`: the formats that `tests/test_vmaf_color.cpp` compares byte for byte with the graph run through libavfilter on its default threads, as reference and as distorted input, against tagged, untagged and full range inputs. NV12 and NV21 are left out: with a change of matrix, libswscale 9.5 converts them differently on four threads than on one (the same test), and FFmpeg's scale filters run on as many threads as `ffmpeg` finds CPUs. The player shows the warnings nowhere, as before.
  - **Kept as implemented (D-021).** For a yuv420p reference without a range tag and distorted frames tagged limited in a yuvj format or one that isn't plain YUV, `target()` keeps limited where FFmpeg's graph tags the frames unspecified. libswscale converts both alike, so the pixels are the same (`tests/test_vmaf_color.cpp`), and there is no warning; only `dis_conversion`'s `to` range differs from FFmpeg's scale filter line, which the delta tool would show as a warning.
- **Alternatives**
  - D-022's wording where FFmpeg changes the distorted frames' range or matrix: convert the reference to the distorted frames' tags as they are.
  - No warning at all; a warning only for formats that aren't plain YUV, which no committed delta run covers; refusing unverified formats.
  - As many swscale threads as FFmpeg's scale filters use, which might give NV12 and NV21 FFmpeg's bytes on the same machine (not measured).
  - `negotiated()` for a yuv420p reference too, which changes no pixel, only that tag.
- **Rationale**
  - The same library call with the same frames, tags and flags gives FFmpeg's bytes; the rule names the source files it comes from, and the test checks it against libavfilter for every combination of five kinds of pixel format on both inputs, with five tag sets on the reference and four on the distorted input.
  - A warning where the conversion is checked against FFmpeg's would say nothing; where it isn't checked, or is known to depend on the thread count, the scores can differ.
  - D-021 keeps a yuv420p reference's rules as implemented, and the difference there is a tag, not a pixel.
- **Limits**: the rule is FFmpeg 8.1.1's; synthetic frames in the test, and the committed runs' clips (P-034).
- **Who**: agent (Claude)
- **Date**: 2026-10-23
- **Status**: confirmed by the owner (2026-10-26, D-041); the behavior for the two kinds of distorted input under "Where FFmpeg's negotiation and D-022's wording part", which departs from D-022's wording, is decided by D-035

### P-034 The reference format cases after D-022, and how eval/run_all.sh reruns all three runs of them

- **Choice**
  - Build the release `mirage_vmaf` in a new worktree of `3ea0281`, the commit after the code of D-021, D-022 and the delta tool's changes, release preset, the `mirage_vmaf` target only, as P-029 did (`eval/consistency/format-cases-d022/build.txt`). From that worktree, make the clips with `color_cases.py --set formats` and run `run_delta.sh` on both pairs files with the options of `format-cases-after/`'s `run.cmd.txt`, `TMPDIR` above the clips (`format-cases-d022/main/`, `refused/`). `checks.txt` afterwards from the clean tree at `5135d58`.
  - `eval/run_all.sh`: a step `format-cases-d022` with HEAD's program; `format-cases-after` with the program of `d993686`, the commit its `build.txt` names (`BEFORE_D022`, `--mirage-vmaf-before-d022`), because HEAD's converts a reference that isn't yuv420p since D-022 and no longer reproduces those scores. The other runs made after D-016 keep HEAD's program and the options their `run.cmd.txt` records: their references are all yuv420p, which D-022 leaves as it was, so HEAD's program should reproduce them, and a rerun with it shows that. The runs before D-016 keep the program of `83c8ed6`.
- **Alternatives**
  - `format-cases-after` with HEAD's program, its rerun no longer as committed.
  - The program of `9855319`, which has `format-cases-after`'s SHA-256 too (`eval/run_all/2026-10-23-fix/rerun_check.md`), instead of `d993686`'s.
  - A build in the main working tree, as P-015 and P-016 did.
- **Rationale**
  - A new directory keeps the committed runs as records (hard rule of this work), and the same options and clips make the three runs compare case by case.
  - `d993686` is the commit the record itself names, as `83c8ed6` is for the runs before D-016.
- **Result** (`eval/consistency/format-cases-d022/checks.txt`): the clips are those of `format-cases-before` (check 2); every case of `main/` passes, every frame agreeing at the 6 decimals of FFmpeg's log (check 4); `j01` has its scores from before D-016 at full precision on all 10 frames (check 5); every report's `ref_conversion` has the tags of FFmpeg's `auto_scale_0` and its `dis_conversion` those of `Parsed_scale_1` (checks 3 and 6), and the delta reports have no warning (check 8); FFmpeg's side has every libvmaf metric of every frame of both earlier runs (check 7); both programs refuse YCgCo on both inputs (check 9).
- **Who**: agent (Claude)
- **Date**: 2026-10-23
- **Status**: confirmed by the owner (2026-10-26, D-041)

### P-035 The FFmpeg libraries' versions in mirage_vmaf's report (D-021)

- **Choice**
  - The report's `ffmpeg_libraries`, next to libvmaf's versions: libavutil, libavcodec, libavformat, libswscale and libavfilter, each with the version its `*_version()` function reports at run time, as `major.minor.micro` (`vmaf_ffmpeg_libraries()`). libswresample and libavdevice, which the analyzer doesn't use, are left out.
  - The delta tool reads the run-time column of `ffmpeg -version`'s library lines (`environment.txt`), shows both sides' versions of each library in the pair reports and both sets in the run report, and warns, without failing the pair, when a library that both sides name has other versions, as for libvmaf's versions (P-009).
- **Alternatives**
  - The versions the build compiled against as well; FFmpeg's version string (`av_version_info()`); every library the program links.
  - A failure when the versions differ.
- **Rationale**
  - D-021 names the run-time versions, libswscale and libavfilter among them; these five decode the inputs, convert the frames, and give the negotiation the analyzer follows.
  - Both sides link the same Homebrew libraries on the machine of the measurements, and a difference elsewhere is what the warning is for.
- **Who**: agent (Claude)
- **Date**: 2026-10-23
- **Status**: confirmed by the owner (2026-10-26, D-041)

### P-036 D-032's fixes in the tests and the analyzer

- **Choice**
  - `tests/TestTemp.h`: one directory per run of `mirage_tests`, made by `mkdtemp()` as `mirage_tests.XXXXXX` under the system's temporary directory on first use, and removed with its contents when the process exits normally. Every test that writes a file writes it there: the tests of `filehash`, `Demuxer` switching, `PipelineState`, HLS variants, scrub following, the network logger, subtitle selection, `VMAFReport` and `VMAFAnalyzer`.
  - The subtitle test writes its three cues to an SRT file in that directory and reads it back; data/ is left alone. The test is renamed `SidecarSubtitles — decodes an SRT file`.
  - The analyzer's decode context frees its demuxer, decoder and packet in its destructor, so every early return of `analyze_pair()` leaks nothing; a test scores an input that opens without a video stream and one whose FFV1 decoder rejects its extradata, on either side.
- **Alternatives**
  - A directory per test case; unique file names in the shared directory; Catch2 listeners for the cleanup.
  - Committing the SRT file with a `.gitignore` exception (the package's other options).
  - Closing both inputs before each early return instead of a destructor.
- **Rationale**
  - One directory per process is what makes two runs at the same time safe, and removing it at exit leaves nothing behind; a crash leaves it, under a name that says what it is.
  - A destructor covers early returns added later as well.
- **Who**: agent (Claude)
- **Date**: 2026-10-23
- **Status**: confirmed by the owner (2026-10-26, D-041)

### P-037 The rerun of the committed measurements after D-021, D-022 and D-032, and what of it is committed

- **Choice**
  - One run of `eval/run_all.sh --skip-full --jobs 4` with no program given, so that it built all three programs from their commits, from a new clean worktree of `5135d58`, the commit after this round's changes to the code and to the eval tooling, with its output directory and `TMPDIR` outside the repository. After `5135d58` the code changes in comments only (`efaa2ef`).
  - Committed in `eval/run_all/2026-10-23-d022/` as P-025's record is: `run_all.md` and `.json`, `rerun_check.md` and `.json`, the three builds' `build.txt` and logs, and the output of every command, with a `SHA256SUMS`.
- **Alternatives**
  - Every step, the two over every frame included, as P-032 did.
  - `--only` the steps of the reference format cases.
- **Rationale**
  - D-021, D-022 and D-032 must leave every committed run as it is: the runs with yuv420p references for HEAD's program, and the others for the programs that made them; a rerun of every step shows that, the two over every frame aside. Those are to be made again with the decided defaults (D-024), and the first 300 frames of `acceptance-full` have the scores of `scalers-300/bilinear` (`eval/consistency/acceptance-full/checks.txt`, check 3), which this run reruns.
- **Result** (`eval/run_all/2026-10-23-d022/rerun_check.md`, `run_all.md`): every step ran, and everything compared is as committed. The program built from `5135d58` has the SHA-256 of `eval/consistency/format-cases-d022/build.txt`, the one built from `d993686` that of `format-cases-after/build.txt`, and the one built from `83c8ed6` that of the runs before D-016. 521.0 s of wall time, the three builds included.
- **Who**: agent (Claude)
- **Date**: 2026-10-23
- **Status**: confirmed by the owner (2026-10-26, D-041)

### P-038 How D-024 is implemented, and how the runs made with bilinear stay reproducible

- **Choice**
  - `VMAFOptions::scaler` defaults to bicubic, so the player's analysis (`start()`, `start_manifest()`) and `mirage_vmaf` without `--scaler` scale the distorted frames with `SWS_BICUBIC`. `mirage_vmaf`'s command line takes the analyzer's default (`vmafcli::Args::scaler` is `VMAFOptions{}.scaler`), and `--help` says so. The reference keeps its own flags, as before (P-017, P-033).
  - `run_delta.sh`'s `--scaler` defaults to bicubic: FFmpeg's scale filter gets `flags=bicubic`, and a `mirage_vmaf` whose `--help` lists `--scaler` gets `--scaler bicubic`, the default included. A `mirage_vmaf` without the option, such as the one of `83c8ed6`, scores bilinear, so its runs fail with `SETTINGS MISMATCH` unless they name bilinear. `run.cmd.txt` records the scaler either way.
  - `eval/run_all.sh` gives every rerun the scaler its `run.cmd.txt` records, as it did; a test now checks that every delta step names its scaler, model and threads. Every committed run made before D-024 recorded the scaler it ran with, bilinear unless it named another, so the reruns keep it, `acceptance-full` included.
  - The command blocks of `eval/consistency/README.md` for the runs made before D-024 stay as they were run, with a note that those naming no scaler ran with bilinear, the default then.
  - In the delta tool's tests, FFmpeg's stand-in states the flags of its graph's `flags=`, and `mirage_vmaf`'s stand-in without `--scaler`, which stands for the programs before that option, is given `--scaler bilinear`.
- **Alternatives**
  - Leave `run_delta.sh`'s default at bilinear and name bicubic where wanted. D-024 makes bicubic the delta tool's default for both sides.
  - Give `mirage_vmaf` no `--scaler` when the scaler is the default, so that every run exercises its own default; the settings check would still catch a difference.
  - Add `--scaler bilinear` to the earlier runs' command blocks.
- **Rationale**
  - One default in one place, so the command line can't drift from the analyzer, the player's included.
  - A scaler given explicitly shows in every pair's `cmd.txt`; `mirage_vmaf`'s own default is checked directly instead (P-041).
  - The command blocks are records of how the runs were made, and each run's `run.cmd.txt` has its full command.
- **Who**: agent (Claude)
- **Date**: 2026-10-23
- **Status**: confirmed by the owner (2026-10-26, D-041)

### P-039 How D-027 is implemented: the pooled values from the per-frame scores

- **Choice**
  - `vmafpool::pool()` (`src/VMAFPool.h`) computes every pooled value from the per-frame scores:
    - the mean, the harmonic mean and the minimum with libvmaf's formulas, `sum / n`, `n / sum(1 / (x + 1)) - 1` and the smallest score, summed frame by frame in index order;
    - the minimum of frames 1 to n − 1 under the name `min_without_first_frame`, the name `eval/pooling/pooling.py` gives it, `null` for a pair of one frame;
    - p1, p5, p10, p25 and p50 by linear interpolation as `pooling.py`'s `linear` definition computes it: `h = (n − 1) p / 100`, `k = floor(h)`, the fraction the double nearest `((n − 1) p mod 100) / 100`, and the difference, the product and the sum each rounded on their own. `src/VMAFPool.cpp` is compiled with `-ffp-contract=off`: Apple clang fuses a multiplication and an addition into one rounding by default, which can change the last bit (`tests/test_vmaf_pool.cpp` has such a case).
  - The analyzer no longer asks libvmaf's `vmaf_score_pooled()` for the mean and the min. `VMAFResult::pooled` holds every value; `vmaf_mean`, `vmaf_min` and `vmaf_p5` stay, filled from it, for the player's VMAF panel and `write_json`, whose layout doesn't change, so the player's p5 is the interpolated one.
  - `mirage_vmaf`'s report: `pooled { mean, harmonic_mean, min, min_without_first_frame, p1, p5, p10, p25, p50 }` at full precision.
  - Checks: known values, the same in `tests/test_vmaf_pool.cpp` and `eval/pooling/tests/test_pooling.py`; the mean, minimum and harmonic mean against libvmaf's own pooling, of scores imported with `vmaf_import_feature_score()` (`vmaf_feature_score_pooled()`) and of a context the test scores 24 frame pairs in (`vmaf_score_pooled()`), compared with `==`; and a committed cross-check (P-041).
  - The delta reports show both sides' harmonic means next to their means and minima, outside the verdict (P-009). `pooling.py --check-pooled` computes the values as `mirage_vmaf` does, `POOLED_D027`, and checks them against the report's; without the option its output is as before.
- **Alternatives**
  - Keep `vmaf_score_pooled()` for the mean, the minimum and the harmonic mean, and compute only the percentiles: libvmaf's values by construction, but undefined over the several libvmaf contexts in which D-028 scores a pair with gaps.
  - Also call `vmaf_score_pooled()` on a pair scored in one context and warn when it differs.
  - Exactly rounded sums (`math.fsum`), as `pooling.py`'s own mean and shifted harmonic mean are; they can differ from libvmaf's in the last bits (`eval/pooling/README.md`).
  - Another name for the minimum without the first frame; leaving out the first frame of each libvmaf context once D-028 restarts them.
- **Rationale**
  - One definition for a pair scored in one context and in several; for one context the values are libvmaf's to the last bit (the tests; `eval/consistency/defaults-300/checks.txt`, check 5).
  - The same arithmetic as `pooling.py`'s gives a reader who recomputes the values from the per-frame scores the same doubles, which the committed cross-check shows.
  - The name says what the value is; with one frame no frame is left.
- **Who**: agent (Claude)
- **Date**: 2026-10-23
- **Status**: confirmed by the owner (2026-10-26, D-041)

### P-040 How D-030 is implemented: what a config file accepts, and how the command line replaces it

- **Choice**
  - `--config FILE` is a row of the option table. The file has one `name = value` per line: `name` a long option's name without the leading `--`, `value` the rest of the line after the first `=`, both without the spaces and tabs around them and taken as they are, with no quotes, escapes or comments after a value. Blank lines and lines whose first character other than white space is `#` are skipped; a UTF-8 byte order mark at the start and a carriage return at a line's end are ignored.
  - Every option but `--config` can be set in the file, the required `--ref`, `--dis` and `--out` included, each once; each value is checked by the option's own setter, also where the command line replaces it.
  - An option on the command line replaces the file's setting. Options that exclude each other, `--model` and `--model-file`, are one setting, the model: either on the command line replaces either in the file, and both in the file, or both on the command line, are an error.
  - Values mean what they mean on the command line: relative paths from the current directory.
  - An unreadable file, an unknown or repeated name, a name written with `--`, `config` in the file, a line without `=`, and an empty or bad value are errors that name the file and the line; `mirage_vmaf` exits with status 2, as for bad arguments.
  - The report's `config_file` gives the path as given and the SHA-256 of the bytes that were parsed, read once and hashed with `filehash`; `null` without a config file.
- **Alternatives**
  - Comments after a value, or quoted values.
  - Only the scoring settings in the file, not the inputs and the output.
  - Relative paths from the file's directory.
  - Leaving the settings the command line replaces unchecked.
- **Rationale**
  - D-030's rationale: nothing can be set in one place but not the other, so every option of the table is allowed, and each is checked by the same code.
  - Without quoting rules, paths and URLs with `#`, `=` or spaces are written as they are.
  - Hashing the bytes that were parsed makes the recorded SHA-256 that of the settings the run used.
- **Who**: agent (Claude)
- **Date**: 2026-10-23
- **Status**: confirmed by the owner (2026-10-26, D-041)

### P-041 The run with the defaults of D-024 and D-027, and the cross-check of its pooled values

- **Choice**
  - Build the release `mirage_vmaf` in a new worktree of `02ebed5`, the commit after this round's changes to the code and to the delta tool, release preset, the `mirage_vmaf` target only, as P-034 did (`eval/consistency/defaults-300/build.txt`), and from that worktree run `run_delta.sh --frames 300 --jobs 1` on the four pairs of D-018, given no `--scaler`, so with the defaults on both sides, bicubic and vmaf_v0.6.1 (`defaults-300/plain/`). Its `run.cmd.txt` has `--scaler bicubic --model vmaf_v0.6.1`, since `run_delta.py` writes every option a run had, the defaults included; that the command gave neither is the agent's account, which no committed output records (P-064).
  - Run `pooling.py --delta-run eval/consistency/defaults-300/plain --check-pooled` from the clean tree at `a0a9058` (`eval/pooling/defaults-300/`), and make `defaults-300/checks.txt` from the clean tree at `9d8c173`, each command with its output. Check 4 runs the same program directly, with `--frames 300` and no `--scaler`, on each pair, and on gear2 with its settings in a config file.
  - `eval/run_all.sh` steps `defaults-300`, HEAD's program with the options of its `run.cmd.txt`, bicubic named, and `pooling-defaults-300`, with `--check-pooled`.
- **Alternatives**
  - The checks in a scratch directory only, uncommitted.
  - Every frame: the full-length report with bicubic that D-024 asks for is a run of its own.
  - `--scaler bicubic` named in the run.
- **Rationale**
  - 300 frames are the range of `scalers-300/`, whose bicubic run named `--scaler bicubic`, so the two runs compare frame by frame, and its reports' pooled mean and min came from `vmaf_score_pooled()` for the same per-frame scores.
  - A run given no `--scaler` has `run_delta.sh`'s defaults, which it passes to both sides explicitly; `mirage_vmaf`'s own default is what the direct runs of check 4, given no `--scaler`, show in a committed output.
- **Result** (`eval/consistency/defaults-300/checks.txt`): every pair passes, every frame agreeing at the 6 decimals of FFmpeg's log, with no warning (check 8). Both sides used bicubic: `mirage_vmaf` was given `--scaler bicubic`, FFmpeg's scale filter `flags=bicubic` and states `flags:0x00000004` (check 2). Mirage's per-frame scores and FFmpeg's every libvmaf metric are those of `scalers-300/bicubic` on all 300 frames of every pair (check 3). The direct runs without `--scaler`, and the run with a config file, report bicubic and score all 300 frames as the run did; the config file's SHA-256 in the report is the one `shasum` computes (check 4). The reports' pooled mean and min equal those of `scalers-300/bicubic` at full precision (check 5); their mean, min and harmonic mean those of FFmpeg's log at 6 decimals (check 6); and all nine pooled values those `pooling.py` computes, at full precision (check 7; `eval/pooling/defaults-300/pooling.md`).
- **Who**: agent (Claude)
- **Date**: 2026-10-23
- **Status**: confirmed by the owner (2026-10-26, D-041)

### P-042 The rerun of the committed measurements after D-024, D-027 and D-030, and what of it is committed

- **Choice**
  - One run of `eval/run_all.sh --skip-full --jobs 4` with no program given, so that it built all three programs from their commits, from a new clean worktree of `0496b21`, the commit after this round's changes to the code, the eval tooling and the committed runs, with its output directory and `TMPDIR` outside the repository. After `0496b21` only documents change.
  - Committed in `eval/run_all/2026-10-23-d027/` as P-037's record is: `run_all.md` and `.json`, `rerun_check.md` and `.json`, the three builds' `build.txt` and logs, and the output of every command, with a `SHA256SUMS`.
- **Alternatives**
  - Every step, the two over every frame included, as P-032 did.
  - `--only` the steps this round's changes touch.
- **Rationale**
  - Rerun with the settings they recorded, the committed runs must keep every score: a rerun of every step but the two over every frame shows that for the programs at hand. Its `pooling` step also compares the pooled mean and min of HEAD's reports, which the analyzer pools itself since D-027, with those that the program of `diag-after-300` took from `vmaf_score_pooled()`, since `pooling.py` records them. The steps over every frame are left to the full-length report with bicubic that D-024 asks for.
- **Result** (`eval/run_all/2026-10-23-d027/rerun_check.md`, `run_all.md`): every step ran, and everything compared is as committed, `defaults-300` and `pooling-defaults-300` included. The program built from `0496b21` has the SHA-256 of `eval/consistency/defaults-300/build.txt`, the one built from `d993686` that of `format-cases-after/build.txt`, and the one built from `83c8ed6` that of the runs before D-016. 529.5 s of wall time, the three builds included.
- **Who**: agent (Claude)
- **Date**: 2026-10-23
- **Status**: confirmed by the owner (2026-10-26, D-041)

### P-043 How D-028's pairing by timestamp is implemented, and the values it leaves open

- **Choice**
  - **A pure module.** `vmafalign::Aligner` (`src/VMAFAlign.h`) is told each input's decoded frames in the order its decoder outputs them, with their `best_effort_timestamp` (P-006), and says step by step what the analyzer does: decode a frame of one input, score the frames at the heads of both queues as a pair, or take a head frame off its queue unscored. It has no FFmpeg type but `AVRational` and is unit-tested on timestamp sequences, among them every case of the plan's "Tests" (`tests/test_vmaf_align.cpp`).
  - **Times.** A frame's timestamp minus its input's start, as D-028 has it: the container's `start_time`, rescaled to the stream's time base with `av_rescale_q()` as `ffmpeg` rescales the offset it shifts an input by without `-copyts` (`fftools/ffmpeg_demux.c` of FFmpeg 8.1.1, `ts_offset`); without a container start time, the input's first timestamped frame, as the plan says. Times are compared exactly, as whole ticks of 1/L, L the least common multiple of the denominators of both time bases, the reference's frame duration and the grid input's, the tolerance and 10 s; when L would exceed 2^40, the analysis ends with an error.
  - **The frame rate** of each input: `av_guess_frame_rate()`, the rate `ffmpeg` gives its filter graph for a stream when its command line sets none (`fftools/ffmpeg_demux.c`). A reference without one ends the analysis with an error, since D-028's tolerance is half the reference's frame duration; a distorted input without one is taken to have the reference's.
  - **Rule A.** A reference frame and a distorted frame pair when their times differ by at most the tolerance, the bound included. In time order, each frame of the grid input takes the nearest frame of the other input within the tolerance that is neither paired nor dropped, the earlier of two equally near; a frame at or after the grid frame's time is taken at once.
  - **The coarser grid** (option (b)). The two frame rates are compared exactly (`av_cmp_q()`): a distorted input at a lower rate is the grid, otherwise the reference is. A frame of the other input that pairs with nothing fails only when it stands for a frame missing from the grid: for each point of the grid that no frame of the grid input takes (between two consecutive grid frames a and b, a + k·d for k = 1 to round((b − a) / d) − 1; before the first and after the last grid frame, steps of d; d the grid input's frame duration), the nearest such frame nearer to it than the tolerance. The others are off the grid: counted (`off_grid_reference`, `off_grid_distorted`), not failures. A frame halfway between two points counts for neither, so the in-between frames of an input at exactly twice the other's rate are off the grid, also past the other input's last frame. A frame that repeats the timestamp of its input's frame before it is never off the grid: it is a duplicate distorted frame, or an unmatched reference frame. With equal rates every distorted frame that pairs with nothing fails, as in the plan's rule A.
  - **Discontinuities** (option (a)). A timestamp lower than that of its input's previous timestamped frame, or higher by more than 10 s, the default of `ffmpeg`'s `dts_delta_threshold` (`fftools/ffmpeg_opt.c`); an equal one is a duplicate. From the first, in either input, every frame of either input that isn't paired or counted yet, those still to come included, counts as `after_discontinuity`, and both inputs are decoded to their ends to count them. Later discontinuities are counted too.
  - **Frames without a timestamp** fail (`no_timestamp`) when they reach the head of their queue.
  - **#7.** The failure rate is failed / (paired + failed), failed the sum of `unmatched_reference`, `extra_distorted`, `duplicate_distorted`, `no_timestamp` and `after_discontinuity`, and undefined (`null`) when both are 0. It exceeds the threshold of 1% (`vmafalign::kFailureThreshold`) when it is higher than 0.01; a rate of exactly 0.01 doesn't warn.
  - **libvmaf contexts.** A pair before which a reference frame that counts as a failure was dropped since the previous pair starts a new libvmaf context. Reference frames off the grid start none.
- **Alternatives**
  - The frame rate from the stream's `avg_frame_rate`, which the analyzer's progress estimate uses, or its `r_frame_rate`; from the frames' durations, or from the first timestamps.
  - Without a container start time, no shift at all, which is what `ffmpeg` does then.
  - A tolerance without its bound; the nearest frame chosen over both inputs at once rather than for each grid frame in turn.
  - Frame rates taken as equal within a margin; every frame of the finer input that pairs with nothing a failure, as plain rule A has it; the grid's points counted from each input's start rather than from the grid input's frames.
  - `ffmpeg`'s whole discontinuity rule, which takes a backward step for one only beyond 0.1 s; another forward limit.
  - A warning at a failure rate of exactly 1%.
  - Pairing in decode order for a reference without a frame rate.
- **Rationale**
  - Where D-028 and the plan leave a value open, it is the one FFmpeg uses: the frame rate `ffmpeg` gives its filter graph, its rounding of the start offset, its discontinuity threshold.
  - Exact comparison makes equal times in different time bases compare equal, and decides a frame at the tolerance's bound without floating point (the tests "inputs with other time bases and origins that line up" and "the nearest frame within the tolerance, and ties").
  - Taking a frame at or after the grid frame at once pairs inputs whose frames line up frame by frame without decoding a frame more than pairing in decode order did, so a run with `--frames` reads the frames it read before (the test "equal streams pair frame for frame, without decoding ahead").
  - Option (b) counts only frames missing from the coarser grid as failures, and the halfway rule keeps an input at exactly twice the other's rate free of them (the double-rate tests).
  - The plan has a timestamp that goes backwards be a discontinuity; `ffmpeg`'s 0.1 s margin is for packets' decoding timestamps before decoding, where the aligner gets decoded frames in presentation order.
  - D-019 and D-023 let a frame exactly at the §5 threshold pass; the same boundary here.
  - An error rather than a pairing D-028 doesn't define: without the reference's frame rate there is no tolerance, and without a common time base no exact comparison. FFmpeg 8.1.1's `avformat_find_stream_info()` falls back to the inverse of the stream's time base when it finds no other rate (`libavformat/demux.c`), so `av_guess_frame_rate()` (`libavformat/avformat.c`) is expected to give one for every video stream; read from the sources, not measured.
- **Limits**: an input of variable frame rate is paired with its nominal rate's tolerance and grid; a picture repeated under a new timestamp is scored, as the plan says.
- **Who**: agent (Claude)
- **Date**: 2026-10-23
- **Status**: confirmed by the owner (2026-10-26, D-041)

### P-044 The analysis with the pairing: queues, libvmaf contexts, reading to the ends, the warning and the report

- **Choice**
  - `analyze_pair`, which the player's `start()` and `start_manifest()` and `mirage_vmaf` share, keeps the decoded frames the aligner holds in one queue per input and does what the aligner says (`src/VMAFAnalyzer.cpp`). The aligner looks at most one frame ahead in an input and decides on the frames at the heads, so each queue holds a frame or two; no input is decoded ahead on another thread.
  - Both inputs are read to their ends unless the frame limit stops the run, so that the frames of the longer input past the shorter's end are counted, as unmatched reference frames or extra distorted frames. Before D-028 pairing stopped at the shorter input's end and the rest of the other wasn't read; the test of that changes.
  - A new libvmaf context is `vmaf_init()` and `vmaf_use_features_from_model()` with the model already loaded. The context before it is flushed and its pairs' scores read with `vmaf_score_at_index()` before it is closed; each context counts its pictures from 0. The pooled values are computed from all the pairs' scores in pair order (P-039).
  - `--frames N` and `VMAFOptions::max_frames` count pairs.
  - Above the threshold the warning text is `VMAFResult::alignment.warning` and joins `VMAFResult::warnings`. `mirage_vmaf` prints it on stderr, `mirage_vmaf: warning: ...`, writes the report with it among the report's `warnings` and exits with status 0. In the player, the compact VMAF panel shows it under the pair's row, shortened as it shortens errors, and the VMAF results window shows it in full under its table, the pair's label in yellow. The warnings about pixel formats stay out of the player, as before (P-033).
  - The report (`src/VMAFReport.h`) gets `alignment` after `pooled`: the plan's `rule`, `tolerance`, `timestamp_origin`, `paired`, `unmatched_reference`, `extra_distorted`, `duplicate_distorted`, `no_timestamp`, `discontinuities`, `failed`, `failure_rate`, `threshold`, `exceeded` and `failures`, each with its input, position in that input, PTS in seconds and reason; and beyond them `grid`, each input's `frame_rate`, `start` and `start_from`, `after_discontinuity`, `discontinuity_jump` (the 10 s of P-043), `off_grid_reference`, `off_grid_distorted` and `vmaf_contexts`. Each pair of `frames` gains `ref_index` and `dis_index`, its frames' positions in their inputs. PTS stay as the streams have them (P-006). `write_json`'s layout doesn't change (difference 9).
  - `mirage_vmaf --help` gets a paragraph on the pairing.
- **Alternatives**
  - Each input decoded on its own thread, with queues bounded by a number of frames, as the plan's wording allows.
  - Pairing stopped at the shorter input's end as before, the rest not counted.
  - Times relative to each input's start in the report.
  - Every warning of `warnings` in the player's panels; the warning in the report's `alignment` object as well.
- **Rationale**
  - A loop that decodes what the aligner asks for needs no thread and no bound of its own: the aligner decides on the frames it has, with one frame of look-ahead.
  - D-028 counts every unmatched reference frame and every extra distorted frame, those past the other input's end included, and always counts and lists the failures; that needs the rest of the longer input.
  - Every value that decides which frames fail is in the report, as the work order's §7 asks of every setting that changes scores: the tolerance, the threshold and the discontinuity limit. The pairing has no option: like libvmaf's threads, its values are fixed in the code, so neither the command line nor the config file sets them.
  - The fields beyond the plan's say what option (b), option (a) and the restarted contexts did: which grid, what was skipped without failing, what failed once pairing stopped, and which pairs start a context and so have no motion to a frame before them (OD-5). The frame positions place each pair and each failure in its input.
  - D-028 asks for the warning in the report, on stderr and in the player's VMAF panel, with exit status 0; P-033 kept the other warnings out of the player.
- **Who**: agent (Claude)
- **Date**: 2026-10-23
- **Status**: confirmed by the owner (2026-10-26, D-041)

### P-045 The analyzer tests of D-028 on generated clips, the §1.4 acceptance among them

- **Choice**
  - `tests/test_vmaf_analyzer.cpp` generates its clips at run time, in P-036's directory: Matroska clips of uncompressed frames at given timestamps, each frame showing the tests' moving ramp as it is at its own time, so that a frame dropped, repeated or retimed leaves the other frames as `dis_clip()` has them; and an MPEG-TS clip of 12 frames, coded by FFmpeg's own MPEG-2 encoder with every frame a key frame, written as two TS files one after the other, the second restarting its timestamps at 0 and marking its first packets as discontinuous (the muxer's `initial_discontinuity`).
  - The cases:
    - the work order's stream with a frame dropped on purpose, frame 5 of 12 (§1.4's acceptance): the failed frame is reported, with its input, position, PTS and reason; every pair's two frames have the same timestamp; the failure rate is above the threshold and warns; a new libvmaf context starts after the gap; and the pairs away from the gap score exactly as the full clip's do against the same reference;
    - a duplicated timestamp, whose pairs score as the full clip's;
    - half the frame rate, scored on its grid without a failure;
    - double the frame rate, whose pairs and scores are the full clip's;
    - a later start: a clip cut with its timestamps kept, which pairs from its own start as `ffmpeg` pairs it, so with reference frames three frames earlier in the picture; and the same frames with an audio track from 0, whose first three reference frames are unmatched;
    - MPEG-TS timestamps that restart midway, at which pairing stops, the rest of both inputs failed;
    - inputs whose frames line up, which keep their pairs; and the player's analysis, `start()`, with the warning.
  - Three tests change: the shorter input's now expects the reference read to its end and its last four frames unmatched; the D-022 test and the unverified format test use inputs of equal length, so that their warnings are only those they test.
- **Alternatives**
  - Clips made by the `ffmpeg` program's `select`, `setpts` and `fps` filters, which the plan has for delta runs scored by both tools.
  - Cuts of D-011's ladders, whose clips aren't chosen yet.
  - Committed fixture files.
  - H.264 in the MPEG-TS clip.
- **Rationale**
  - Mirage's C++ uses library APIs only; generated clips need no fixture and no network, and uncompressed frames keep every picture exact, so scores compare with `==`.
  - MPEG-TS carries no uncompressed video that FFmpeg reads back; the MPEG-2 encoder is FFmpeg's own and in every build, where libx264 is an option of the build.
  - The cut clip shows what D-028's timestamp origin means for a clip cut with its timestamps kept.
- **Limits**: synthetic clips of 12 frames at 25 fps, one container per case. The delta runs on synthetic clips, scored by both tools, belong with the delta tool's comparison by timestamp and are not made here.
- **Who**: agent (Claude)
- **Date**: 2026-10-23
- **Status**: confirmed by the owner (2026-10-26, D-041)

### P-046 The rerun of the committed measurements after D-028's pairing, and how eval/run_all.sh treats the runs it changes

- **Choice**
  - The analyzer's pairing by timestamp changes what HEAD's `mirage_vmaf` does with inputs whose frames don't line up. In the committed runs the frames of each pair line up, so `eval/run_all.sh` keeps rerunning the runs made after D-016 with HEAD's program and the options their `run.cmd.txt` records, `format-cases-after` with the program of `d993686` and the runs before D-016 with that of `83c8ed6` (P-034, P-038): no step and no program changes, and the pairing has no option to pass.
  - One run of `eval/run_all.sh --skip-full --jobs 4` with no program given, so that it built all three programs from their commits, from a new clean worktree of `713431b`, the commit after this round's changes to the code, with its output directory and `TMPDIR` outside the repository. After `713431b` only documents and the record change.
  - Committed in `eval/run_all/2026-10-23-d028/` as P-042's record is: `run_all.md` and `.json`, `rerun_check.md` and `.json`, the three builds' `build.txt` and logs, and the output of every command, with a `SHA256SUMS`.
  - An earlier run of the same kind, from a clean worktree of `8f20f46`, before the report gained `discontinuity_jump` (`713431b`), isn't cited: the code changed after it.
- **Alternatives**
  - A program row for the code before D-028, such as the program of `0496b21` that made `defaults-300`, so that the runs are rerun with a program that pairs in decode order.
  - Every step, the two over every frame included, as P-032 did.
- **Rationale**
  - HEAD's program reproducing the runs is what shows that the pairing moved no score where frames line up; a program from before D-028 would show nothing about the new pairing.
  - The steps over every frame are left to the full-length report with bicubic that D-024 asks for, as in P-042.
- **Result** (`eval/run_all/2026-10-23-d028/rerun_check.md`, `run_all.md`): every step ran, and everything compared is as committed: every verdict, Mirage's per-frame scores at full precision and every libvmaf metric of FFmpeg's logs, in the 300-frame runs and in the synthetic color tag and reference format cases. The program built from `713431b` has the SHA-256 `7fb455e9e1349c85e25afe54d5fd47d714c463ecebea1b03b84ca1b594d27741`, which no committed run's `build.txt` names; it reproduces the scores of runs made by four other builds, `420b8776…`, `2220ce3a…`, `3633c43e…` and `85535c5c…`. The one built from `d993686` has the SHA-256 of `format-cases-after/build.txt`, and the one built from `83c8ed6` that of the runs before D-016. 520.5 s of wall time, the three builds included.
- **Who**: agent (Claude)
- **Date**: 2026-10-23
- **Status**: confirmed by the owner (2026-10-26, D-041)

### P-047 How the §5 delta tool compares the two sides by timestamp (D-028)

- **Choice**
  - **FFmpeg's pairs from its log.** FFmpeg's graph gets `showinfo=checksum=0` at the end of both inputs' chains and after libvmaf (`vmafdelta.SHOWINFO`, `filtergraph()`): filters that change no frame and log each frame's pts in its link's time base. The tool runs FFmpeg 8.1.1's framesync rule on the frames of the two chains (`framesync_events()`, from `libavfilter/framesync.c` and `vf_libvmaf.c`): in time order each input's frames become its current frame; each distorted frame is scored with the current reference frame, the one at or before its time, none before the reference's first frame, the reference's last once it has ended; once the distorted input has ended, each later reference frame is scored against the last distorted frame. Times are compared in the time base framesync picks (`av_gcd_q()`). The events must be the frames libvmaf passed on, and those with a reference frame as many as the frames of FFmpeg's libvmaf log; otherwise the pair fails ("FFmpeg's pairs could not be established from its log") and no scores are compared.
  - **Times** from each input's start: FFmpeg's as `ffmpeg` shifts each input, by the start its log gives (`Input #N ... start:`); `mirage_vmaf`'s PTS less the starts of its report's `alignment`, or, for a report without one (from before D-028), less FFmpeg's starts rescaled as `ffmpeg` rescales them. Both are compared exactly, as fractions of their time bases.
  - **The same pair**: a pair of each side with the same reference frame and the same distorted frame, by their positions in the inputs (`ref_index`, `dis_index`; for a report from before D-028, which paired in decode order, the pair's index for both), each matched once, in Mirage's order. Its two frames must have the same times on both sides.
  - **The verdict**: besides P-009's checks, a pair passes only if FFmpeg's pairs are established, both sides scored the same pairs (`PAIRING MISMATCH` otherwise, after `FRAME COUNT MISMATCH` where the numbers differ), at the same timestamps (`TIMESTAMP MISMATCH`), more than none, and no pair both scored has |delta| > the threshold (D-019). The scores are compared over the pairs both scored; the reports name each compared pair by Mirage's pair index and FFmpeg's frame number.
  - **What each side counted as failed, never hidden**: the report's `alignment`, and "Pairing by timestamp" in its `delta.md`, give both sides' pairing in counts: the pairs; per input, the frames in no pair and in several; the pairs whose two frames are further apart than the tolerance, half the reference's frame duration from the report's alignment, else from ffprobe's `r_frame_rate`; `mirage_vmaf`'s failures by reason, its failure rate and libvmaf contexts; FFmpeg's distorted frames passed on unscored, the pairs a reference frame made after the distorted input ended, and the timestamp discontinuities `ffmpeg` corrected. Then the pairs only one side scored, the pairs both scored at other timestamps, and every frame that the two sides pair with other frames, or that `mirage_vmaf` counts as failed, which FFmpeg never does, with what each side does with it: at most 1000 of each listed in `delta.json`, 20 in `delta.md`, all counted. Such frames, and corrected discontinuities, are warnings; they don't fail a pair whose pairs and scores agree.
  - P-009's warning about `mirage_vmaf` pairs whose two frames have different PTS is dropped: the comparison settles which frames each side paired, and the report keeps the count.
- **Alternatives**
  - `showinfo` after libvmaf only, as the plan has it: it gives each event's time, but not whether the event was scored (distorted frames before the reference's first are passed on unscored), nor its reference frame, nor the distorted frame of an event made after the distorted input ended.
  - Pairs matched by their timestamps only: a duplicated timestamp is ambiguous, and `ffmpeg`'s corrected timestamps (MPEG-TS, HLS) make pairs of the same frames look different. Or by positions only, without the timestamps.
  - Failing a pair on the differences in failure accounting as well; or only warning when the pairs differ.
  - FFmpeg's `metadata` filter printing to separate files, which would keep the verbose log as it was.
  - The comparison by position as a fallback when FFmpeg's pairs can't be established.
- **Rationale**
  - D-028 and the plan's "Where the code changes": the delta tool compares by timestamp, a pair passes only if both sides scored the same timestamps, and the differences in what each side counted as failed are reported.
  - Positions identify the frames exactly, so a pair both scored is scored on the same pictures; the timestamps check that both sides measure time alike.
  - Reconstructing framesync's events from both chains, checked against what libvmaf passed on and scored, is what FFmpeg's log can tell without changing FFmpeg's pairing; a reconstruction that doesn't match fails the pair rather than comparing pairs that aren't known.
  - `showinfo` is FFmpeg's own frame logger and leaves the evidence in the raw verbose log (D-032). The cost is a longer log: for each frame and each of the three filters, a line with its timestamp, one with its color tags, and one for each item of side data the frame carries.
- **Limits**: framesync's rule as FFmpeg 8.1.1 has it under its default options; a filter graph that `ffmpeg` configures more than once fails the reconstruction.
- **Who**: agent (Claude)
- **Date**: 2026-10-23
- **Status**: confirmed by the owner (2026-10-26, D-041)

### P-048 The alignment cases, scored before and after D-028, and the §1.4 acceptance in them

- **Choice**
  - `eval/consistency/align_cases.py` makes the cases of the work order's §1.4 and of the plan's "Tests" from `color_cases.py`'s pattern, the first 10 pictures at 30000/1001 fps, references at 1920x1080 and distorted inputs at 640x360, 8-bit yuv420p, all tagged bt709/tv, with FFmpeg's `select`, `loop`, `setpts` and `fps` filters: a dropped distorted frame (§1.4's acceptance stream), a dropped reference frame, a duplicated timestamp, half the frame rate, a later start in a video-only container and with an audio track from 0, and MPEG-TS timestamps that restart midway; and two controls, frames that line up, and the same frames with millisecond (Matroska) reference timestamps against 90 kHz (MPEG-TS) distorted ones. Matroska with uncompressed frames; MPEG-TS with FFmpeg's MPEG-2 encoder, every frame a key frame at a fixed quantizer, the restart written as two files one after the other, the second's first packets marked as discontinuous. The script checks each frame's picture by its MD5 and its timestamp, and records the clips (`clips.txt`).
  - The runs: from a new clean worktree of `d9b1f51`, the clips made once there, `run_delta.sh` over every frame with bicubic, vmaf_v0.6.1, 4 threads and the threshold 0.01 named; with the `mirage_vmaf` of `e8b867f`, the last commit before D-028 that changed the code `mirage_vmaf` is built from, built in a new worktree (`eval/consistency/align-cases-before/`), and with that of `d9b1f51`, built in the run's worktree (`align-cases-d028/`). `checks.txt` of each afterwards from the clean tree at `d45372d`.
  - §1.4's acceptance as committed evidence: the run of `a01_dropped_distorted` in `align-cases-d028/`, `mirage_vmaf`'s report with the failed frame, its warning in the report and on stderr and its exit status, every pair's PTS and the scores against the control's, beside the same stream before D-028 (`align-cases-d028/checks.txt`, check 4; `align-cases-before/checks.txt`, checks 4 and 5).
- **Alternatives**
  - The six kinds of case only, one later start, and a forward jump in Matroska, which `ffmpeg` doesn't correct, as the discontinuity.
  - Clips made with libav* as the analyzer tests make theirs (P-045), or a bipbop rung with frames removed.
  - The program of `02ebed5` or `0496b21` for the run before D-028: the code is that of `e8b867f`, and their builds have its SHA-256 (`eval/consistency/defaults-300/build.txt`, `eval/run_all/2026-10-23-d027/`).
  - A run of `mirage_vmaf` alone on the dropped-frame stream for §1.4.
- **Rationale**
  - These are the plan's delta runs on synthetic clips, "made with FFmpeg's `select`, `setpts` and `fps` filters and scored by both sides, committed like `color-cases-before/`".
  - One pattern and one full clip per size and container make each frame's MD5 name its picture, so every pair of the reports can be read as two pictures.
  - The controls separate what the alignment changes from what the clips' coding does: `a08` came out of making `a07`, whose Matroska reference against MPEG-TS distorted frames showed FFmpeg pairing frames with the reference frame before; the two later starts are those of the analyzer test (P-045) and of `docs/PHASE1_DECISIONS_PENDING.md`, "D-028's timestamp origin and a clip cut with its timestamps kept".
  - In a delta run the acceptance stream shows both sides: `mirage_vmaf`'s report of the failure and FFmpeg's scores of the same frames.
- **Result** (`eval/consistency/README.md`, "`align-cases-before/`, `align-cases-d028/`"): the clips are as intended. Since D-028, `mirage_vmaf` reports §1.4's dropped frame instead of a wrong score: the reference's frame 5 as unmatched, a failure rate of 0.1 with the warning, exit status 0, every pair's two frames at the same PTS, and the scores of the control away from the gap; before D-028 it scored the 4 pairs after the gap one picture apart, 22.609365 to 24.440811, without a warning. Of the 9 cases, the control `a00` passes with both programs, and `a06` (a later start in a container from 0) passes since D-028 only, its 3 unmatched reference frames reported; every other case fails, and its reports show where FFmpeg's rule B and Mirage's rule A pair other frames, or where pairs both scored differ through libvmaf's motion features. Once the distorted input has ended, FFmpeg goes on scoring each later reference frame against the last distorted frame, which the plan's reading of the sources missed; FFmpeg's side is the same in both runs.
- **Limits**: synthetic clips of 10 frames, one container per case and one case of each kind; FFmpeg 8.1.1 only. The scores only compare the two tools.
- **Who**: agent (Claude)
- **Date**: 2026-10-23
- **Status**: confirmed by the owner (2026-10-26, D-041)

### P-049 How eval/run_all.sh reruns the committed runs after the comparison by timestamp, and the rerun

- **Choice**
  - Every `run_delta.sh` step is rerun with HEAD's delta tool, which compares the two sides by timestamp since D-028 (P-047); the runs made before it, with the comparison by position, are judged by the new comparison too. No option keeps the old comparison: where both sides pair the same frames in order, the new comparison compares the same scores, and the rerun shows whether every committed verdict holds.
  - The programs stay as before (P-034, P-046), with one more row in `PROGRAMS` for the alignment cases before D-028: `before-d028`, the commit `e8b867f` that `align-cases-before/build.txt` names (`BEFORE_D028`, `--mirage-vmaf-before-d028`). New steps: `align-clips` (`align_cases.py`, compared with `align-cases-before/clips.txt`; a clips step now names its script), `align-cases-before` with that program and `align-cases-d028` with HEAD's, each with the options of its `run.cmd.txt`.
  - One run of `eval/run_all.sh --skip-full --jobs 4` with no program given, so that it built all four programs from their commits, from a new clean worktree of `4eeb539`, the commit after the alignment runs' checks, with its output directory and `TMPDIR` outside the repository. After `4eeb539` only documents and the record change. Committed in `eval/run_all/2026-10-23-align/` as P-046's record is.
- **Alternatives**
  - An option of `run_delta.sh` for the comparison by position, given to the reruns of the runs made before D-028.
  - Rerunning each run with the delta tool of the commit that made it.
  - Every step, the two over every frame included.
- **Rationale**
  - Rerunning the committed runs with the head's tool, the settings they recorded named, is what shows that the new comparison moves no verdict and the `showinfo` filters no score of FFmpeg's.
  - The steps over every frame are left to the full-length report with bicubic that D-024 asks for, as in P-042 and P-046.
- **Result** (`eval/run_all/2026-10-23-align/rerun_check.md`, `run_all.md`): all 20 steps ran, and everything compared is as committed: every verdict, Mirage's per-frame scores at full precision and every libvmaf metric of FFmpeg's logs, in the 300-frame runs, the synthetic color tag, reference format and alignment cases, the clips' records, the FFmpeg records and the pooling steps. The program built from `4eeb539` has the SHA-256 of `eval/consistency/align-cases-d028/build.txt`, `7fb455e9…`; the one built from `e8b867f` that of `align-cases-before/build.txt`, `85535c5c…`; the one built from `d993686` that of `format-cases-after/build.txt`; and the one built from `83c8ed6` that of the runs before D-016. 620.4 s of wall time, the four builds included.
- **Who**: agent (Claude)
- **Date**: 2026-10-23
- **Status**: confirmed by the owner (2026-10-26, D-041)

### P-050 How D-029's ladder scoring is implemented in mirage_vmaf, and the values it leaves open

- **Choice**
  - **Where.** `src/VMAFLadder.h` (`vmafladder`), built into `mirage_vmaf` and `mirage_tests`, not the player. It reads master playlists itself and resolves their URIs with `hls::absolute_uri()` of `src/HlsMaster.h`, which needs only the standard library; the player's `ManifestParser` would bring pugixml and the player's network logger into `mirage_vmaf`. `mirage_vmaf --ladder <master> [--mezzanine <video>] --out <report>` runs it (`tools/mirage_vmaf.cpp`); the player's ladder analysis (`start_manifest()`) is left as it was.
  - **Reading the master.** With FFmpeg's avio and its default options, as the analyzer opens its inputs, from a file or any URL FFmpeg opens; stopped as soon as the text doesn't start with `#EXTM3U`. Its first line has to be `#EXTM3U`, as FFmpeg's hls demuxer requires (`libavformat/hls.c` of FFmpeg 8.1.1). Its entries are its `EXT-X-STREAM-INF` tags, each with the URI line after it, blank lines, comments and other tags between them allowed, as the hls demuxer pairs them; each line is taken without the white space around it and each tag's attributes are read as `eval/streams/fetch_streams.py` reads them. I-frame playlists and `EXT-X-MEDIA` renditions are no entries. A master with an entry without a `BANDWIDTH`, or with one that isn't digits only or is above 2^63 − 1 (RFC 8216's decimal-integer goes up to 2^64 − 1), an entry without a URI line, a URI line without an entry (a media playlist), or a URI the next point doesn't resolve is refused: `mirage_vmaf` writes no report and exits with status 1.
  - **URIs** are resolved against the URL the master was read from after HTTP redirects, which is what the hls demuxer resolves against: for http(s), by `hls::absolute_uri()`, which takes relative paths, absolute paths and http(s) URLs and refuses dot segments, `//host` references, query- or fragment-only references and other schemes; for a local master, by joining the URI to the master's directory, a URI with a scheme or an absolute path taken as it is.
  - **Video.** An entry has video when it has a `RESOLUTION`, or a `CODECS` entry whose sample entry name is a video codec's (`avc1`, `avc3`, `hvc1`, `hev1`, `dvh1`, `dvhe`, `av01`, `vp09`, `vp08`, `mp4v`): the rule and the list of `fetch_streams.py`, whose committed records say which entries of the repository's streams have video (`eval/streams/fetched-2026-10-23/`). Entries without video are skipped without being opened and listed in the report with the reason `no video`, also one that names a video playlist.
  - **Each video playlist once.** Entries whose resolved URLs are the same string name one playlist, scored once; each pair lists the video entries that name it, and the top rung's are the reference's.
  - **The top rung** is the playlist of the video entry with the highest `BANDWIDTH`; of two or more such entries that name different playlists, the first in the master's order, with a warning in the report and on stderr, where `mirage_vmaf` prints it when the run ends.
  - **The pairs** are in the master's order of their first entry. Top-rung mode: every video playlist but the top rung's, against it; an error when there is no other. Mezzanine mode, `--mezzanine`: every video playlist, the top rung's included, against the video `--mezzanine` names. One run has one reference mode and writes one report; both modes on one ladder are two runs.
  - **Scoring.** One pair after another with the run's settings, each with `VMAFAnalyzer::analyze()`, as a pair given with `--ref` and `--dis`: each pair opens and decodes its two inputs anew, the reference included, and `--frames N` limits each pair. The pairing warning of a pair (D-028) goes to stderr with the pair's number, and the run still exits with status 0. The first pair whose analysis is incomplete, by P-006's rules, ends the run: no report, exit status 1, and the error names the pair; so does a pair scored with other settings than the first, which only a model file changed during the run can cause, since the report gives the settings once.
  - **The report** (`src/VMAFReport.h`, `ladder_to_json()`): the settings and libraries once; the master as given, the URL it was read from and the SHA-256 of its bytes; its entries with their index, line, URI, resolved URL, `BANDWIDTH`, `AVERAGE-BANDWIDTH`, `RESOLUTION`, `CODECS` and `FRAME-RATE` as the master gives them (`null` when absent) and whether they have video; the reference with its entries; the skipped entries; the plan's warnings; and `pairs`, each with its index, its entries and the keys of a pair's report that are a pair's own, written by the same code. A pair's report keeps its layout.
  - **The command line.** The inputs are one of two forms: `--ref` and `--dis`, or `--ladder` with an optional `--mezzanine`. Options of both forms in one place are an error; an option of one form on the command line leaves out the config file's settings of the other (D-030); `--out` is needed by both; `--help` shows a synopsis per form and a "Ladder" paragraph.
- **Alternatives**
  - The player's `ManifestParser`; probing each entry with FFmpeg for a video stream instead of reading its attributes; skipping the entries whose inputs fail to open.
  - `EXT-X-MEDIA` video renditions scored as well, each as a video playlist of its own.
  - For a missing `BANDWIDTH`, taking 0, as FFmpeg's hls demuxer and the player's parser do; for a bad one, its leading digits, as the demuxer's `atoi()` does.
  - For equal highest bandwidths: refusing the master, or a tie-break by `AVERAGE-BANDWIDTH` or resolution.
  - The pairs in descending `BANDWIDTH`, as `start_manifest()` scores them.
  - Both modes in one run, writing two reports.
  - Scoring every pair and listing every failure before exiting; decoding the reference once for all pairs, which is §2's orchestration.
- **Rationale**
  - D-029 fixes the design; where it is silent the rules are FFmpeg's (the first line, how URIs pair with entries, the base after redirects) or the repository's (`fetch_streams.py`'s rule for video), so that the same master gives the same video entries in the committed stream records and in a ladder run.
  - D-029's "each video playlist" is read as the playlists of the `EXT-X-STREAM-INF` entries, the entries whose scoring the §1.2 package asked about (`docs/PHASE1_DECISIONS_PENDING.md`).
  - A master the tool can't read without guessing is refused: `BANDWIDTH` decides the top rung, and taking 0 for a missing one could make another rung the reference without a word.
  - The first among equals is the order the master gives them; the warning keeps that choice visible.
  - With P-006 and D-029 a failed pair leaves no report, so the pairs after it would only take time.
  - `mirage_vmaf` stays free of the player's parser, pugixml and network logger, which D-031's headless build leaves out.
- **Limits**: HLS master playlists only, no DASH; `EXT-X-MEDIA` video renditions and I-frame playlists aren't scored; one pair at a time, the reference decoded again for each.
- **Overtaken** in part (2026-11-06, D-103, D-104 (a)): since WP00b (`dbaa5f4`), `mirage_vmaf` compiles the player's network logger, `src/NetworkLogger.cpp`, unchanged and installed for the session fetch alone; it needs FFmpeg alone, and the headless build compiles it too. The Where item's reason and the Rationale's last one now hold for the player's parser and pugixml only. The ladder scoring still reads master playlists itself; the rest of this choice stands.
- **Who**: agent (Claude)
- **Date**: 2026-10-23
- **Status**: confirmed by the owner (2026-10-26, D-041)

### P-051 The ladder check: ladder mode on the bipbop master against the pairs scored one by one, first 300 frames

- **Choice**
  - **The tool.** `eval/consistency/ladder_check.py` runs `mirage_vmaf --ladder <master>` and, with the same settings, `mirage_vmaf --ref <reference> --dis <distorted>` on each pair of a pairs file. It passes when every pair of the ladder report has, value for value, the keys of its own report that are a pair's (`scored_as`, `dis_conversion`, `ref_conversion`, `warnings`, `frames_scored`, `pooled`, `alignment`, `ref`, `dis`, `frames`); both reports have the same settings and libraries; the ladder scored exactly the pairs of the pairs file, each once; and its report accounts for every entry of the master once. It records its runs as `run_delta.sh` does (P-011). Its tests use `mirage_vmaf`'s stand-in, which takes `--ladder` and can be made to score a ladder's pair otherwise than on its own (`eval/consistency/tests/test_ladder_check.py`).
  - **The run.** Build the release `mirage_vmaf` in a new worktree of `7fbaa8c`, the commit after this round's changes to the code and the tool, release preset, the `mirage_vmaf` target only (`eval/consistency/ladder-300/build.txt`). From that worktree, run `ladder_check.py` on bipbop 16x9's master and the pairs of D-018 (`pairs/bipbop16x9.txt`), with `--frames 300`, bicubic and vmaf_v0.6.1 named, one process at a time (`ladder-300/top-rung/`). `checks.txt` afterwards from the clean tree at `f983bac`.
  - **`eval/run_all.sh`**: a new kind of step, `ladder`, reruns `ladder_check.py` with the options of its `run.cmd.txt` and HEAD's program. It compares the check's verdict, the ladder report's master and plan, and every per-frame score of the ladder's pairs and of the pairs scored one by one with the committed run's. The step is `ladder-300`.
  - An earlier run of the same kind, from a clean worktree of `382a85d`, isn't cited: the code changed after it (`7fbaa8c`: the last line of a ladder run, and the error when a pair's settings differ from the first's).
- **Alternatives**
  - Comparing the ladder's scores with the committed reports of `defaults-300/` only, without scoring the pairs again; that is check 7 of `checks.txt`, and it rests on another program.
  - A delta run in ladder mode, with FFmpeg's side.
  - Every frame; a mezzanine run, for which there is no ladder with a mezzanine yet (D-011).
- **Rationale**
  - The same program in the same run, on the same inputs, is what shows that ladder mode scores a pair as a pair given on its own. `defaults-300/` adds that those scores are FFmpeg's (its §5 run passes), so ladder mode needs no §5 run of its own.
  - 300 frames are the range of `defaults-300/`, which the run is compared with frame by frame.
  - bipbop's master has the entries D-029 is about: five video playlists and an audio-only entry.
- **Result** (`eval/consistency/ladder-300/checks.txt`):
  - The master `mirage_vmaf` read has the SHA-256 of the copy in `eval/streams/fetched-2026-10-23/`, and each of its six entries the URL, `BANDWIDTH` and video flag of that record (check 3).
  - The reference is gear5, entry 4. gear1 to gear4, entries 0 to 3, are scored against it, one pair each. gear0, entry 5, is skipped as `no video`. No warning (check 4).
  - The check passes: every pair of the ladder has every compared value of its own report, all 300 frames' scores, PTS and positions the same at full precision (checks 5 and 6).
  - Every per-frame score of the four ladder pairs is that of `defaults-300/` at full precision and, written with 6 decimals, FFmpeg's there (check 7).
- **Who**: agent (Claude)
- **Date**: 2026-10-23
- **Status**: confirmed by the owner (2026-10-26, D-041)

### P-052 The rerun of the committed measurements after D-029's ladder scoring, and what of it is committed

- **Choice**
  - D-029 adds ladder scoring to `mirage_vmaf`'s command line and a report for ladder runs; a pair given with `--ref` and `--dis` is scored and reported as before. So `eval/run_all.sh` reruns the committed runs with the programs and the options it gave them before (P-034, P-046, P-049): the runs made after D-016 with HEAD's program and the options their `run.cmd.txt` records, `format-cases-after` with the program of `d993686`, `align-cases-before` with that of `e8b867f`, and the runs before D-016 with that of `83c8ed6`. It adds the step `ladder-300` (P-051), with HEAD's program.
  - One run of `eval/run_all.sh --skip-full --jobs 4` with no program given, so that it built all four programs from their commits, from a new clean worktree of `d340b32`, the commit after the ladder check's run and its checks, with its output directory and `TMPDIR` outside the repository. After `d340b32` the code changes in comments only (`e73272c` in a test, `93deef6` in two headers) and in the text `mirage_vmaf --help` prints (`db140be`, with a check of it in the usage test), which no scoring reads; the other commits are documents and the record. Committed in `eval/run_all/2026-10-23-ladder/` as P-049's record is.
- **Alternatives**
  - Every step, the two over every frame included.
  - `--only ladder-300`.
- **Rationale**
  - HEAD's program reproducing every committed run is what shows that the new command line and report moved no score of a pair given on its own, and the rerun of `ladder-300` shows that the ladder check reproduces. The steps over every frame are left to the full-length report with bicubic that D-024 asks for, as in P-042, P-046 and P-049.
- **Result** (`eval/run_all/2026-10-23-ladder/rerun_check.md`, `run_all.md`): all 21 steps ran, and everything compared is as committed, `ladder-300` included: its verdict, the ladder report's master and plan, and every per-frame score of the ladder's pairs and of the pairs scored one by one. The program built from `d340b32` has the SHA-256 of `eval/consistency/ladder-300/build.txt`, `eab1651cc09237fce5451fd1de0c236c2d589b2d3b2d2848065b675e8e35a4c7`; it reproduces the scores of the other runs it reran that were made after D-016, made by the builds `420b8776…`, `2220ce3a…`, `3633c43e…`, `85535c5c…` and `7fb455e9…`. The one built from `e8b867f` has the SHA-256 of `align-cases-before/build.txt`, `85535c5c…`; the one built from `d993686` that of `format-cases-after/build.txt`; and the one built from `83c8ed6` that of the runs before D-016. 670.0 s of wall time, the four builds included.
- **Who**: agent (Claude)
- **Date**: 2026-10-23
- **Status**: confirmed by the owner (2026-10-26, D-041)

### P-053 How D-031's #11a is implemented: glad's loader committed, its regeneration, its license terms

- **Choice**
  - **The files.** `third_party/glad/` holds `include/KHR/khrplatform.h`, `include/glad/gl.h` and `src/gl.c` as `third_party/glad/regenerate.sh` generated them, with the sizes and SHA-256s that the build check at `6a6661f` records for the files its release and debug builds generated (`eval/build_check/macos-2026-10-23-6a6661f.txt`, "Generated glad files, release vs debug"; `third_party/glad/README.md`).
  - **The library.** `add_library(glad_gl_core_41 STATIC third_party/glad/src/gl.c)` with the include directory and `${CMAKE_DL_LIBS}` public, which is what glad 2.0.8's `glad_add_library()` made of the same files for a static library (its `cmake/GladConfig.cmake`: no compile definition but for a shared library). The target keeps its name, so nothing that links it changes. glad is no longer fetched.
  - **The script.** `regenerate.sh <python3.13> <scratch>` creates a venv from the given interpreter with `jinja2==3.1.6` and `markupsafe==3.0.4`, the venv of `docs/BUILD.md` before D-031 (P-003, P-021); clones glad, checks that its tag `v2.0.8` still names `73db193f853e2ee079bf3ca8a64aa2eaf6459043`, the commit the build fetched (`macos-2026-10-23-6a6661f.txt`, "Dependencies fetched at configure time"), and checks that commit out; runs `python -m glad --out-path <dir> --api gl:core=4.1 --reproducible c` in glad's source directory, the command `glad_add_library()` ran (its `args.txt`); and compares each file's bytes with the committed one: exit status 0 when all three are identical, 1 when one differs or is missing, 2 when a step fails. The build check runs it (P-058).
  - **The license terms**, in `third_party/glad/README.md`: the SPDX line of `gl.h` and `gl.c`, `(WTFPL OR CC0-1.0) AND Apache-2.0`; glad's README on the generated code, quoted; that `khrplatform.h` carries the Khronos Group's notice at its top; and glad's `LICENSE` at the commit above for the generator and the Khronos files. No license text is copied. How the terms sit with GPL-3.0-or-later, and whether the texts belong next to the files, are left with D-008's open question.
  - **No Python.** With glad gone from FetchContent nothing calls `find_package(Python)`: Catch2 looks for Python only when it is the top-level project (its `CMakeLists.txt`), and the other dependencies' CMake files don't. The build check shows every line naming Python in each configuration's configure log, CMake cache and Ninja file (P-058).
- **Alternatives**
  - Another directory, such as `src/glad/`; another target name.
  - glad from PyPI (`glad2==2.0.8`) for the regeneration, rather than the git tag's commit the build fetched; the PyPI packages checked by hash (`pip --require-hashes`).
  - glad's `LICENSE` copied next to the files, or the texts of WTFPL, CC0-1.0 and Apache-2.0.
  - Regeneration as a CMake option that fetches glad again.
- **Rationale**
  - The committed files are the bytes every recorded build generated, and the script shows that the pinned generator still makes them; a moved tag would fail its commit check.
  - Keeping the target as glad made it keeps the rest of the build as it was.
  - The terms are stated as the files and glad state them; what they require next to a GPL-3.0-or-later program is the legal question D-008 leaves open.
- **Who**: agent (Claude)
- **Date**: 2026-10-24
- **Status**: confirmed by the owner (2026-10-26, D-041)

### P-054 How D-031's #11b is implemented: MIRAGE_HEADLESS, the presets, the Linux instructions

- **Choice**
  - **The option** `MIRAGE_HEADLESS`, off by default. On, CMake configures neither the player nor what only the player uses: OpenGL, GLFW, glad, stb, Dear ImGui, nativefiledialog-extended, and the snapshot check's `snapshot_diff` and `pathb_regression`; FetchContent fetches miniaudio, pugixml and Catch2. It builds `mirage_vmaf` and all of `mirage_tests`: that target links Catch2, FFmpeg, libvmaf and pugixml only, and none of its sources includes a header of OpenGL, GLFW, glad, Dear ImGui, nativefiledialog-extended or stb, directly or through another header. Off, the build is as before, with the player's dependencies grouped in one block of `CMakeLists.txt`.
  - **The presets.** `macos-headless`: `macos-release` (Ninja, Release, ffmpeg-full's pkg-config directory) with the option on, in `build/macos-headless/`, the configuration the build check verifies on macOS. `linux-release`: Ninja, Release, the option on, in `build/linux-release/`, no `PKG_CONFIG_PATH`, and a condition that offers it only on a Linux host, so on macOS it can't pick up Homebrew's plain `ffmpeg` through pkg-config's default path. No Linux debug preset.
  - **The Linux instructions** (`docs/BUILD.md`, step 6): what the headless build needs, read from `CMakeLists.txt` and the sources; the commands; `eval/run_all.sh` given the Linux build's program, FFmpeg and the model directory; marked as not built on Linux (MEASUREMENT PENDING).
  - **`eval/run_all.sh` is unchanged.** On Linux it builds the programs of the older commits as on macOS, with their `macos-release` preset, whose Homebrew `PKG_CONFIG_PATH` entry doesn't exist there. Those commits' `CMakeLists.txt` configure the player, so they need OpenGL, GLFW and GTK 3 (nativefiledialog-extended's Linux backend) development files and a Python 3 interpreter (glad's configure step) to configure; the Docker image has them (P-055).
- **Alternatives**
  - The option as `MIRAGE_BUILD_PLAYER`, on by default; the player left out automatically on hosts other than macOS.
  - stb and `snapshot_diff` kept in the headless configuration: they don't need the player's dependencies, but only the player's snapshot check uses them.
  - Only the VMAF tests in the headless configuration.
  - A Linux debug preset; a Linux preset with a `PKG_CONFIG_PATH`; the macOS presets limited to macOS hosts.
  - The macOS check through `-DMIRAGE_HEADLESS=ON` given to another preset, without a preset of its own.
  - A rule in `run_all.py` for building the older commits on Linux; they have no headless option, so it would still need their configure-time dependencies.
- **Rationale**
  - D-031's #11b: `mirage_vmaf`, `mirage_tests` and the eval tooling on Linux, the player macOS-only, and a CMake option without the player's dependencies.
  - A preset makes the macOS check of the headless configuration a step anyone can repeat with the FFmpeg of the other macOS presets, and its `mirage_vmaf` is byte for byte the release preset's (P-058).
- **Limits**: nothing has been built on Linux.
- **Who**: agent (Claude)
- **Date**: 2026-10-24
- **Status**: confirmed by the owner (2026-10-26, D-041)

### P-055 How D-031's #11c is implemented: the Dockerfile, not built

- **Choice**
  - **The base image**: Debian 13, `debian:trixie-20261020-slim@sha256:62bd423aeee912639ca8ee681c2b762cb3e25137e0a92b20be455898a9f034ad`, the image index Docker Hub's registry API named for the tags `trixie-20261020-slim`, `trixie-slim` and `13-slim` on 2026-10-24 (`docker/base-image.txt`, made by `docker/query_base_image.sh`). The index holds an image per platform, and Docker picks the host's.
  - **The sources**: FFmpeg 8.1.1 from ffmpeg.org and libvmaf 3.1.0 from GitHub's archive of its tag, each checked with `sha256sum` against the SHA-256 of the formula installed on the machine of the measurements; x264 at the git commit of the installed x264 r3222 formula, checked after the checkout (`eval/build_check/macos-2026-10-24-5ae44a4.txt`, "The sources of the installed ffmpeg-full, libvmaf and x264"). Each is configured as its formula configures it: x264 with the formula's options; libvmaf with `meson setup build libvmaf` and the options of Homebrew's `std_meson_args`, its model directory installed under `share/libvmaf/model`, and the build stopped unless libvmaf's configuration has its built-in models, for which libvmaf's build needs `xxd`; FFmpeg with the formula's options for what the evaluation uses, `--enable-shared --enable-pthreads --enable-version3 --enable-gpl --enable-gnutls --enable-libvmaf --enable-libx264`, and `--disable-doc`, without the formula's other external libraries, its macOS options and `ffplay`.
  - **The repository**: the build context is the `.git` directory alone (`.dockerignore`); a first stage clones it with `git clone --no-local --single-branch`, and the image gets that clone: the commit checked out in the context, its branch's history, a clean working tree, and none of the context's other branches or untracked files.
  - **The programs**: `mirage_vmaf` and `mirage_tests` with the `linux-release` preset.
  - **Debian's packages** come from Debian's archive as it is when the image is built, not pinned; the image lists their versions in `/usr/local/share/mirage-image/packages.txt`. Besides the build tools: git, Python 3, `xxd`, the development files of GnuTLS, zlib and bzip2, and those of OpenGL, GLFW and GTK 3, which the older commits' `CMakeLists.txt` need to configure (P-054).
  - **The command**: `ENTRYPOINT` `eval/run_all.sh --mirage-vmaf build/linux-release/mirage_vmaf --ffmpeg /usr/local/bin/ffmpeg --model-dir /usr/local/share/libvmaf/model`, `CMD` `/out`, an empty directory mounted from the host; `run_all.sh` builds the older programs itself. It runs as root.
  - **Not built**: the machine has no container runtime (D-031's known limit). The Dockerfile's header, `docker/README.md`, `docs/BUILD.md` and `eval/README.md` say so.
- **Alternatives**
  - Ubuntu 24.04, or another date of Debian 13.
  - Debian's packages from `snapshot.debian.org` at the base image's date, or each pinned by version.
  - Debian's own libx264.
  - FFmpeg with all the formula's external libraries.
  - A copy of the context's working tree instead of a clone of its `.git`; all its branches.
  - The older programs built into the image, or the image's command leaving out the steps that need them.
  - A user other than root.
- **Rationale**
  - D-031's #11c: a base image pinned by digest, FFmpeg 8.1.1 and libvmaf built from release sources checked by SHA-256 at the versions of the measurements, `mirage_vmaf` built from the repository, `eval/run_all.sh` as the command.
  - The installed formulae are the sources the measured libraries were built from; Homebrew's current formulae name newer versions ("installed vs current stable" in the same record).
  - The formula's options for the parts the evaluation uses keep the image's FFmpeg like the measured one where the scores and the clips depend on it, without the libraries nothing of the evaluation calls.
  - A clone of a commit gives `run_all.sh`'s records a clean tree and a commit to cite.
  - Without the older commits' configure-time dependencies `run_all.sh` couldn't build their programs.
- **Limits**: not built or run, so whether it builds, and whether its scores equal those measured on Apple Silicon, are MEASUREMENT PENDING; Debian's packages are not pinned; in the image the libvmaf package version of D-006 is `unknown` (`docker/README.md`).
- **Who**: agent (Claude)
- **Date**: 2026-10-24
- **Status**: confirmed by the owner (2026-10-26, D-041)

### P-056 The README after D-031, and vcpkg.json removed

- **Choice**
  - `README.md`: the quick start, the release build and the test section give way to a pointer to `docs/BUILD.md`, with a note on the headless, Linux and Docker builds and that the last two aren't built; the run commands stay, with `mirage_vmaf --help` added.
  - Corrected from the repository's files: the tests (`mirage_tests`, `docs/BUILD.md` step 4, instead of 34 `ctest` tests of `NetworkLogger` and `ManifestParser`); the project tree (`tools/`, `third_party/glad/`, `docs/`, `eval/`, `docker/`, the VMAF sources, `Clock.h` instead of `Clock.cpp/h`, the four presets, `mirage_tests` instead of two test files); the common issues (no jinja2 issue since the build runs no Python; ffmpeg-full's pkg-config directory, which Homebrew doesn't link into its prefix; built-in models loaded by version and model files by `mirage_vmaf --model-file`, instead of a model path in `VMAFAnalyzer.cpp` and `LIBVMAF_MODEL_PATH`); the development workflow's test command. The FetchContent list, the first configure's time and the linker warning went with the build part.
  - Left as they were: the controls, the VMAF menu, the thread model and the license section, which need the player running to check, or which no file contradicts. The thread model lists fewer threads than the code starts (subtitle, playlist and network report threads among them); it doesn't say it lists all.
  - `vcpkg.json` removed: no reference to vcpkg or to a toolchain file in `CMakeLists.txt`, `CMakePresets.json`, the scripts, `src/`, `tests/` or `tools/` (`git grep`). It is still named in the original plan (`plan/`), in the gap report and in two committed `build.txt` files, which stay as they are.
- **Alternatives**: a three-line quick start kept in the README; the thread model completed from the code.
- **Rationale**: D-031: one place for the build steps, which the build checks verify, and a README whose facts match the repository.
- **Who**: agent (Claude)
- **Date**: 2026-10-24
- **Status**: confirmed by the owner (2026-10-26, D-041)

### P-057 A test fixed: a stop token that outlives the context it guards

- **Choice**: `tests/test_hls_variants.cpp`, test case `HLS master → variant playlist: FFmpeg structure, open_variant checks, same timeline`, passed `ss.get_token()`, a temporary, to `ffopen::open_variant` and then read packets from the context it opened. The context's interrupt callback keeps a pointer to the token, which `src/FfOpen.h` requires to outlive the context, so after the call the callback read a token that no longer existed. The token is now a named variable (`a0d69fc`). The test only; `src/FfOpen.*` and the player's helper decoders, which pass tokens that outlive their contexts, are unchanged. It came up while the headless configuration, a release build, was tried in scratch, whose runs aren't committed; no committed record ran a release build's tests before the build check at `5ae44a4`, which runs the fixed test in the debug and the headless build (P-058).
- **Alternatives**: leaving the test as it was, as a failure of release builds only; running the headless build's tests from a debug build; `open_input` keeping its own copy of the token, a change to code the player's helper decoders use (D-007).
- **Rationale**: the test broke the contract of the function it tests, and the tests of the headless configuration are part of D-031's Linux build; the code under test does what its header says.
- **Who**: agent (Claude)
- **Date**: 2026-10-24
- **Status**: confirmed by the owner (2026-10-26, D-041)

### P-058 The build check at 5ae44a4, after D-031's build changes

- **Choice**
  - `eval/build_check/run_build_check.sh` (P-007, P-022) changed with D-031: the release, debug and headless presets configured and built with nothing more than `docs/BUILD.md` gives, no glad venv; every line naming Python in each configuration's configure log, CMake cache and Ninja file; the unit tests of the debug and the headless build; the SHA-256 of the three builds' `mirage_vmaf` and whether the release and headless ones are identical; the committed glad files and a run of `third_party/glad/regenerate.sh` with the given Python 3.13; and the `url` and `sha256`, or git `revision`, of the installed ffmpeg-full, libvmaf and x264 formulae, with the x264 and libvmaf that ffmpeg-full's libraries link, which `docker/Dockerfile` pins. Its listing of the FetchContent dependencies reads declarations inside an `if()` block too.
  - One run, from a clean worktree of `5ae44a4`, the commit after the script's change and after every change to the build of this round; its output committed verbatim as `eval/build_check/macos-2026-10-24-5ae44a4.txt`. After `5ae44a4` the build changed in no file: the commits after it are documents, the record and a docstring of `eval/run_all.py`.
- **Alternatives**: the venv steps kept as well; the Python suites of `eval/` in the check too; a build of the commit before this round for a comparison of `mirage_vmaf`.
- **Rationale**: the record backs every statement of `docs/BUILD.md` about the build after D-031, as P-007 has it.
- **Result** (`eval/build_check/macos-2026-10-24-5ae44a4.txt`):
  - The release, debug and headless presets configured and built with exit status 0, and no line of the nine files names Python ("Python in the configure and the build").
  - The headless configuration fetched miniaudio, pugixml and Catch2 only, built `mirage_vmaf` and `mirage_tests` and neither `mirage` nor `snapshot_diff`, and its `mirage_vmaf` is identical to the release preset's, SHA-256 `9f04085f73440a9c9969f9bf6a86767eaf9ade89ae8ca393f8b6c99bb78b9b06`, which no committed measurement's `build.txt` names.
  - Every unit test passed in the debug build and in the headless build: 311 test cases each, with 111765 and 111752 assertions; the subtitle test of D-032 passed in a clean checkout.
  - `regenerate.sh` made glad's three files again with the bytes of the committed ones; the six FetchContent dependencies are at the commits the check at `6a6661f` fetched; CMake offers `macos-debug`, `macos-release` and `macos-headless` on the machine, not `linux-release`.
  - The installed formulae name the sources the Dockerfile pins: `ffmpeg-8.1.1.tar.xz` with SHA-256 `b6863adde98898f42602017462871b5f6333e65aec803fdd7a6308639c52edf3`, libvmaf's `v3.1.0.tar.gz` with `80090e29d7fd0db472ddc663513f5be89bc936815e62b767e630c1d627279fe2`, and x264's commit `b35605ace3ddf7c1a5d67a2eb553f034aef41d55` (r3222).
- **Limits**: one machine with its Homebrew packages, as P-022's; the player's window wasn't opened; neither the Linux preset nor the Docker image was built.
- **Who**: agent (Claude)
- **Date**: 2026-10-24
- **Status**: confirmed by the owner (2026-10-26, D-041)

### P-059 The full-length §5 report with the defaults of D-022, D-024, D-025, D-027 and D-028

- **Choice**
  - Build the release `mirage_vmaf` in a new worktree of `a5b3cc5`, the branch's head when the run started, release preset, the `mirage_vmaf` target only (`eval/consistency/defaults-full/build.txt`). After `5ae44a4` only documents, records and a docstring of `eval/run_all.py` had changed (P-058), and the program has the SHA-256 of the release and headless builds of the build check at `5ae44a4`, `9f04085f…`.
  - From that worktree, run `eval/consistency/run_delta.sh` without `--frames`, `--scaler` or `--model` on the four pairs of D-018, `--jobs 4`: so with the delta tool's defaults since D-024 and D-025 on both sides, bicubic and vmaf_v0.6.1, 4 libvmaf threads and the threshold 0.01 (`eval/consistency/defaults-full/plain/`). Its `run.cmd.txt` has `--scaler bicubic --model vmaf_v0.6.1`, the settings the run had, since `run_delta.py` writes every option, the defaults included; that the command gave neither `--scaler` nor `--model` is the agent's account, which no committed output records (P-064). The inputs are read from Apple's CDN, as in every committed run.
  - After committing the run: `pooling.py --delta-run eval/consistency/defaults-full/plain --check-pooled` from the clean tree at `8e61d95` (`eval/pooling/defaults-full/`); the steps `defaults-full`, with the head's program and bicubic named, and `pooling-defaults-full` in `eval/run_all.sh`, which `--skip-full` leaves out with the two earlier steps over every frame (`54fa9a2`); and `checks.txt` from the clean tree at `54fa9a2`, each command with its output.
  - The full-length report with bilinear, `eval/consistency/acceptance-full/`, stays committed as the record it is (D-024).
- **Alternatives**
  - `--scaler bicubic` and `--model vmaf_v0.6.1` named in the run.
  - `--jobs 1`, one scoring process at a time.
  - A build in the main working tree, as P-026 did.
- **Rationale**
  - D-024 asks for the full-length report of D-018 made again with bicubic. A run that names no scaler or model has the delta tool's defaults, as `defaults-300` had (P-041); `mirage_vmaf`'s own default is shown by the direct runs of `defaults-300/checks.txt`, check 4.
  - `--jobs` doesn't enter the scores (P-026); with 4 the run takes about as long as `acceptance-full`, and check 8 compares its first 300 frames with `defaults-300`, made one process at a time.
  - A new worktree ties the program to its commit (P-034, P-041).
- **Result** (`eval/consistency/defaults-full/checks.txt`): every pair passes (check 13). In each pair both sides scored the same 53946 pairs at the same timestamps and every score agrees at the 6 decimals of FFmpeg's log, a largest |delta| of 0.000000 (checks 4 and 13). Both sides used bicubic and vmaf_v0.6.1, the delta tool's defaults: `run.cmd.txt` has them, and each pair's commands give them to both sides (check 3); that the run named neither, which check 3's heading states, no output of the check shows (P-064). `mirage_vmaf` paired every frame, with no failure and one libvmaf context per pair (checks 5 and 6), and its conversions are FFmpeg's, gear2 and gear1 from smpte170m to bt709 (check 7). Frames 0 to 299 have the scores of `defaults-300` on both sides (check 8). The nine pooled values of each report are those `pooling.py` computes at full precision, and its mean, minimum and harmonic mean FFmpeg's at 6 decimals (checks 9 and 10; `eval/pooling/defaults-full/pooling.md`). Against `acceptance-full` no frame scores lower, and the scores rise by 5.863072 to 10.983899 on average per pair (check 11). With the three `showinfo` filters of P-047, FFmpeg's verbose log of a pair holds 91659880 to 92092360 bytes, 1877848 to 1903556 bytes compressed (check 12). Each side of each pair took 1250.509 to 1282.152 s (check 13).
- **Who**: agent (Claude)
- **Date**: 2026-10-24
- **Status**: confirmed by the owner (2026-10-26, D-041)

### P-060 The records at the end of the second round of Phase 1: the unit tests, and a rerun of every step

- **Choice**
  - The unit test record of P-028 and P-032 again, from the clean main working tree at `12715a6`, whose code and tests are those of `54fa9a2`, the last commit of this round that changes code or tests (`eval/test_runs/macos-2026-10-24-12715a6.txt`). It shows the changes to the C++ sources, CMake files and scripts since the build check at `5ae44a4`; instead of whether the subtitle fixture is present, that no source or test names its directory any more (D-032); and it runs the Python suites with `TMPDIR` in a scratch directory outside the repository.
  - `eval/run_all.sh` with no program given and `--jobs 4`, every step, the four over every frame included, from a new clean worktree of `61241e2`, the commit after the test record, with its output directory and `TMPDIR` outside the repository; its record is committed as P-032's is (`eval/run_all/2026-10-24-full/`).
- **Alternatives**
  - `--skip-full`, as the reruns of this round before it (P-037, P-042, P-046, P-049, P-052).
  - The unit tests in a clean worktree, as the build check runs them (P-058).
- **Rationale**
  - The PR's test record has to be of the code it merges (P-032).
  - The steps over every frame were last rerun with the program and the delta tool of `9855319` (P-032). Since then D-022, D-024, D-027, D-028 and D-029 changed the program and the delta tool, and the reruns left those steps to the full-length report with bicubic; the rerun of `acceptance-full` with the head's program and delta tool shows whether any of it moved a score of the bilinear report, and the rerun of `defaults-full` that the new report reproduces.
- **Result** of the unit tests (`eval/test_runs/macos-2026-10-24-12715a6.txt`): `mirage_tests '~[audio]'` passed at the first run, 111752 assertions in 311 test cases, and the four Python suites passed, 27, 132, 11 and 16 tests.
- **Result** of the rerun (P-062; `eval/run_all/2026-10-24-full/`): every step but `defaults-full` and `pooling-defaults-full` found everything as committed, `acceptance-full` and `pooling-full` among them. The machine's sleep cut those two short; rerun on their own, they found everything as committed (`eval/run_all/2026-10-24-defaults-full/`).
- **Who**: agent (Claude)
- **Date**: 2026-10-24
- **Status**: confirmed by the owner (2026-10-26, D-041)

### P-061 Information for D-011: candidate source clips, examined without downloading them

- **Choice**
  - Eight public clips from four sources as candidates for D-011's mezzanines, each with a Creative Commons license on an official page and a stable download address: Netflix's El Fuente sequences "Boat" and "Food Market" (4096x2160, 10-bit 4:2:0, in Netflix's open content bucket and in Xiph.org's test media collection), the 10-bit SDR source D-026's measurement needs; three SDR sequences of SVT's Natural Complexity suite (3840x2160 at 50 fps, 12-bit 4:4:4 JPEG 2000, lossless); and Xiph.org's YUV4MPEG2 copies of three Blender Foundation films, the Sintel trailer, Big Buck Bunny and Elephants Dream (1920x1080 at 24 fps, 8-bit 4:2:0).
  - `eval/streams/d011-candidates-2026-10-24.txt`, made from the clean tree at `dd9a007`, each command with its output: the sentences of each official page that name a license, before any reader comments; the bucket's listing and its license file; the copyright files Xiph.org keeps next to its copies of El Fuente; SVT's FTP listing and SHA-256 list; ffprobe of three SVT files over FTP; each YUV4MPEG2 file's header line, and its frame count from its size, read from its first and last bytes; each file's HTTP headers. No clip was downloaded.
  - The summary goes into `docs/PHASE1_DECISIONS_PENDING.md`, "D-011", with no recommendation: the clips and the encoding parameters are the owner's (D-011).
- **Alternatives**
  - Other sources: Netflix's other titles, Xiph.org's other test sequences, EBU or ITU test material under other terms; the DASH-IF and Unified Streaming streams that the work order's §8 names, which are streams without a mezzanine.
  - Downloading the clips, to decode their pictures and checksum them.
  - The pages read through a summarizing fetch rather than as their own text.
- **Rationale**
  - The license terms have to come from the official pages, and the properties without downloading tens of gigabytes; a record of commands and their outputs is what the pending document's numbers rest on.
  - A YUV4MPEG2 header gives the size, frame rate, chroma format and bit depth exactly, and its frame count follows from the file's size; ffprobe can't read an xz-compressed file without decompressing it from the start.
- **Limits**: what the pages and files said on 2026-10-24. For El Fuente, Netflix's page and its bucket's license file name the Creative Commons Attribution 4.0 license, where the copyright files of 2015 at Xiph.org name Attribution-NonCommercial-NoDerivatives 4.0; which terms hold is not settled here. The El Fuente files of Netflix's bucket and of Xiph.org have the same sizes but weren't compared byte for byte. The SVT sequences' color range is not tagged and their transfer is unknown to ffprobe; the YUV4MPEG2 files carry no color tags at all.
- **Who**: agent (Claude)
- **Date**: 2026-10-24
- **Status**: confirmed by the owner (2026-10-26, D-041)

### P-062 The rerun of every step at 61241e2, which the machine's sleep cut short, and the rerun of its two unfinished steps

- **Choice**
  - Commit the record of P-060's rerun of every step as it ended, in `5908e3b` (`eval/run_all/2026-10-24-full/`): the files every record in `eval/run_all/` keeps, and besides them the files of the failed `defaults-full` run that show why it failed (the run's reports, environment and command, and of the two failed pairs their commands, reports and both programs' stderr logs), the machine's sleep and wake events during the run from macOS's power management log, `pmset -g log`, with their times in UTC (`power_log.txt`), and a README that says what happened.
  - The `mirage_vmaf` of `gear2_vs_gear5` was stopped with SIGTERM by the workflow running this stage, before the delta tool's own limit of 6 h per scoring process (`run_delta.py --timeout`) would have stopped it. What the committed files show of it: its stderr log has two lines about the playlists' MIME type and otherwise FFmpeg's "Invalid timestamps" warnings, as the log of the `mirage_vmaf` of `gear1_vs_gear5`, which ran to its end, has too, and no line with "error", "fail" or "timed out"; and it exited with status -15 after 5801.1 s of the time the machine was awake (`logs/defaults-full_plain.log`; `consistency/defaults-full/plain/gear2_vs_gear5/delta.md`). What the workflow saw that made it stop the process is in no committed file, so nothing here rests on it. The step it belonged to, `defaults-full`, then failed, and `pooling-defaults-full` found no report to read.
  - Then the two steps that didn't complete, on their own: `eval/run_all.sh <out_dir> --only defaults-full,pooling-defaults-full --jobs 4` with no program given, from a new clean worktree of `5908e3b`, the commit of the first record, with its output directory and `TMPDIR` outside the repository, under `caffeinate -i -m -s`; its record is committed in `eval/run_all/2026-10-24-defaults-full/` (`37fc66e`), as that of P-027's run of two steps is in `eval/run_all/2026-10-23-full/`. It is the second attempt. The first, from another new clean worktree of `5908e3b`, was stopped by the agent and left no record, since `run_all.py` writes its record when it ends; what the agent saw of it is in no committed file, so nothing here rests on it.
  - No code changed for it. Whether the analyzer should limit its network reads, which FFmpeg 8.1.1's defaults leave without a time limit (read from its sources), is an open item for the owner ("A network read without a time limit" in `docs/PHASE1_DECISIONS_PENDING.md`).
- **Alternatives**
  - Every step again, from a new worktree.
  - Only the rerun of the two steps committed, or the first record with only the usual files.
  - The process left to the 6 h limit.
- **Rationale**
  - Every other step of the first rerun found everything as committed, and the two that didn't complete need no output of the others (`pooling-defaults-full` needs only `defaults-full`), so `--only` reruns what is missing, as the record `2026-10-23-full/` reran the full-length steps alone (P-027).
  - The first rerun is a record as it ended, a failure included. Why it failed is in files the record holds: the sleep in the power log, the lost connections in the programs' logs, the stop in the delta report.
  - A scoring process stopped by its 6 h limit fails its pair as well; the record shows the stop as it was made, with its exit status.
- **Result** of the rerun at `61241e2` (`eval/run_all/2026-10-24-full/rerun_check.md`, `run_all.md`, `README.md`):
  - 23 of its 25 steps found everything as committed. Among them `acceptance-full` and `pooling-full`: the head's program and delta tool give every pair of the full-length report with bilinear the committed verdict, Mirage's per-frame scores at full precision and every libvmaf metric of FFmpeg's logs, though its program, `9f04085f…`, is not the one that made it, `3633c43e…`. The programs built from `83c8ed6`, `d993686` and `e8b867f` have the SHA-256s of the runs they reran.
  - In `defaults-full`, `gear4_vs_gear5` and `gear3_vs_gear5` have every verdict and per-frame score of both sides as committed. While `gear2_vs_gear5` and `gear1_vs_gear5` were scored, the machine went to sleep because its lid was closed, on battery, from 2026-10-24T20:16:34Z to 22:19:35Z, waking in between only for maintenance, 5 to 19 s at a time (`power_log.txt`). `caffeinate -i` keeps a Mac from idle sleep, not from sleep with its lid closed. The programs then logged TLS reads that timed out and a host name that didn't resolve, and FFmpeg's hls demuxer skipped each segment it couldn't open: in `gear1_vs_gear5`, `mirage_vmaf` scored 28525 frame pairs and FFmpeg 28704, and in `gear2_vs_gear5` FFmpeg 29597; `mirage_vmaf` of `gear1_vs_gear5` counted 395 of 28920 frames as failed, 348 of them after a discontinuity, and warned (D-028; its `mirage.stdout.txt`). The `mirage_vmaf` of `gear2_vs_gear5` logged no error and was stopped as described above (`delta.md`: exit status -15). `pooling-defaults-full` didn't run.
  - The times the tools record count only the time the machine was awake: they come from Python's `time.monotonic()`, `mach_absolute_time()` on macOS, which stops while the machine sleeps. `run_all.md` gives 10127.3 s for a run whose start and end are 4 h 50 min apart.
- **Result** of the rerun of the two steps (`eval/run_all/2026-10-24-defaults-full/rerun_check.md`, `run_all.md`): both found everything as committed: every pair's verdict, all 53946 per-frame scores of every pair on Mirage's side at full precision, every libvmaf metric of FFmpeg's logs and every pooling series. The program it built from `5908e3b` has the SHA-256 of `eval/consistency/defaults-full/build.txt`, `9f04085f73440a9c9969f9bf6a86767eaf9ade89ae8ca393f8b6c99bb78b9b06`. 3146.5 s of wall time, the build included, of which 3055.2 s for `defaults-full`; each side of each pair took 1453.8 to 1535.4 s (`logs/defaults-full_plain.log`). The run's start and end, 2026-10-25T00:08:21Z and 01:00:48Z, are as far apart as its wall time, so the machine was awake throughout.
- **Who**: agent (Claude)
- **Date**: 2026-10-24
- **Status**: confirmed by the owner (2026-10-26, D-041)

### P-063 A reference whose frames change size is not scored

- **Choice**
  - The analyzer that the player and `mirage_vmaf` share ends the analysis with an error when the reference frame of a pair has another size than the one the reference's decoder had when it was opened, the size every pair is scored at (`score_pair()` in `src/VMAFAnalyzer.cpp`). The error names both sizes and the reference frame's position in its input. `mirage_vmaf` then writes no report and exits with status 1 (P-006), and the player's VMAF panels get the error as they get the analyzer's other errors (not seen on screen). `mirage_vmaf --help` says so.
  - Before, read from the code: a yuv420p reference's frames of another size went through `sws_scale()` with the context made for the first size, the decoder's current height as the slice height; a reference in another pixel format was converted back to the first size by D-022's conversion; either way without an error or a warning.
  - A distorted input whose frames change size is scaled frame by frame to the reference's size, as before (`vmafcolor::convert()`).
  - `tests/test_vmaf_analyzer.cpp` writes MPEG-TS clips whose MPEG-2 stream changes size midway, in yuv420p and in yuv422p (D-022's conversion), with MPEG-2's low-delay flag so that FFmpeg's decoder keeps the frame before the change. It checks the error, that the frames before the change are scored with a frame limit that stops there, and that a distorted input whose size changes is scored without a failure.
- **Alternatives**
  - Converting each reference frame of another size to the first size, as D-022's conversion did for references in other pixel formats.
  - Scoring each run of frames of one size in a libvmaf context of its own, at that size, with the distorted frames scaled to it.
  - A warning instead of an error; the size of the reference's first decoded frame instead of the decoder's when it was opened.
- **Rationale**
  - The decisions don't cover a reference whose size changes. FFmpeg's libvmaf filter takes inputs of one size only (`input width must match`, `eval/consistency/ffmpeg-libvmaf-filter/checks.txt`, check 4), so FFmpeg has no score for such pairs to match, and the copy of a yuv420p reference read frames of another size with the first size's geometry.
  - An error leaves no report that could pass for a complete one (P-006), and changes nothing for a reference whose size stays the same.
- **Limits**: no committed run has an input whose size changes; what FFmpeg's §5 graph does with such a reference, or with such a distorted input, is not measured in a committed run (MEASUREMENT PENDING).
- **Who**: agent (Claude)
- **Date**: 2026-10-26
- **Status**: confirmed by the owner (2026-10-26, D-041)

### P-064 run.cmd.txt names the options its command line gave

- **Choice**: `eval/consistency/run_delta.py` and `ladder_check.py` write, before a run's command in `run.cmd.txt`, a comment line with the options the run's command line gave, by their long names, in the order given (`given_options()`: the arguments parsed again with every default suppressed, so that an abbreviation or `--name=value` counts as the option it names). The command keeps every option the run had, the defaults included, which `eval/run_all.sh` reads. Runs made before this change, `defaults-300/` and `defaults-full/` among them, have no such line; their command blocks in `eval/consistency/README.md` are the commands as the agent gave them.
- **Alternatives**
  - The arguments as given, with their values, each local path replaced by its placeholder (P-011) again.
  - The command with every option only, as before.
  - The same line in the run's `delta.json` as well.
- **Rationale**
  - A run made to show the tool's defaults, such as `defaults-300/` (P-041) and `defaults-full/` (P-059), has `--scaler bicubic --model vmaf_v0.6.1` in its `run.cmd.txt` whether or not they were typed, so no committed output says that the defaults were used without naming them. The names of the options given say it without repeating the values the command has, and without paths.
- **Who**: agent (Claude)
- **Date**: 2026-10-26
- **Status**: confirmed by the owner (2026-10-26, D-041)

### P-065 The records after the review fixes: the unit tests at a4692a2, and a rerun of every step, which the machine's sleep cut short

- **Choice**
  - The unit test record of P-028, P-032 and P-060 again, from the clean main working tree at `a4692a2`, the last commit of the review fixes that changes code, tests or scripts (`eval/test_runs/macos-2026-10-26-a4692a2.txt`).
  - `eval/run_all.sh` with no program given and `--jobs 4`, every step, the four over every frame included, from a new clean worktree of `a4692a2`, with its output directory and `TMPDIR` outside the repository. The machine's sleep cut it short, and its record is committed as it ended, as P-062's is, with the failed run's reports and logs and the machine's sleep and wake events (`eval/run_all/2026-10-26-fix/`).
  - After the machine woke, the four scoring processes still running were sampled twice, 120 s apart, before they were stopped with SIGTERM, and the samples are committed with the record (`stall_check.txt`), so that what is said about them rests on a committed file.
  - The two steps the sleep cut short rerun on their own, `eval/run_all.sh <out_dir> --only defaults-full,pooling-defaults-full --jobs 4`, from a new clean worktree of `1f7d42d`, the commit of that record (`eval/run_all/2026-10-26-defaults-full/`).
- **Alternatives**
  - Waiting for the stalled processes: they read without a time limit (P-062), so only the delta tool's 6 h limit would have ended them.
  - Rerunning every step again, not only the two.
  - Not committing the record that was cut short: its other 23 steps are the only rerun of them with the program built after P-063 and P-064.
- **Rationale**
  - P-063 changed the analyzer, and P-064 the delta tool and the ladder check, after the last rerun of every step (P-060, P-062). The rerun shows whether either changed a committed verdict or score.
  - A record that is cut short is kept as it ended, with what shows why, as P-062's is: committed outputs aren't edited afterwards, and the two steps' rerun stands on its own record.
- **Result** of the unit tests (`eval/test_runs/macos-2026-10-26-a4692a2.txt`): `mirage_tests '~[audio]'` passed at the first run, 112039 assertions in 312 test cases, one more case than at `12715a6`, P-063's; and the four Python suites passed, 27, 133, 11 and 16 tests.
- **Result** of the rerun at `a4692a2` (`eval/run_all/2026-10-26-fix/`): 23 of its 25 steps found everything as committed, `acceptance-full` and `pooling-full` among them. The program it built from `a4692a2`, SHA-256 `217cc2948bf361aa11a37f4aea467ffe1caa30ab251943ba18b72c55005c6f10`, which no earlier run's `build.txt` names, gives every run it reran that was made after D-016 by another build the committed verdicts and scores; the programs built from `83c8ed6`, `d993686` and `e8b867f` have the SHA-256s of the runs they reran (`rerun_check.md`). In `defaults-full`, `gear4_vs_gear5` and `gear3_vs_gear5` were as committed. The machine went to sleep with its lid closed at 2026-10-26T19:51:20Z, while the other two pairs were being scored, and woke at 21:12:21Z (`power_log.txt`). Their four scoring processes, `mirage_vmaf` and `ffmpeg` alike, had last written their stderr logs at 19:51:16Z and 19:51:17Z, logged no error, and after the wake used 0.05 s of CPU time each in 120 s (`stall_check.txt`); they were stopped with SIGTERM. `pooling-defaults-full` had no reports to read (`README.md`).
- **Result** of the rerun of the two steps (`eval/run_all/2026-10-26-defaults-full/rerun_check.md`, `run_all.md`): both found everything as committed: every pair's verdict, all 53946 per-frame scores of each of the four pairs on Mirage's side at full precision, every libvmaf metric of FFmpeg's logs and every pooling series. The program it built from `1f7d42d` has the SHA-256 of the one built from `a4692a2`, `217cc294…`. It took 2719.8 s of wall time, the build included, of which 2666.9 s for `defaults-full`.
- **Who**: agent (Claude)
- **Date**: 2026-10-26
- **Status**: confirmed by the owner (2026-10-26, D-041)

### P-066 How D-035 to D-038 are implemented, the negotiation cases' run, and the records after them

- **Choice**
  - **D-036.** `src/VMAFNet.h`, header-only since `mirage_vmaf` doesn't link the player's `src/FfOpen.cpp`, holds the limits: `timeout` and `rw_timeout` of 5 s (`5000000` µs, FfOpen's values) for an http(s), rtmp or rtsp URL, FfOpen's rule, and an interrupt callback whose opaque is a `std::stop_token`. The analyzer's `DecodeCtx::open()` allocates the format context, sets the callback on the analysis's stop token and passes the limits to `avformat_open_input()`; `vmafladder::read_master()` passes the limits to `avio_open2()`, without a callback, since `mirage_vmaf` runs it synchronously. None of FfOpen's other options (segment extensions, `http_multiple`) is added. `mirage_vmaf --help` states the limits. Tests (`tests/SilentServer.h`, a local server that accepts connections and sends nothing): the analyzer's open and the ladder's master read fail within 4 to 15 s, where the server would hold the connection for 30 s, and `cancel()` returns within 2 s of a read that waits; with the limits and the callback taken out, the three fail after the server's 30 s (a scratch run, not committed).
  - **D-037.** `vmafpool::pool()` takes the libvmaf contexts' first pairs (`context_starts`; pair 0 always starts one) and reports `min_without_context_first_frames`, the smallest score of the pairs that start no context, `null` when every pair starts one; the report's `pooled` object and `--help` have it after `min_without_first_frame`, which stays as D-027 has it. `eval/pooling/pooling.py` doesn't compute the new value, so its `--check-pooled` checks D-027's nine values as before, and the committed pooling records reproduce.
  - **D-038.** CMake's cache variable `MIRAGE_LIBVMAF_PACKAGE` gives the package version where the library's real path names none; a version the path names wins, with a warning when the two differ. `run_delta.py --ffmpeg-libvmaf-package` does the same for FFmpeg's side and is recorded in `run.cmd.txt`; `run_all.py` passes it to every delta run. The Dockerfile configures with `-DMIRAGE_LIBVMAF_PACKAGE="${LIBVMAF_VERSION}"`, and its entry point gives `--ffmpeg-libvmaf-package 3.1.0`, the `LIBVMAF_VERSION` it builds, written out since an exec-form entry point doesn't expand build arguments. Not built (no container runtime; MEASUREMENT PENDING).
  - **D-035's run.** `color_cases.py --set negotiation`: (a) the full range H.264 reference of the format cases, decoded as yuvj420p, against a distorted input without a range tag, with the limited range 10-bit FFV1 reference against the same input as its control, and (b) the 10-bit reference against a gray and an RGB FFV1 distorted input; FFV1 gives the planar RGB clip back as bgr0, which the clip states. `run_delta.sh` with its defaults, bicubic among them, the first 10 frames, with a release `mirage_vmaf` built in a clean worktree of `da0464c`; committed as `eval/consistency/negotiation-cases/` with `build.txt`, the clips' record and `checks.txt`, and the `run_all.sh` steps `negotiation-clips` and `negotiation-cases`.
  - **The records after them.** The unit test record of P-065 again, from the clean main working tree at `bbc669d`, the last commit that changes code, tests or scripts (`eval/test_runs/macos-2026-10-26-bbc669d.txt`), and `eval/run_all.sh` with `--jobs 4`, every step, from a new clean worktree of `bbc669d`. A process that had stopped writing its log and the machine's sleep cut that run short, and its record is committed as it ended, as P-062's and P-065's are, with the failed run's reports and logs, the machine's sleep and wake events and the stopped process's CPU times (`eval/run_all/2026-10-26-d035/`). The two steps it didn't finish were rerun on their own, `eval/run_all.sh <out_dir> --only defaults-full,pooling-defaults-full --jobs 4`, from a new clean worktree of `953d42e`, the commit of that record (`eval/run_all/2026-10-27-defaults-full/`).
- **Alternatives**
  - D-036: `ffopen::open_input()` itself, with its other options and the network logger, in the player's analysis only; an option of `mirage_vmaf` for the limit (option 4, not chosen).
  - D-037: other names, such as `min_excluding_context_starts`; computing the value in `pooling.py` too, which would change the committed pooling records' series.
  - D-038: a variable that overrides the path's version; an environment variable for the delta tool.
  - D-035: other clips for (a), such as a 10-bit full range reference, and another frame count; the delta tool's old bilinear default, as the format cases.
- **Rationale**: each follows the decision's wording with the least change to what exists: the player's own limits and rules, D-027's value untouched, the version from the path where Homebrew gives it. The negotiation cases use the clips and options of the earlier synthetic runs where they can, with today's defaults.
- **Result** of the negotiation cases (`eval/consistency/negotiation-cases/checks.txt`): all four pass, every frame within FFmpeg's 6 decimals (check 4). In n01 both tools make the distorted input without a range tag full range, `bt709/unknown -> bt709/pc`, against the full range reference (checks 3 and 5); in n02, the control, limited range. `mirage_vmaf` warns that bgr0's conversion isn't checked byte for byte against FFmpeg's, and the delta tool that FFmpeg's log names more conversions of the gray input than `mirage_vmaf`'s report (check 6).
- **Result** of the unit tests (`eval/test_runs/macos-2026-10-26-bbc669d.txt`): `mirage_tests '~[audio]'` passed at the first run, 112082 assertions in 317 test cases, and the four Python suites passed, 28, 136, 11 and 16 tests.
- **Result** of the rerun at `bbc669d` (`eval/run_all/2026-10-26-d035/`): 25 of its 27 steps found everything as committed, `acceptance-full`, `pooling-full`, `negotiation-clips` and `negotiation-cases` among them. The program it built from `bbc669d`, SHA-256 `aaac3630522dc4261f6fa27bb8e81dc66a64ba9860292ecdeae5e9164fb372d3`, has that of the negotiation cases' run, and gives every run it reran that was made after D-016 by another build the committed verdicts and scores; the programs built from `83c8ed6`, `d993686` and `e8b867f` have the SHA-256s of the runs they reran (`rerun_check.md`). In `defaults-full`, `gear4_vs_gear5` was as committed. The `ffmpeg` of `gear2_vs_gear5` last wrote its stderr log at 2026-10-26T23:59:41Z, the machine went to sleep with its lid closed at 2026-10-27T00:03:35Z and woke for good at 17:06:51Z (`power_log.txt`), and after the wake that process used 0.04 s of CPU time in 120 s; it was stopped with SIGTERM (`stall_check.txt`). The stderr logs of `mirage_vmaf` in the three other pairs hold network reads that timed out ("Operation timed out"), and its reports scored 52442, 4425 and 15639 of the 53946 frame pairs, each with D-028's warning that more frames than the threshold failed to pair, most of them after a discontinuity, and exit status 0, as D-028 has it (`README.md`). `pooling-defaults-full` read those reports and differs from its committed outputs.
- **Result** of the rerun of the two steps (`eval/run_all/2026-10-27-defaults-full/rerun_check.md`, `run_all.md`): both found everything as committed: every pair's verdict, all 53946 per-frame scores of each of the four pairs on Mirage's side at full precision, every libvmaf metric of FFmpeg's logs and every pooling series. The program it built from `953d42e` has the SHA-256 of the one the rerun above built from `bbc669d`, `aaac3630…`. It took 3172.9 s of wall time, the build included, of which 3089.7 s for `defaults-full`.
- **Correction** (2026-10-29): the Choice's reason for giving `vmafladder::read_master()` no interrupt callback, that `mirage_vmaf` runs it synchronously, doesn't hold on `vmaf/phase-2`: there `mirage_vmaf` sets its SIGINT and SIGTERM handlers before `vmafladder::score()`, which reads the master (D-047), so a cancel during a read that waited took effect only at the 5 s limit, and the run ended without a report. `read_master()` now takes the run's stop token and gives `avio_open2()` a callback that ends the read once a stop is requested and the read has gone on for 100 ms; the run then ends as one whose master couldn't be read, without a report. A read that doesn't wait, as a local file's, isn't ended, so a run cancelled before it starts still has its plan, as the test of D-047's cancel has it.
- **Correction** (2026-10-29): the limits for an rtmp URL don't hold as the Choice states them. FFmpeg 8.1.1's own rtmp protocol takes `timeout` as the time, in seconds, to wait for an incoming connection, and with it an rtmp input listened on its URL's host and port instead of connecting to them (`ffmpeg -h protocol=rtmp`). Since D-056 an rtmp URL gets `rw_timeout` alone, in `src/FfOpen.cpp` and `src/Demuxer.cpp` as well, and TCP's own limit on a connection attempt, 5 s, holds; `tests/test_rtmp_input.cpp` connects to a local rtmp server.
- **Who**: agent (Claude)
- **Date**: 2026-10-26
- **Status**: confirmed by the owner (2026-10-30, D-067)

### P-067 How D-043 to D-048 are implemented: the pool, the memory limit and the end of a run

- **Choice**
  - `vmafladder::score()` runs `min(jobs, pairs)` workers; each takes the next pair in the plan's order and scores it with `VMAFAnalyzer::analyze()` and the run's options, which now takes a stop token. The default size is `vmafproc::default_jobs()`: `hw.physicalcpu` minus one on macOS, the distinct (package, core) pairs of `/sys/devices/system/cpu/cpu*/topology` minus one on Linux, at least 1 (`src/VMAFProcess.h`). `--jobs` takes 1 to 256.
  - The memory limit: before a worker starts a pair while others run, it reads the process's resident memory (`task_info`'s resident size on macOS, `/proc/self/statm` on Linux) and starts it only if that plus the memory gained since the run began, divided by the pairs running, stays under the limit; otherwise it waits, reading again every 20 ms. With no pair running a pair always starts. A pair running alone over the limit gets one warning, checked every 50 ms and when it ends. The report's peak resident memory is `getrusage`'s `ru_maxrss` at the end. `--memory-limit` takes a whole number of bytes, or of KiB, MiB, GiB or TiB with K, M, G or T.
  - The end: a stop requested on the run's token, which SIGINT and SIGTERM request in `mirage_vmaf`, or the first pair whose analysis is incomplete or whose settings aren't those of the first pair to complete, stops the pairs running and starts no other. A pair cut short by the stop is "stopped", one never started "not started"; the run is "failed" when a pair failed, else "cancelled" when a pair isn't complete, else "complete". The report lists the complete pairs, each with its start and end in seconds from the run's start, then the others with their state, and the pool's fields; `mirage_vmaf` writes it in all three cases and exits with 1 unless the run is complete.
  - The player's analysis is unchanged (D-043).
- **Alternatives**: a fixed queue of pairs per worker; a memory estimate per pair from the inputs' frame sizes (D-045's alternative); a sampled peak instead of `ru_maxrss`; no upper bound on `--jobs`.
- **Rationale**: each follows its decision with the least machinery: the plan's order keeps the report the same at every size; the admission rule measures the memory the limit is about, and needs no model of a pair's memory; `ru_maxrss` is the system's own peak, which `/usr/bin/time -l` reports too.
- **Who**: agent (Claude)
- **Date**: 2026-10-26
- **Status**: confirmed by the owner (2026-10-29, D-061)

### P-068 How D-046 is implemented: the discontinuity sequences come from the timestamps

- **Choice**: a discontinuity, as D-028's rule finds it in an input (a timestamp that goes back, or forward by more than 10 s), starts the input's next discontinuity sequence, whose times are measured from that frame; the k-th sequences of the two inputs are paired by D-028's rules, a sequence only one input has pairs with nothing, and each sequence after the first starts a new libvmaf context (`src/VMAFAlign.h`). The playlists' `EXT-X-DISCONTINUITY` tags aren't read: FFmpeg's hls demuxer doesn't say which segment a frame came from, so a tag can't place a sequence's start in the frames the analyzer gets, and M5 shows that where the timestamps go on across a tag, the frames pair without one (`eval/phase2-survey/m5/record.txt`).
- **This departs from D-046's wording**, which takes the sequences "from the playlists' `EXT-X-DISCONTINUITY` tags where there are any, else from the timestamp jumps". In a ladder whose rungs all jump at the same tags, as M5's streams do, the two agree; they would differ where a tag's timestamps jump in one rung and go on in another, or where timestamps jump without a tag. Provisional until the owner decides.
- **Alternatives**: reading each media playlist's tags and placing each sequence by the playlist's durations before it; counting the tags and warning when the timestamps' jumps don't match them.
- **Result**: with the release `mirage_vmaf` of `f988091`, M5's streams pair every frame where both rungs' timestamps start again or jump 60 s ahead, 60 pairs and no failure (`eval/phase2-survey/m5-d046/record.txt`). The committed alignment case `a07_restart`, whose distorted input alone restarts, keeps its pairs and scores; its 10 failures are now 5 unmatched reference and 5 extra distorted frames, not 10 after a discontinuity (from the code; its rerun is the next `eval/run_all.sh` run's).
- **Correction** (2026-10-28): the Result's statement on the alignment case `a07_restart`, its failures as 5 unmatched reference and 5 extra distorted frames, was made from the code under D-046. D-050 has changed the rule since, and no committed output gives how the case's failures are counted now: MEASUREMENT PENDING (P-073).
- **Measured** (2026-10-30, P-079): under D-050 the case's 10 frames that failed to pair count as 1 unmatched reference frame and 9 after a discontinuity, its verdict, pairs and scores as committed (`eval/run_all/2026-10-30-d063/consistency/align-cases-d028/main/a07_restart/mirage.json`).
- **Who**: agent (Claude)
- **Date**: 2026-10-26
- **Status**: confirmed by the owner (2026-10-29, D-061)

### P-069 Phase 2's measurements so far: the machine, M5, and the local copy of the acceptance ladder

- **Choice**
  - M1, the machine's cores and memory, as `sysctl` gives them (`eval/phase2-survey/machine.txt`).
  - M5, `eval/phase2-survey/m5_discontinuities.py`: two rungs, 1920x1080 and 640x360, two periods of 30 frames from FFmpeg's `testsrc2` and `testsrc`, MPEG-2 in MPEG-TS with every frame a key frame; an `EXT-X-DISCONTINUITY` whose timestamps start again, start 60 s later, or go on, and rungs whose segments differ; each frame's timestamp through FFmpeg's hls demuxer (ffprobe), and `mirage_vmaf`'s alignment of each pair, before D-046 (`m5/record.txt`, the release program of `e5a34ea`) and after it (`m5-d046/record.txt`, of `f988091`).
  - D-049's local copy: `eval/streams/local_copy.py` keeps the master of Apple's advanced sample and its 8 video playlists cut after their first 2 segments, with an `EXT-X-ENDLIST`, enough for the first 300 frame pairs of each pair at 30 or 60 fps, the media outside the repository and their SHA-256s in `eval/streams/local-advanced-2026-10-26/`.
  - The acceptance's check, `eval/ladder/pool_check.py`: the ladder at several pool sizes, each run's report, output and `/usr/bin/time -l`, and every pair compared at full precision.
- **Alternatives**: M5's streams from a real packager; a copy of every segment; comparing only the pooled values.
- **Rationale**: the smallest inputs that show the behavior each measurement is about, from FFmpeg alone, as the earlier synthetic cases are made.
- **Who**: agent (Claude)
- **Date**: 2026-10-26
- **Status**: confirmed by the owner (2026-10-29, D-061)

### P-070 M5's gaps: discontinuity sequences that don't line up, and the report's start after a discontinuity

- **Choice**
  - `eval/phase2-survey/m5_gaps.py`, after M5, for gaps: a synthetic ladder of two rungs, 36 s of FFmpeg's `testsrc2` at 640x360 and 320x180, MPEG-2 in MPEG-TS with every frame a key frame, in segments of about 2 s, and media playlists without six segments in a row, about 12 s, and without a tag, as when FFmpeg's hls demuxer skips segments it can't read: the reference alone, both inputs at different places, both at the same place. Each case scored by the release `mirage_vmaf` of `e5d6e9d`, D-046's pairing, and by the one `eval/run_all.sh` built from `bbc669d` on `vmaf/phase-1`, D-028's rule (`eval/phase2-survey/m5-gaps/record.txt`).
  - Made after Phase 1's rerun at `bbc669d`, in which `mirage_vmaf`'s network reads timed out and its reports of two pairs counted 2 and 7 timestamp discontinuities (`eval/run_all/2026-10-26-d035/consistency/defaults-full/plain/gear3_vs_gear5/delta.md` and `gear1_vs_gear5/delta.md` on `vmaf/phase-1`).
  - The fix it found: since `f988091` a discontinuity replaced the input's start with its sequence's, so the report's `alignment.reference.start` and `alignment.distorted.start` gave the start of the input's last sequence. `7ad0929` keeps each sequence's start apart for the pairing, and the report gives the input's start again (`tests/test_vmaf_align.cpp`); pairs and scores don't change. No committed record has these fields for an input with a discontinuity.
- **Alternatives**: segments of Apple's sample left out of its playlists; a unit test on timestamps alone, which doesn't go through FFmpeg's hls demuxer.
- **Result** (`eval/phase2-survey/m5-gaps/record.txt`):
  - Both inputs lack different segments, the reference its segments 4 to 9, the distorted input its segments 10 to 15: with D-046's pairing, 359 pairs, of which the 119 of the second libvmaf context pair a reference frame with the distorted frame 12.012 s later, from reference 21.453367 s with distorted 33.465367 s to reference 25.390633 s with distorted 37.402633 s. It counted 360 unmatched reference and 360 extra distorted frames and warned of the failure rate, 66.73%, as for any failures; nothing in the report sets the 119 pairs apart, and their mean score, 11.564222, is above that of the 240 others, 9.873372. With D-028's rule, 240 pairs and 958 frames after a discontinuity.
  - Both lack the same segments: with D-046's pairing, 719 pairs and no failure; with D-028's rule, 240 pairs and 958 frames after a discontinuity.
  - The reference alone lacks them: 240 pairs with either; with D-046's pairing 479 unmatched reference and 839 extra distorted frames, with D-028's rule 1318 frames after a discontinuity.
  - Each input's start is 1.433367 s in all six reports, of both programs.
- **Correction** (2026-10-28): "No committed record has these fields for an input with a discontinuity" means no record made with a program between `f988091` and `7ad0929`, whose start was wrong; `eval/phase2-survey/m5-gaps/record.txt`, made after `7ad0929`, gives the inputs' starts next to their discontinuities.
- **Who**: agent (Claude)
- **Date**: 2026-10-27
- **Status**: confirmed by the owner (2026-10-29, D-061); the question the result raised was decided by D-050

### P-071 Phase 2's measurements: M2, M3, the acceptance across pool sizes at 300 frames, and the memory limit

- **Choice**
  - M2 and M3 by `eval/phase2-survey/m2_m3_baseline.sh`, with the `mirage_vmaf` that `eval/run_all.sh` built from `953d42e` on `vmaf/phase-1`, from before the pool (SHA-256 `aaac3630…`, `eval/run_all/2026-10-27-defaults-full/builds/head/build.txt` on that branch), on the local copy of Apple's advanced sample (`eval/streams/local-advanced-2026-10-26/`), the first 300 frame pairs (`eval/phase2-survey/m2-m3/record.txt`).
  - D-049's runs across pool sizes: `eval/ladder/pool_check.py` at the sizes 1, 2, 4 and the default, the first 300 frame pairs of each pair, with a `mirage_vmaf` built in a new clean worktree of `1cc1ab0` (`eval/ladder/advanced-local-300/`).
  - The memory limit at 300 frames: `pool_check.py --jobs 1,0 --memory-limit 1G`, 1 GiB being about three pairs' worth by M2 and under the default size's peak, so that the limit holds pairs back. Since `048a9ac` the check fails a run whose peak, by its report or by `/usr/bin/time -l`, is over the limit, with tests (`eval/ladder/tests/test_pool_check.py`). Run with the programs of `1cc1ab0`, `a3d011b` and `dfed5a3`, each built in a new clean worktree (`eval/ladder/advanced-local-300-mem1g-1cc1ab0/`, `-a3d011b/`, `-dfed5a3/`), the last two with one pair's peak memory after 1 to 300 frame pairs (`warm_up.txt`).
  - Every run one at a time with nothing else running, on battery power, with no sleep (the records' READMEs).
- **Alternatives**: the CDN, as D-049's one check run does; another limit; the wall times on AC power.
- **Result**
  - M2: the top rung, 1080p60, against `v8`, 1080p60, peaked at 292995072 bytes of resident memory in 4.20 s, against `v2`, 480x270 at 30 fps, at 272957440 bytes in 4.19 s. M3: the ladder's 7 pairs one after another, 304955392 bytes in 28.91 s.
  - Across pool sizes: PASS, every pair the same at every size at full precision. The peaks were 304529408, 581894144, 1111425024 and 2009759744 bytes at the sizes 1, 2, 4 and the default, 11, at which 7 pairs ran at once; the wall times 33.146, 20.173, 13.558 and 14.553 s, one run each on battery power.
  - The memory limit: FAIL with each program. The peak was 2011676672 bytes with 7 pairs at once (`1cc1ab0`), 1132167168 with 4 (`a3d011b`) and 1131544576 with 4 (`dfed5a3`), against the limit of 1073741824 (P-072).
  - One pair's peak alone (`warm_up.txt` of `dfed5a3`): 128729088 bytes after 1 frame pair, then 271597568 after 5, 284639232 after 30 and 293208064 after 300; and in another run each, 293306368 after 300, 294453248 after 450, 295059456 after 600 and 301056000 over all 720 frame pairs of the copy (`eval/ladder/advanced-local-pair-memory/record.txt`).
- **Who**: agent (Claude)
- **Date**: 2026-10-27
- **Status**: confirmed by the owner (2026-10-29, D-061)

### P-072 The memory limit's rule: a pair's memory measured once it has warmed up

- **Choice**
  - `60c1f7b`: P-067's rule took a pair to use the memory gained since the run began shared out among the pairs running. At a run's start every worker asked at once, before any pair had allocated what it uses, so with 1 GiB all 7 pairs started within 0.34 ms (`eval/ladder/advanced-local-300-mem1g-1cc1ab0/`). A pair now warms up until it has scored `vmafladder::kWarmUp`, 30, frame pairs, or all of them if it has fewer, which `VMAFOptions::scored` counts for the pool; the player's analysis sets no counter. What a pair uses is measured while no pair is warming up, and kept at its largest; until it has been measured no other pair starts.
  - `dfed5a3`: `60c1f7b` counted the pairs still warming up at that measure, and three started together once the first had warmed up (`-a3d011b/`). Now no pair starts while a running pair is warming up, so that each admission sees what every running pair uses: a pair starts while the resident memory, plus what a pair uses as measured then, stays within the limit, D-045's rule. `vmafladder::admits()` holds the rule, and `tests/test_vmaf_ladder.cpp` tests it on its own.
- **Alternatives**: a fixed time between starts; a margin on what a pair uses; D-045's alternative, an estimate from the inputs' frame sizes.
- **Rationale**: D-045 lets a pair in on what a running pair uses, which the resident memory shows only once the pair has allocated it. By `warm_up.txt` a pair alone is at 97% of its peak after 30 frame pairs, 284639232 bytes of 293208064 after 300.
- **Result** (`eval/ladder/advanced-local-300-mem1g-dfed5a3/`): the pairs started one after another, each once the one before had warmed up, and 4 ran at once; the peak, 1131544576 bytes, is 5.4% over the limit of 1073741824. After the first four ended the others ran one at a time, and the report warns that pair 4 took the process over the limit on its own, at 1095270400 bytes, more than three times one pair's peak. Whether the limit should hold the peak, and how, is the owner's ("The memory limit's peak" in `docs/PHASE2_DECISIONS_PENDING.md`).
- **Correction** (2026-10-28): the warning's "pair 4 of 7" counts pairs from 1, as `mirage_vmaf`'s other messages do, where the report's `index` counts from 0. It is the pair of index 3, which ran alone from 8.399 s to 8.746 s, when the other three of the first wave had ended, not one of the pairs after the first four (`eval/ladder/advanced-local-300-mem1g-dfed5a3/jobs-default/report.json.xz`). The record's README places it as the Result does; it stays as committed.
- **Who**: agent (Claude)
- **Date**: 2026-10-27
- **Status**: confirmed by the owner (2026-10-29, D-061)

### P-073 How D-050 to D-052 are implemented, and their runs

- **Choice**
  - **D-050** (`23d733f`): each input keeps where each of its discontinuity sequences ended. Once an input has jumped to its next sequence, a frame of the other input's current sequence later than the jumped input's last by more than the grid's frame duration, the coarser input's, puts the two jumps at different places; pairing then stops: the other input's frames dropped since the grid input's last decided frame are counted as before, and every frame not paired or counted yet, and every frame to come, fails as after a discontinuity, as under D-028's option (a) (`src/VMAFAlign.h`). Jumps at the same place, or a frame apart, pair as under D-046.
  - **D-051** (`af17121`): `vmafladder::admits()` lets a pair start while the memory before the run, plus what a pair uses as measured and `kMarginPercent`, 10, more for each running pair and the new one, stays within the limit; P-072's warm-up stays.
  - **D-052**: no change; there was no default limit.
  - `pool_check.py --frames 0` scores every frame (`cee3540`), for D-049's run over every frame.
  - The runs, with a `mirage_vmaf` built in a new clean worktree of `af17121`: M5 (`eval/phase2-survey/m5-d050/`), M5's gaps with it and with Phase 1's program (`m5-gaps-d050/`), the memory limit at 1 GiB on the local copy (`eval/ladder/advanced-local-300-mem1g-af17121/`), and D-049's run over every frame at the default size with a limit of 1 GiB, from Apple's CDN.
- **Alternatives**: for D-050, comparing the sequences' ends only when both inputs have jumped, which would leave the frames of one input's sequence past the other's jump paired or counted as before; for D-051, the margin on the new pair only.
- **Rationale**: D-050's "within a frame of the coarser input" is the grid's frame duration, the pairing's own unit for the coarser input; checking each frame as it comes stops the pairing at the first frame past the other input's jump. D-051 counts "each pair", running or new.
- **Result**
  - M5 (`m5-d050/record.txt`): `restart` and `jump` 60 pairs each and no failure, in two libvmaf contexts of 30, as with D-046; `continuous` 60 and `segments` 30, no failure.
  - M5's gaps (`m5-gaps-d050/record.txt`): where the inputs lack different segments, 240 pairs and no pair of frames at different times, 1 extra distorted frame and 957 frames after a discontinuity; where both lack the same segments, 719 pairs and no failure; where the reference alone lacks them, 240 pairs, 1 extra distorted frame and 1317 after a discontinuity.
  - The memory limit at 1 GiB (`advanced-local-300-mem1g-af17121/`): PASS; at the default size 3 pairs at once and a peak of 825720832 bytes.
  - P-068's statement on the committed alignment case `a07_restart`, whose distorted input alone restarts, was made from the code under D-046 and no longer describes it under D-050; how the case's frames are counted now is the next rerun's (MEASUREMENT PENDING).
  - D-049's run over every frame (`eval/ladder/advanced-cdn-full-af17121/`): FAIL. All 7 pairs complete, every frame, 36000 or 18000 frame pairs each and none failing to pair, in 1907.7 s; 3 pairs ran at once, and the process peaked at 1096171520 bytes, 2.1% over the limit of 1073741824. The three pairs of the first wave, scored together for about 695 s, used more over their full length than the rule counted from what a pair used after 30 frame pairs, plus 10%. One pair alone over every frame from Apple's CDN, its resident memory sampled every 15 s, was at 322256 KiB 45 s into its run and 336096 KiB 405 s in, and peaked at 345407488 bytes (`eval/ladder/advanced-cdn-pair-full/record.txt`).
  - The unit tests (`eval/test_runs/macos-2026-10-27-1db7b89.txt`), in a clean worktree at `1db7b89`, whose code and tests are those of `cee3540`: `mirage_tests '~[audio]'` passed at the first run, 112439 assertions in 325 test cases, and the five Python suites passed, 28, 136, 11, 16 and 8 tests.
- **Correction** (2026-10-28): the rerun of P-076 compared `a07_restart`'s verdict, frame totals and per-frame scores, as committed, and kept none of its reports, so how its failures are counted under D-050 is still MEASUREMENT PENDING; a rerun of `align-cases-d028` that keeps its reports would measure it.
- **Measured** (2026-10-30, P-079): under D-050 the case's 10 frames that failed to pair count as 1 unmatched reference frame and 9 after a discontinuity, its verdict, pairs and scores as committed (`eval/run_all/2026-10-30-d063/consistency/align-cases-d028/main/a07_restart/mirage.json`).
- **Who**: agent (Claude)
- **Date**: 2026-10-27
- **Status**: confirmed by the owner (2026-10-29, D-061)

### P-074 How D-053 is implemented, and its run at 300 frames

- **Choice**: `b706ed3`: `vmafladder::kMarginPercent` is 25; the run's result keeps the rule's measure of what a pair uses at its largest (`Result::pair_memory`), which the ladder report gives as `pool.pair_memory`, null when the rule never measured one, and `pool_check.py`'s `check.md` shows it next to the limit; `--help`, the report's layout and the tests follow. The run: `pool_check.py --jobs 1,0 --memory-limit 1G` on the local copy, the first 300 frame pairs, with a `mirage_vmaf` built in a new clean worktree of `b706ed3` (`eval/ladder/advanced-local-300-mem1g-b706ed3/`, with its runner's log, `run.log`).
- **Alternatives**: every measurement in the report; the measure of the first pairs only.
- **Result**: PASS: at the default size 3 pairs at once and a peak of 913162240 bytes, under the limit of 1073741824. The report's `pair_memory`, 896270336 bytes, is more than three times one pair's peak, 292896768 bytes after 300 frame pairs (`warm_up.txt`): the rule measures a pair as the memory gained since the run began shared out among the pairs running, and once the first pairs had ended, the resident memory still counted memory they had used, shared out among fewer pairs. D-049's run over every frame with D-053's margin is P-075's. The unit tests (`eval/test_runs/macos-2026-10-27-57b5ea5.txt`), in a clean worktree at `57b5ea5`, whose code and tests are those of `b706ed3`: `mirage_tests '~[audio]'` passed at the first run, 112445 assertions in 325 test cases, and the five Python suites passed, 28, 136, 11, 16 and 8 tests.
- **Who**: agent (Claude)
- **Date**: 2026-10-27
- **Status**: confirmed by the owner (2026-10-29, D-061)

### P-075 D-049's run over every frame with D-053's margin

- **Choice**: `eval/ladder/pool_check.py --frames 0 --jobs 0 --memory-limit 1G` on the advanced sample's master from Apple's CDN, as P-073's run, with the `mirage_vmaf` built in a new clean worktree of `b706ed3` and `pool_check.py` of `4587c2d`, on AC power with nothing else running, its runner's log committed with it (`eval/ladder/advanced-cdn-full-b706ed3/`). Run on 2026-10-27, after the owner asked for the long runs before the audit ("push them and do what you were going to do before i bring in the audit").
- **Alternatives**: another limit, which would no longer compare with P-073's run.
- **Result**: PASS. All 7 pairs complete over every frame, 36000 or 18000 frame pairs each, none failing to pair, in 2129.9 s; at most 2 pairs at once, and the process peaked at 730497024 bytes, under the limit of 1073741824. With D-051's 10% the same run peaked 2.1% over it, with 3 pairs at once (P-073). The report's `pair_memory`, 705085440 bytes, is more than twice one pair's peak over every frame, 345407488 bytes (`eval/ladder/advanced-cdn-pair-full/record.txt`), as in P-074's run.
- **Rationale**: the run that P-073's FAIL called for: the same command, ladder, limit and pool size, with the program of D-053.
- **Correction** (2026-10-28): "with nothing else running" doesn't hold. Another Claude Code session, auditing the branches, configured, built and ran tests on the same machine during part of the run; their times are in no committed file. The pairs, scores, pairs at once and peak don't depend on that load, but the wall time does, so the run's 2129.9 s doesn't compare with P-073's 1907.7 s.
- **Who**: agent (Claude)
- **Date**: 2026-10-27
- **Status**: confirmed by the owner (2026-10-29, D-061)

### P-076 The rerun of every committed Phase 1 measurement with the Phase 2 program, which the machine's sleep cut short

- **Choice**
  - `eval/run_all.sh <out_dir> --jobs 4`, every step, from a new clean worktree of `4587c2d`, the head of `vmaf/phase-2` after D-053's implementation, with no program given, its output directory and `TMPDIR` outside the repository: the rerun with the Phase 2 program that `docs/PHASE2_STATUS.md` lists before the Phase 2 PR, started after P-075's run on the owner's request for the long runs before the audit.
  - The machine went to sleep with its lid closed during `acceptance-full`. After it woke, the two scoring processes still running were sampled twice, 120 s apart, and stopped with SIGTERM, as in P-062, P-065 and P-066, and the run went on with its other steps. Its record is committed as it ended, with the failed run's reports and logs, the sleep and wake events and the samples (`eval/run_all/2026-10-27-phase2/`).
  - `acceptance-full` and `pooling-full` aren't rerun on their own yet, nor are D-039's experiments run: asked after the wake whether the machine could stay plugged in with its lid open for them, the owner answered "Stop for now", and the experiments, queued to start after the rerun, were stopped before they began. The answer came while the run's other steps were running; the agent, paused at a usage limit, didn't stop them, and the run ended on its own at 2026-10-28T04:16:30Z (`rerun_check.md`).
- **Alternatives**: waiting for the stalled processes, which only the delta tool's 6 h limit would have ended; stopping the whole run at the wake.
- **Result** (`eval/run_all/2026-10-27-phase2/rerun_check.md`, `README.md`): 25 of the 27 steps found everything as committed, `defaults-full` over every frame, `align-cases-before` and `align-cases-d028`, `ladder-300` and `negotiation-cases` among them. The program built from `4587c2d` has the SHA-256 `6348ea3a5fd022e55603b0731b2af2f3a72c29d1b901eb1f133c76c0b7d86f40`, that of the build of `b706ed3`; the programs built from `83c8ed6`, `d993686` and `e8b867f` have the SHA-256s of the runs they reran. In `acceptance-full`, `gear3_vs_gear5` was as committed; the machine went to sleep with its lid closed at 2026-10-27T23:06:13Z and woke for good at 2026-10-28T03:22:04Z (`power_log.txt`); the `ffmpeg` processes of `gear2_vs_gear5` and `gear1_vs_gear5` used 0.04 and 0.03 s of CPU time in 120 s after the wake (`stall_check.txt`); `mirage_vmaf`'s reports of `gear4_vs_gear5`, `gear2_vs_gear5` and `gear1_vs_gear5` scored 53217, 6281 and 4725 of the 53946 frame pairs, their stderr logs holding reads that timed out and segments that failed to open. In `gear4_vs_gear5` 940 frames failed after a discontinuity, which the Phase 2 program counts once D-050 has stopped the pairing. `pooling-full` read those reports and differs from its committed outputs. `run_all.md` gives 7007.0 s of wall time, counting only the time the machine was awake.
- **Rationale**: the Phase 2 PR needs to show whether the Phase 2 program changes a committed Phase 1 verdict or score; a record that is cut short is kept as it ended, with what shows why, as P-065's and P-066's are.
- **Correction** (2026-10-28):
  - The stalled processes were sampled twice and stopped as in P-065 and P-066; P-062's run sampled none.
  - Another Claude Code session, auditing the branches, ran builds, tests and scoring runs on the same machine during the rerun's builds and during the first minutes of `defaults-full`, which started at 2026-10-28T03:26:09Z (`run_all.json`); their times are in no committed file. Verdicts and per-frame scores don't depend on that load; the steps' wall times in `run_all.md`, and its 7007.0 s, do.
  - The agent stopped D-039's queue before it took the samples and asked the owner, so that the experiments wouldn't start on a machine that might sleep again; the owner's "Stop for now" came after. When the owner answered, when the queue was stopped and when the agent's usage-limit pause began are in no committed file; the run's last steps ran from 2026-10-28T04:16:25Z to 04:16:30Z (`run_all.json`).
- **Who**: agent (Claude)
- **Date**: 2026-10-28
- **Status**: confirmed by the owner (2026-10-29, D-061)

### P-077 How the audit's first batch is implemented, and the unit tests after it

- **Choice**
  - On 2026-10-28 the owner had both branches audited, read-only, and sent the audit's handoff, in three batches: corrections and fixes that need no decision, which the owner approved by sending it; questions for the owner (`docs/PHASE2_DECISIONS_PENDING.md`); and what not to do. Each item of the first batch was checked at `daecb37` before it was changed, by its committed evidence, or by a change to the code at `daecb37` in a scratch worktree that the item's new test catches; every item held (the runs aren't committed; `docs/AI_CONTRIBUTIONS.md`).
  - The docs (`1b22148`): correction lines in P-068, P-070, P-072, P-073, P-075 and P-076, Rationale lines in P-075 and P-076, and corrections and disclosures in the status, the pending document, the method notes, `docs/BUILD.md` and `docs/AI_CONTRIBUTIONS.md`.
  - `mirage_vmaf --help` (`7ee3724`): the Pairing paragraph gives D-050's stop, the Ladder and Exit status paragraphs the pool and D-047's report, the network paragraph the limits without calling them the player's, and the `--memory-limit` row the pool's rule and the suffixes' binary units; its test pins the wording, and the prose's width at 80 columns.
  - Tests of decided behaviour (`002e976`): the pool's warm-up, on rungs of 20 `kWarmUp` frames; two pairs at once (D-043); a pair stopped, not failed, by a cancel or by another pair's failure while it waits for a server that sends nothing; `mirage_vmaf --ladder` run as a program, its exit status and report when complete, when a pair can't be scored and after SIGINT; and D-050 on a distorted input at half the reference's rate. `vmafladder::warm_up()` takes `score()`'s rule for when a pair has warmed up out of it, so that a test reaches it: with `--frames` under `kWarmUp`, a pair warms up only as it ends, which no test of `score()` can see.
  - The analyzer reads its stop token once at the end of an analysis, so that a stop can't keep the scores without their pooled values (`d14b3c0`).
  - `mirage_vmaf`'s signal flag is a lock-free `std::atomic<int>`, and its handlers stay until the report is written (`e8acff1`).
  - `vmafladder::read_master()` takes the run's stop token, and a cancel ends a read of the master once it has gone on for 100 ms, the interval at which FFmpeg's network reads check the interrupt callback while they wait. A read that doesn't wait, as a local file's, isn't ended, so a run cancelled before it starts still has its plan, as the test of D-047's cancel has it (`8797343`; P-066's correction).
  - With no pair complete, a ladder report gives the settings the run asked for, `vmaf_settings()` of its options, `model_sha256` null (`e2af02d`).
  - The jump between two saturated times is taken in 128 bits (`9aced58`).
  - `eval/ladder/pool_check.py` fails a run that exits non-zero, checks the peaks against the limit given and fails a report that gives another, refuses a SIZE `mirage_vmaf` wouldn't read, names every criterion in check.md's PASS line, takes `time.txt` from `/usr/bin/time -l`'s last "real" line, and writes a valid table for one run (`93acc4d`). The committed records keep the check they were made with.
  - The unit test record at `93acc4d`, the last commit that changes code, tests or scripts, with the load averages first and last (`eval/test_runs/macos-2026-10-29-93acc4d.txt`, `4e5a4d3`).
- **Alternatives**
  - For the master's read: a callback without the grace, which ends a local file's read too, so that a run cancelled before it starts has no plan and no report, against the test of D-047's cancel; the callback for network URLs only, which leaves the same for a network master.
  - For the settings with no pair complete: a failed pair's, which may hold the model file's SHA-256; none in the report.
  - For when a pair has warmed up: a test of `score()` alone, which can't reach the rule.
  - For `pool_check.py`: the limit as the report gives it, as before.
- **Rationale**: each change is the audit's recommended action where it gives one, made so that no decided or tested behaviour changes: a run cancelled before it starts keeps its plan, the reports keep their layout, and the records keep their checks.
- **Result** of the unit tests (`eval/test_runs/macos-2026-10-29-93acc4d.txt`): `mirage_tests '~[audio]'` passed at the first run, 118170 assertions in 335 test cases, and the five Python suites passed, 28, 136, 11, 16 and 14 tests; the load averages were 4.92, 7.75 and 15.31 at the start and 6.98, 7.75 and 14.71 at the end.
- **Who**: agent (Claude)
- **Date**: 2026-10-29
- **Status**: confirmed by the owner (2026-10-29, D-061)

### P-078 How D-055 to D-060 are implemented, and the records after them

- **Choice**
  - **D-055** (`95772f0`)
    - The analyzer's inputs get the hls demuxer's `seg_max_retry` 10, the player's value (`src/Demuxer.cpp`), and `http_persistent` and `http_multiple` 0 (`vmafsegments::set_hls_options()`, `src/VMAFSegments.h`). With FFmpeg 8.1.1's defaults the demuxer requests each segment after the first on the connection it has open, through no `io_open`, and opens the next segment ahead on a second connection, whose failure loses nothing, since the segment is opened again when it is read (hls.c, `open_url()` and `read_data_continuous()`). With both off it opens each file through `io_open` when it reads it, one at a time, and closes it when its reads end.
    - A `vmafsegments::SegmentWatch` sees each open and close through the input's `io_open` and `io_close2` callbacks, which call FFmpeg's own. The demuxer has gone on without a file when 1 + 10 opens of it have failed with none succeeding, the tries hls.c makes; when, at the input's end, none of its opens has succeeded; or when it is closed with an error its `AVIOContext` keeps, the error of a read that failed, after which hls.c goes on to the next segment. An open or a read that a cancel ended (`AVERROR_EXIT`) loses nothing. The watch sees every file the demuxer opens for the input: its playlists, segments, keys and initialization sections, the byte ranges of one file told apart by their start, the `offset` option hls.c gives.
    - The first such file ends the input's reading at the next packet, which isn't decoded, as a read error ends it, and becomes the input's `end_error`: "the hls demuxer went on without <file>, which it couldn't open in 11 tries: <error>", or "... without the rest of <file> after a read error: <error>". `vmafreport::incomplete()` then fails the pair, and a ladder run fails at it (D-047).
    - What it leaves: frames the demuxer had read but not yet returned when the loss became known aren't decoded either, so after a loss while `avformat_find_stream_info()` probes the start of the input, no frame of that input is scored; the other input is still read to its end, as after a read error (P-044), so the pair fails once both are read. An input that is a master playlist has its demuxer read every variant's playlist and segments, and a file lost in any of them fails the pair, though one video stream is scored. FFmpeg's side of the §5 check keeps FFmpeg's defaults, and still goes on without such a segment.
    - Tests: `tests/test_vmaf_segments.cpp`, 7 test cases: the watch's rules, and its hooks on a context; streams of FFmpeg's hls muxer without their first, middle or last segment; and over HTTP, from `tests/HttpFileServer.h`, a segment whose first request gets no answer, tried again after the 5 s limit and scored as the local stream, one cut short, whose read error ends the input, and one the server doesn't have, requested 11 times. `tests/test_vmaf_ladder.cpp`: a ladder run fails at such a pair.
  - **D-056** (`9f37798`): an rtmp URL gets FFmpeg's `rw_timeout` alone (`vmafnet::timeout_limits_io()`), in `src/VMAFNet.h`, `src/FfOpen.cpp` and `src/Demuxer.cpp`; P-066 has the correction line. `tests/test_rtmp_input.cpp` runs FFmpeg's own rtmp protocol in its listen mode, in the test process, as a server that sends a FLV file to one client: the analyzer scores the stream as the file, and the player's demuxer and `ffopen::open_input()` open it; an rtmp input on a server that sends nothing connects and fails at the read limit. Over the whole stream FFmpeg's rtmp client ends on an I/O error at that server's close of the connection, so the pair isn't complete, which the test pins.
  - **D-057** (`0826c61`): `vmafalign::Aligner` keeps each input's discontinuity sequences as `push()` finds them, the position and timestamp of each one's first frame and how many frames it has (`vmafalign::Sequence`), and the report gives them as `sequences` in the alignment's `reference` and `distorted` objects, each first frame's PTS in seconds; a sequence's frames are those the analysis read, so with `--frames` the last one's count ends where the run stopped. A test of `vmafalign` has a sequence that lacks its first two frames, paired offset by them as D-057 states, and an input that ends instead of jumping, either way round.
  - **D-058** (`e29feaa`): `pool.pair_memory` lists the pairs the rule let start while others ran, in the order they started, each with the pairs running then, the resident memory the rule read and the measure it had then (`vmafladder::Admission`). A pair that starts with none running isn't the rule's admission, and isn't listed; nor is the measure taken when the rule held a pair back, so a run whose pairs all ran one at a time lists none. The report also gives `pool.baseline`, the resident memory before the first pair, with a limit, so that each admission can be checked against the rule. `eval/ladder/pool_check.py`'s table shows each admission's measure and the memory before the run.
  - **D-059** (`e8e3a10`): with a memory limit, when the resident memory can't be read before the first pair the run fails, with no pair started, and its report says why; `vmafladder::admits()` holds the next pair back while the memory is unknown and pairs run, and with none running a pair still starts.
  - **D-060**: on `vmaf/phase-1`, `c628d6c` restores the recommendation line of P-033 to P-065 in `docs/PHASE1_DECISIONS_PENDING.md` and corrects its three citations of "hard rule 4" for the differences list, two edited and in a decided item a correction line; merged into `vmaf/phase-2` in `4b2e5d5`. On `vmaf/phase-2` (`90153d6`): the decision log's header states the rule for pending entries and the bylines; `docs/PHASE2_SURVEY.md`'s header makes it a snapshot as of `f8781f2`; `eval/streams.md` says what the local copy's SHA256SUMS checks, and how, with a dated note that its "nothing committed has scored it" describes Phase 1. From this entry on, the agent's entries say "agent" alone.
  - The unit test record at `90153d6`, whose code and tests are those of `e8e3a10` (`eval/test_runs/macos-2026-10-29-90153d6.txt`, `e006f81`). It gives `sw_vers` after the first `uptime`: the machine was updated on 2026-10-29 to macOS 26.6.2 (25G83), where every committed environment capture before it gives 26.2 (25C56).
  - The 300-frame steps of `eval/run_all.sh` that read Apple's bipbop 16x9 from its CDN, rerun with the program built from `e006f81`, whose code is `e8e3a10`'s, from the worktree of `vmaf/phase-2`: `defaults-300`, `pooling-defaults-300` and `ladder-300`, the first rerun of committed measurements on macOS 26.6.2 (`eval/run_all/2026-10-29-d055/`, `ab3ad11`; `eval/README.md`).
- **Alternatives**
  - For D-055: the demuxer's defaults kept, with the watch reading FFmpeg's log, which is the whole process's and which the player hooks for its own use, or watching failed opens only, which leaves out a read error on a segment requested over a connection already open; the input read to its end before the pair fails; the count of 1 + `seg_max_retry` alone, with which an FFmpeg that counts its tries otherwise would leave a lost file unseen, where the check at the input's end catches it.
  - For D-057: the sequences in a list of their own in the alignment; each first frame's time measured from its input's start.
  - For D-058: every pair's start listed with the measure at it; the largest measure kept in a field of its own beside the list; the report without the memory before the run.
  - For D-059: no report, as for a master that can't be read.
- **Rationale**: D-055 asks that no report be complete without a segment the demuxer went on without, and that the analysis treat it "as a read error does"; one connection per file makes every file pass through the callbacks the watch reads. The rest follow their decisions' wording, and the report's new fields only add to its layout.
- **Result**
  - The unit tests (`eval/test_runs/macos-2026-10-29-90153d6.txt`): `mirage_tests '~[audio]'` passed at the first run, 118740 assertions in 348 test cases, and the five Python suites passed, 28, 136, 11, 16 and 14 tests; the load averages were 4.65, 4.82 and 5.15 at the start and 5.84, 5.04 and 5.19 at the end.
  - The rerun of the 300-frame steps that read Apple's CDN (`eval/run_all/2026-10-29-d055/rerun_check.md`): everything compared is as committed, every verdict, Mirage's per-frame scores at full precision, every libvmaf metric of FFmpeg's logs and every pooling series, in 109.8 s with the build. On those inputs neither D-055's options nor the update to macOS 26.6.2 changed what was compared. The steps that read local files, and those over every frame, weren't rerun on macOS 26.6.2 (MEASUREMENT PENDING).
- **Who**: agent
- **Date**: 2026-10-29
- **Status**: confirmed by the owner (2026-10-30, D-064)

### P-079 The rerun of every step on macOS 26.6.2 (D-063), and how `a07_restart` is counted under D-050

- **Choice**
  - `eval/run_all.sh <out_dir> --jobs 4`, every step, the four over every frame included, with no program given, from a new clean worktree of `475ace3`, the head of `vmaf/phase-2` when the owner set the rerun, whose code and scripts are those of `e8e3a10`; its output directory and `TMPDIR` outside the repository; under `caffeinate -i -s`, on AC power with the lid open, as D-063 has it. The script that ran it (`runner.sh`) logged the worktree's state at the start and the end, `uptime`, `sw_vers` and `pmset -g batt`, and the load averages every 600 s.
  - Its record, `eval/run_all/2026-10-30-d063/`, keeps the files every record in `eval/run_all/` keeps; the runner's script and log, the load averages and the power log's extract with a header, as the records after P-076 keep them (`docs/AI_CONTRIBUTIONS.md`); the reports and logs of the alignment case `a07_restart`, with its run's own files, whose counts under D-050 P-068's and P-073's corrections left MEASUREMENT PENDING; and a comparison of the rerun's per-frame values with the committed ones, made by a script of the agent's independently of `eval/run_all.py`, with the script (`independent_check.txt`).
- **Alternatives**: the rerun from the branch's own worktree, where the docs changed while it ran; every report of the rerun kept, where the record keeps the reports a statement rests on and `rerun_check.md` compares the rest; `align-cases-d028` rerun on its own for `a07_restart`'s counts, before the long runs.
- **Rationale**: a new clean worktree of a named commit, as for the reruns before it; the long runs at the time the owner set; and `a07_restart`'s reports because no committed output gave its counts under D-050.
- **Result** (`eval/run_all/2026-10-30-d063/`)
  - All 27 steps found everything as committed (`rerun_check.md`): every verdict and all 53946 per-frame scores of each of the four pairs of `acceptance-full` and of `defaults-full`, Mirage's at full precision, every libvmaf metric of FFmpeg's logs and every pooling series. With the Phase 2 program on macOS 26.6.2, nothing the rerun compared changed. In `independent_check.txt`, none of the 443307 and 442094 committed per-frame values of the 141 pairs with a Mirage report and the 134 with an FFmpeg log differs.
  - The program built from `475ace3` has the SHA-256 `454db2ed6be26319975df2130b53fc4fd5a60ed6660cbdfef6278ba88dc8435b`, that of the build of `e006f81` (`eval/run_all/2026-10-29-d055/`); those built from `83c8ed6`, `d993686` and `e8b867f` have the SHA-256s of the runs they reran.
  - `a07_restart` is as committed in its verdict, its 5 frame pairs and their scores; its report counts its 10 frames that failed to pair as 1 unmatched reference frame and 9 after a discontinuity (`consistency/align-cases-d028/main/a07_restart/mirage.json`). The reference's frame 5 is one frame past the end of the distorted input's first sequence, not more than a frame of the grid, so the pairing hasn't stopped there and the frame fails as unmatched; the pairing stops at the reference's frame 6, as P-073's Choice has it. The committed report, made by the program of `d9b1f51` before D-046 and D-050, counts all 10 after a discontinuity; P-068's Result, from the code under D-046, gave 5 unmatched reference and 5 extra distorted frames.
  - No sleep or wake event during the run (`power_log.txt`). The load averages were 5.20, 3.60 and 2.91 before the first build, and between 29.48 and 38.61 in the eight samples during the two steps over every frame (`runner.log`, `load.log`); which processes made up the load isn't recorded. 5974.3 s of wall time, the four builds included, of which 2635.2 s for `acceptance-full` and 2695.5 s for `defaults-full` (`run_all.md`).
- **Who**: agent
- **Date**: 2026-10-30
- **Status**: confirmed by the owner (2026-10-30, D-067)

### P-080 §2's acceptance checks rerun with the program of Phase 2's PR

- **Choice**
  - After D-063's rerun had ended, a script of the agent's (`runner.sh`) built `mirage_vmaf` in a new clean worktree of `c673738`, whose code and scripts are those of `e8e3a10`, the code Phase 2's PR brings; made the local copy of Apple's advanced sample again with `eval/streams/local_copy.py --segments 2` and checked it against the committed copy's checksums; and ran §2's three acceptance checks with `eval/ladder/pool_check.py` as their committed records ran them: the pool sizes 1, 2, 4 and the default over the first 300 frame pairs of the copy (`eval/ladder/advanced-local-300/`), the sizes 1 and the default with `--memory-limit 1G` on the same (`advanced-local-300-mem1g-b706ed3/`), and the default size with `--memory-limit 1G` over every frame from Apple's CDN (`advanced-cdn-full-b706ed3/`), on AC power with the lid open.
  - The record, `eval/ladder/acceptance-c673738/`, keeps the build's files, the copy's record and check, the three runs under the names of the records they rerun, the runner's script and log, the power log's extract, and a comparison of every pair's frames and pooled values with the committed records, made by a script of the agent's, with the script (`comparison.txt`).
- **Alternatives**: the committed acceptance outputs pasted into the PR as they are, made with the programs of `1cc1ab0` and `b706ed3`, before D-055 to D-059 changed the analyzer's network inputs and the report; the checks rerun from the branch's own worktree.
- **Rationale**: the PR carries its acceptance outputs (hard rule 5), and these come from the program it brings; the comparison shows whether what changed since the committed runs moved any score.
- **Result** (`eval/ladder/acceptance-c673738/`)
  - All three PASS, and every pair's frames and pooled values are those of the committed records: 8400 frames in the four runs at 300 frames, 4200 in the two with the limit and 198000 over every frame (`comparison.txt`). The copy's 25 files have the committed SHA-256s (`copy_check.txt`). The program's SHA-256 is that of D-063's rerun, `454db2ed6be26319975df2130b53fc4fd5a60ed6660cbdfef6278ba88dc8435b`.
  - Over every frame from Apple's CDN, 3 pairs ran at once, where the committed run of `b706ed3` had at most 2, and the process peaked at 1068269568 bytes, where the committed run peaked at 730497024. The limit let pairs 1 and 2 start at a measure of 269713408 bytes a pair, with 26935296 bytes before the run, so that for three pairs the rule counted 1038360576 bytes; the peak was 29908992 bytes above that count and 5472256 bytes, 0.51%, under the limit of 1073741824. D-053's margin kept the peak under the limit in both runs; in this one the peak was above the rule's count, and the limit held by the 35381248 bytes the count left under it.
  - At 300 frames with the limit, 3 pairs at once and a peak of 874905600 bytes, where the committed run peaked at 913162240 bytes with 3 at once; at the pool sizes 1, 2, 4 and the default, peaks of 305266688, 604913664, 1187807232 and 2082406400 bytes.
  - No sleep or wake event during the checks (`power_log.txt`). Their runner logged the load averages only at each check's start and end (`run.log`).
- **Who**: agent
- **Date**: 2026-10-30
- **Status**: confirmed by the owner (2026-10-30, D-067)

### P-081 Phase 3's survey and design: how they were made, and what of their records is committed

- **Choice**
  - Phase 3 starts with a survey (hard rule 1 of the work order). The agent ran it as two workflows of agents, from 2026-10-31 to 2026-11-01, on `vmaf/phase-3` at `75cf6e0`, which they read and didn't change: five surveys (§3.1's sources in today's code, SCTE-35 as HLS carries it, a prototype of D-069's synthetic ladders, the report against §7, the player's UI), each with its runs and probes; two designs written from different angles, a library first and worked back from the paper's evaluation, each with prototypes and runs; a design that merges them; an adversarial review of it and a revision, a second review and a second revision, a third review; drafts of the Phase 3 documents, and a check of the drafts and of the records. On 2026-11-02 the agent made revision 3 of the design against the third review's seven minor issues, by a script that asserts every text it replaces, and corrected the drafts for the check's issues.
  - What is committed is in `eval/phase3-survey/`, whose `README.md` says what was left out and changed, and why: left out, the generated media, which the kept logs give the commands and the SHA-256 to make again; two executables and Python bytecode; copies of FFmpeg's source and of RFC 8216's text; the fetched third-party pages and the text extracted from them; and the third-party SCTE-35 messages, which owner question Q21 asks about. Changed in the copies, every line keeping its number: passages of the work order put in other words (D-013, D-060), found by a checker that prints where a file shares a run of six or more words with the work order's translation, kept outside the repository, never the words; message bytes replaced by `<vector N>` and their decoded values by what was checked about them; the quotations of third-party text of 25 words or more put in other words; two errors of the SCTE-35 survey marked as dated errata; the model's name removed from two records (D-060). The checks run over every committed file (`checks/`), and `SHA256SUMS` lists every other file.
  - The design's 28 proposed process choices (`eval/phase3-survey/design.md` §13) are recorded here from P-082 on, each when the first package that uses it starts, pending the owner's confirmation; until then they are in `docs/PHASE3_DECISIONS_PENDING.md`. The design's WP15a has them recorded at once, and the design's §10 committed as the UI's written plan under D-007 (`docs/plans/timeline-ui.md`) before any answer: the plan is committed with round 3's questions, Q36 among them.
- **Alternatives**: the survey directory committed whole, third-party documents and messages included; the documents committed without the records their numbers come from; the 28 process choices recorded now, before the owner has read the questions of the packages that use them.
- **Rationale**: no number without a committed record; the repository is public (D-065), so no passage of the work order, nothing personal and no third-party text beyond short citations go in, and no third-party message until Q21 is answered; a process choice is recorded when it is used, as P-067 to P-080 were.
- **Result** (`eval/phase3-survey/`, `7c0e8d2` and `44f3cff`)
  - 1109 files and `SHA256SUMS`: of the survey directory's 1641 files, 565 left out and 33 changed; 33 files only in the copy, its README, its checks, the check of the documents' drafts and the pending document's script (`checks/excluded.txt`). The quote check finds 0 runs of six or more words shared with the work order's translation in any of them (`checks/quote_check.txt`), the privacy check 0 local paths, identities or e-mail addresses (`checks/privacy_check.txt`).
  - The design, at revision 3: 44 owner questions in three rounds of 27, 9 and 8, 25 work packages, 28 proposed P-entries, 22 risks (`eval/phase3-survey/design/runs/render-check.txt`) and 14 differences from the work order (`eval/phase3-survey/design.md` §11). Revision 2 as `7c0e8d2` has it, with revision 3's script applied, renders byte-identical to revision 3 (`eval/phase3-survey/design/runs/revise3-reproduce.txt`).
  - The check of the documents' drafts (`eval/phase3-survey/review-docs/verify.md`) found three statements false against the records they cite and six minor issues, no blocker; the documents committed are corrected for all of them (`docs/PHASE3_SURVEY.md`).
- **Overtaken in part** (2026-11-12, D-114): `docs/plans/timeline-ui.md` wasn't committed with round 3's questions, as the choice above says; the owner approved its text, `eval/phase3-survey/design.md` §10, by D-114 (a), and the file is committed after that, with that text and a status header.
- **Who**: agent
- **Date**: 2026-11-02
- **Status**: pending owner confirmation

### P-082 How round 1's first packages are built: WP00a, WP01, WP02, WP03, WP04, WP06 and WP10, and the design's process choices they use

- **Choice**
  - Each package of `eval/phase3-survey/design.md` §14 was built by an agent of the agent's in a worktree of its own, on a branch from `vmaf/phase-3`, and merged by the agent onto `vmaf/phase-3` (the design's P-AH): WP00a first and alone, the files of round 1 and of D-068's and D-070's round-2 modules as empty compiling files with their CMake lines and the declarations the later packages share (`3520ee4`, the design's P-C and P-AG); then WP01, WP02, WP03, WP04, WP06 and WP10 at the same time, each against WP00a's declarations, adding to the shared headers it owns and changing nothing they already declared. Two more agents reviewed them, three packages each, reading only; each package then had the reviews' fixes folded into its one commit by an agent, and the agent cherry-picked the six onto `vmaf/phase-3` after `main`'s merge (`dc6f4aa`): `aac47ed` (WP01), `16e13f7` (WP02), `3922c95` (WP03), `20ff699` (WP04), `c56d537` (WP06), `2f81afe` (WP10). Two of the reviews' findings were the owner's to answer, Q45 and Q46 (D-086, D-087), and one is a question of round 2, Q47.
  - The design's process choices these packages use, as built:
    - P-A, exact arithmetic: positions are int64 frame indices, PTS int64 ticks; the axis reads each EXTINF, which `hls::MediaTimeline` gives as a double, to the nanosecond, on a tick base common to the time base, the frame duration and the EXTINF, and bounds every position by the frames its pair read (WP01). The ladder report's PTS are recovered from its seconds exactly below 2^49 ticks (WP03).
    - P-B: the core includes libavutil at most; only `src/TimelineMedia.cpp` opens inputs.
    - P-D and P-F, the demux pass (WP06): each scored playlist read with its URL, location and SHA-256, and demuxed with its own recorder, which feeds a `vmafsegments::SegmentWatch` so that a file is lost exactly when the analyzer would lose it. A segment's bytes are counted as `avio_tell()` at its close less where its reads began, not as P-F's text says (`AVIOContext::bytes_read`), which counts the bytes the context read ahead past a byte range's end; over HTTP that count is tested in no ctest test until `tests/HttpFileServer.h` (WP07's) answers a Range header. A playlist with `EXT-X-MAP` or `EXT-X-KEY` gets no segment map: the files its initialization section or key opens aren't segments.
    - P-G: packets to segments by byte position, frames in PTS order within a segment, every scored frame's PTS checked against the report; a variant that fails is refused under D-081 (c) and D-086.
    - P-I and P-J: the canonical order (start, end, source in §3.1's order, type, variant, id), ids written `<source>/<type>/<variant>/<n>`, and the overlap index, a running maximum of ends over the events sorted by start, which `Timeline::build_index()` builds and every change to the events must rebuild (WP01).
    - P-Q and P-U: the generator ported from testgen and compiled at `-O2` in every build type (WP00a, WP10); a ladder made once per media directory, so once per test case under ctest; `MIRAGE_KEEP_MEDIA` keeps each test case's media under a directory named from the test case's name, its characters outside `[A-Za-z0-9._-]` written `_`, and refuses a directory that isn't empty. WP10's test file makes more ladders than the design's §9.5 counts: besides the design's case, which makes one ladder twice, four cases make one each (the degraded ladder, the ads from 1 s and with continuous timestamps, and the encoder the build doesn't default to).
    - P-T: test cases tagged `[timeline]` and their module's name.
    - P-Y and P-Z (WP03): a JSON reader that keeps objects in order, refuses duplicate keys, nests at most 128 deep, reads numbers with `std::from_chars` and skips a byte order mark; the scores digest's canonical text, compact JSON with a version marker, PTS as ticks, covering every field the reader keeps but the paths.
    - P-AK: the quote check of every new file and commit message.
- **Alternatives**: the packages one after another in one worktree, which the design's §14 avoids so that each one's files have one owner; the reviews' fixes as commits of their own, where each package keeps one commit; P-F's count of the bytes read; a test file with the design's ladder case only.
- **Rationale**: the shared declarations let six packages build at once without touching each other's files, and the reviews read each package against the design and the decisions before it merged. The byte count follows what FFmpeg's demuxer reads, which a test of four byte ranges of one file showed differs from what the context read.
- **Result** (`eval/test_runs/macos-2026-11-04-2f81afe.txt`, at `2f81afe`): `mirage_tests '~[audio]'` passed at the first run, 325575 assertions in 533 test cases; ctest passed 546 of 546; the five Python suites passed, 28, 136, 11, 16 and 14 tests. Before that record, a ctest run at the same commit failed one test of 546, the Demuxer's seamless switches on a local file (`tests/test_demuxer_switch.cpp:492`: an audio packet's PTS of 5.25 s against a bound of 4.85 s plus 0.5), with load averages of 23.28, 18.02 and 15.30 just after; that test has failed now and then before (D-039), and passed in five runs of its own and in the next ctest run (`eval/test_runs/macos-2026-11-04-2f81afe-demuxer.txt`).
- **Overtaken** in part (2026-11-11): the byte count over HTTP is tested in ctest since WP11b, by a case of `tests/test_timeline_media.cpp` that serves a byte-range playlist's segments with `tests/HttpFileServer.h`'s Range rule (WP07's).
- **Who**: agent
- **Date**: 2026-11-04
- **Status**: pending owner confirmation

### P-083 How D-088 to D-091, D-093 and D-094 are implemented, and the records after them

- **Choice**: four agents, one per section of `plan/engineer_tools_player_fixes.md`, each on a branch of its own from `feat/player-fixes-plan`, merged into `feat/player-fixes`. Where the plan was silent, or where they went beyond it:
  - D-088 (`a7db00c`):
    - HLS is left out of the check. Near a segment's start, a target can fall inside the B-frame delay, before the segment's first keyframe, and the check would then fetch the segment before it.
    - Step 1's seek is checked too. On an MPEG-TS with B-frames, a seek to a keyframe's PTS lands after that keyframe, because its DTS is earlier.
    - The last try seeks to a second before the media's start. A seek to the start itself lands after the first keyframe, for the same reason.
    - A network read error gives the wait up. A track switch's repositioning drops it and is otherwise left as it was.
  - D-089 (`0fb839f`):
    - The PTS mode shows seconds to the millisecond ("PTS 1.480"), with no duration after it.
    - The thumbnails' decode thread works out its input's start itself, because it starts before the session has worked out its own.
    - `--ui-sub-at` asks for an absolute seek.
    - Left as they were: the seek bar's own `seek_to` on release, still dropped in `main.cpp` (now a PTS), and the GLFW scrub block that is never reached.
  - D-090 (`c28bcfe`, `0068b00`, `2eb443e`; `39ad661`, the lead agent's):
    - The pure parts live in GL-free headers (`src/YuvMatrix.h`, `src/ColourInterpretation.h`), where they are unit-tested.
    - sws is rebuilt on every change of interpretation. A change of the primaries alone, or of the transfer within one path, counts as a change of uniforms.
    - The samples' depth comes from `AVHWFramesContext::sw_format`. A buffer without an IOSurface is copied to the CPU, as a refused one is.
    - A matrix that no tag gives is kept across frame sizes, and derived again only when the HDR state flips. This is `2eb443e`, made at the lead agent's review: `c28bcfe` derived the matrix from each frame's size.
    - The frame inspector's texts no longer say that the renderer reads the tags at open (`0068b00`).
    - The log prints a pixel format's unprintable bytes as '.' (`39ad661`, after a code review of the merged branch).
  - D-091 (`7211671`, `defba3f`, `07dce07`, `651193e`, `e9ac2c9`, `05165ea`; `cfd6ae0` and `3b4e646`, the lead agent's):
    - A stream that prefers an Lt/Rt or Pro Logic II downmix gets those levels and swr's matrix encoding, as `aresample` does.
    - After an error, a pull asks the codec again up to 64 times (`Decoder::kMaxErrorsPerPull`).
    - The counts carry over a reopen. Those of `--av-report` count from when the media opened.
    - `Decoder::open` frees the codec context on every failure, and `AudioDecoder::reopen` no longer leaks its frames.
    - An audio track with no decoder plays its packets' time as silence (`e9ac2c9`), so the audio clock keeps going.
    - On a video track with no decoder, a seek does not wait for a frame, and the stall check does not say "Buffering" (`cfd6ae0`).
    - A frame no resampler can be made for (swr refuses its layout, say) plays its time as silence too (`3b4e646`, after a code review of the merged branch). Until then it was dropped, and the audio clock stopped.
    - The VideoToolbox test is compiled out of the headless build: `mirage_tests` gets `MIRAGE_HEADLESS` when the option is on.
  - D-093 (`66751ed`, the lead agent's): the code as D-088 left it.
    - A test in `tests/test_demuxer_seek.cpp` covers a seek into an MPEG-TS whose keyframes after the first are not flagged. It checks seven reads, the video queued from the first frame, the target's frame, and no frame at all from the packets 16 s back. `write_clip()` takes a bitstream filter for it.
    - The landing's comment says why such a seek reads from the start.
    - The cap first chosen was written and tested, but not committed. Its test failed on the claim the decision rested on: from 16 s back, the decoder made no frame.
  - D-094 (`63cde27`, the lead agent's):
    - `ui::timeline_duration()` (`src/UiFormat.h`, unit-tested) gives the span. `MediaSession::timeline_dur_s` keeps it, and `main.cpp` passes it wherever the container's duration was taken: the control bar, the seek bar, the thumbnails' places on it, the timeline strip, the VMAF marker and the QA flags' scrub.
    - `MediaSession::duration` stays the container's, and so does the thumbnails' sampling.
- **Alternatives**: HLS checked like the other inputs; a matrix derived from each frame's size (`c28bcfe`), which switches an untagged ladder between BT.601 and BT.709 from one variant to the next; the Lo/Ro levels whatever downmix the stream prefers; a track with no decoder, or a frame no resampler takes, left without audio, which stops the audio clock.
- **Rationale**: each follows the plan where it says something, and keeps the code's present behaviour where it says nothing.
- **Open**:
  - When a stream gives an LFE level, it is passed to swr as `aresample` passes it (×0.707107 per side, `investigate-2026-11-03/audio/results.txt`, 2a). This is untested, since no FFmpeg encoder writes such a level.
  - 64 is the agent's value.
  - By the code, a seek's flush leaves samples in the resampler, as before, so resampled input plays a few samples from before the seek.
  - By the code, a `reconfigure()` that fails (a shader that does not link, no memory for the staging frame) is not tried again. The renderer stays as far as it got, and frames can go undrawn until the interpretation changes again. Nothing falls back at `init()` either, where such a failure fails the session's start.
  - From the scripted runs: on an MPEG-TS, the scrub preview and the step back, which `ScrubDecoder` serves with its own seek, landed after the keyframe before their target, as the demuxer did before D-088. Fixed since, under D-095 (plan section 5.1, P-085).
  - From the scripted runs: with VideoToolbox, `bars_at.py` reads bar 2 of the 8-bit 4:2:2 and 4:4:4 clips one code higher than without it. Explained since: that bar is a dither of 127 and 128, which the two paths filter in a different order. It is no bug (plan section 5.2).
- **Records**:
  - The unit tests at `cfd6ae0` (`plan/engineer_tools_runs/tests/macos-2026-11-04-cfd6ae0.txt`): every case passes in both builds. That is 464 test cases in the debug build and 463 in the headless one, which leaves out the VideoToolbox case, plus the 21 `[audio]` cases in each.
  - The checks behind D-093 and D-094 (`plan/engineer_tools_runs/review-2026-11-05/`).
  - The unit tests at `ed98a2b`, whose code is `66751ed`'s (`plan/engineer_tools_runs/tests/macos-2026-11-05-ed98a2b.txt`): every case passes in both builds. That is 466 test cases in the debug build and 465 in the headless one, plus the 22 `[audio]` cases in each.
  - The scripted runs of each section's Check (`plan/engineer_tools_runs/fixes-gui-2026-11-05/`): sections 1 to 3 and 4.1 at `3d2b8cc` with the screen locked, then 4.2, 4.4 and the timed seek of section 1 at `6f5ec80` with it unlocked (`record3.txt`). Every section's Check is made.
- **Who**: agent
- **Date**: 2026-11-04 (for D-093 and D-094, 2026-11-05)
- **Status**: pending owner confirmation

### P-084 How round 1's last packages are built: WP08, WP09a and WP11a, then WP08b and WP08c after the owner's answers, and the design's process choices they use

- **Choice**
  - WP08, WP09a and WP11a were built in turn, as `eval/phase3-survey/design.md` §14 orders them, each by an agent in a worktree of its own on a branch stacked on the one before, reviewed by another agent that only read it, and fixed by a third; a workflow ran them, and handed each package the notes, fixes and owner's choices the packages before it left. The machine's sleep and lost network cut it off twice: WP09a's implementation was started again on 2026-11-05 by a new agent, which could keep or drop the one uncommitted header its first agent had left; after the second, WP09a's fix and WP08b's review were run again.
  - The questions each review raised that were the owner's went to the owner as they came, Q48 to Q57, answered as D-092, D-099 and D-100. Two packages put the answers in. WP08b (D-092 (a) and (c), D-099 (a) and (b)) changed WP08's files only, so it was built at the same time as WP09a and WP11a, which don't touch them; a second agent revised it when D-099 came, before its review and fix. WP08c (D-092 (b), D-100 (a) and (b)) came after them all, since it reaches the build and the subcommands too; its fix also changed two helpers of WP11a's acceptance test, with the agent's leave, which compared a curve's place in the timeline with a pair's number, two numbers that agree only while no pair fails, so that they compare through `timeline::pair_number()`, the assertions unchanged. WP08c's review raised two more questions, Q58 and Q59, which are open: WP08c is as its fix left it, the limit Q58 asks about stated in `src/TimelineDoc.cpp`, `src/TimelineDoc.h` and `docs/TIMELINE_FORMAT.md`.
  - From 2026-11-05 the session's permissions refused the agents' `git commit --amend`. The fixes of WP09a, WP11a, WP08b and WP08c therefore came as a second commit on each branch (`amend!`, `squash!` or plain), whose message is the one the package's commit should have, and the agent folded each pair into one commit when it cherry-picked it onto `vmaf/phase-3`: `git cherry-pick --no-commit` of both, committed with that message and the first commit's author and date. In order: `8494808` (WP08, whose fix amended its commit on 2026-11-04), `3c533cc` (D-092 and D-099, recorded before the commits that cite them), `e0fcf40` (WP09a), `c780ea2` (WP11a), `4df4560` (WP08b), `9699e94` (D-100), `74d7215` (WP08c).
  - The design's process choices these packages use, as built:
    - P-W: documents written through a temporary file renamed over the path, `timeline::write_document()` (WP08), which repeats `vmafreport::write_file`'s rule because the player, which compiles the core from round 3 on, doesn't compile `src/VMAFReport.cpp`; the subcommands' exit statuses 0, 1 and 2 (WP09a), 2 also for arguments the document can't satisfy, an `--interval` past the axis among them (D-099 (c)).
    - P-AI: the subset JSON Schema validator in `tests/test_timeline_doc.cpp` (`type`, `enum`, `required`, `properties`, `additionalProperties` and `items`, `items: false` among them), which checks the writer's output against `docs/schema/mirage-timeline-1.schema.json` and that the schema file keeps to the subset.
    - P-V: each subcommand's option table in `src/TimelineCli.cpp`, built as vmafcli's, with D-030's config file recorded by path and SHA-256, and every option's value in the document's options record under its config-file name (D-099 (c)).
    - P-N, its part for round 1: `run_timeline()` and `run_attribute()` set FFmpeg's log level and initialize its network themselves, since they are dispatched before `tools/mirage_vmaf.cpp` does it; the session fetch is WP09b's.
    - P-AD: the attribute subcommand's text layout, one block per drop and one line per event (WP09a).
    - P-T: the CLI's tests and the acceptance tests run `mirage_vmaf` as a program through `posix_spawn` and `MIRAGE_VMAF_PATH`, with its output to files (WP09a, WP11a).
    - P-Q and P-R: §3.2's two acceptance tests as one test case of four sections, so that ctest runs them in one process and makes each of their four ladders once; T = 6, W = 50 and N = 12 given on every command line, so that no default is relied on, and the curve given with `--curve` (WP11a).
    - P-U: under `MIRAGE_KEEP_MEDIA`, the acceptance test case keeps, beside each ladder's directory, `<name>.json` (the ladder report), `<name>.timeline.json` and `<name>.<rung>.answer.json`; those names, which WP14's harness is to read, are WP11a's choice.
    - P-AG: `timeline::number_of()` (WP08, `src/TimelineDoc.h`) is the one accessor for a payload number written either way, which WP11a's test uses; WP08c changed the comment of `Variant::pair` in `src/TimelineModel.h` with the agent's leave, the only change these packages made to a header another package owns.
    - P-AK: the quote check of every new file and commit message.
- **Alternatives**: the three packages at once against WP00a's declarations, which §14 orders otherwise, since each uses the one before; the owner's answers left for the end of round 1, which would have had WP08's encoding redone after WP09a and WP11a were built on it; the second commits kept as they are on `vmaf/phase-3`.
- **Rationale**: building each package on the one before let its agent use what that one built and read its commit message, and asking each review's questions at once let the encoding settle before more was built on it. One commit per package keeps `vmaf/phase-3` as P-082's packages are, one commit each with its whole message.
- **Result** (`eval/test_runs/macos-2026-11-06-74d7215.txt`, at `74d7215`): `mirage_tests '~[audio]'` passed at the first run, 501535 assertions in 584 test cases, §3.2's two acceptance tests among them, one test case of four sections; ctest passed 597 of 597; the five Python suites passed, 28, 136, 11, 16 and 14 tests.
- **Overtaken** (2026-11-06, D-101): the owner answered Q58 and Q59, which the Choice calls open, as the agent recommended, keeping WP08c as built.
- **Who**: agent
- **Date**: 2026-11-06
- **Status**: pending owner confirmation

### P-085 How plan section 5 is implemented (D-095), and its records

- **Choice**: under D-095 the lead agent planned section 5 of `plan/engineer_tools_player_fixes.md` (`377475a`) and audited the plan with the audit-docs skill: four cycles, 16 issues fixed. Then it made the fixes:
  - 5.1 (`9b8f04a`): after its seek, `ScrubDecoder`'s request waits for a keyframe at or before `seek_pts`, as `Demuxer::read_loop` does (D-088).
    - Packets are read but not decoded until then. A packet whose dts passes `seek_pts`, or the end of the media, starts the next try, 1, 2, 4 … s further back.
    - From the media's start (a second before it, or start_time when that is refused) it reads on without waiting (D-093). A failed seek gives up the wait.
    - HLS is left out (its input format, "hls"). The KeyframeIndex way in takes the same check when it misses, and every packet still goes to the index.
  - 5.2: no code. Bar 2 of the 8-bit 4:2:2 and 4:4:4 clips is a dither of 127 and 128. The HW path filters it before converting, and the software path after.
  - 5.3 (`7d3ee19`, `380b5fd`): the text buffer grows to 1024 bytes a character. Measuring and drawing take the same text from `easy_font_ascii()`, with each UTF-8 character as one ASCII stand-in.
  - 5.4 (`ec2e8e6`): on a blank video track, the size, frame-rate and range chips come from the track's codec parameters, stream frame rate and transfer, and the decode chip says "no decoder".
- **Alternatives**:
  - 5.1: a cap on the tries, as D-093 first had it and withdrew.
  - 5.2: filtering in the shader, the agent's scratch fix. It changed nothing, because the samples themselves differ.
  - 5.3: a larger fixed buffer, or non-ASCII dropped.
- **Rationale**: 5.1 brings D-088 and D-093 to the other component that seeks. 5.3 and 5.4 show what is there.
- **Open**: the thumbnails' decoder (`ThumbnailStrip`) seeks in the MPEG-TS too. Its decoder fills the logs with errors there ("Could not find ref with POC"), and where it lands was not checked.
- **Records**:
  - `plan/engineer_tools_runs/fixes2-2026-11-05/`: 5.1 to 5.4 at `380b5fd`.
  - The unit tests at `57c3a10` (`plan/engineer_tools_runs/tests/macos-2026-11-05-57c3a10.txt`): every case passes in both builds. That is 467 test cases in the debug build and 466 in the headless one, plus the 22 `[audio]` cases in each.
- **Who**: agent, under D-095
- **Date**: 2026-11-05
- **Status**: pending owner confirmation

### P-086 How `plan/hls_markers_usability.md` is implemented (D-095, D-102), and its records

- **Choice**: under D-095 the agent planned the fixes the owner asked for on 2026-11-06 (`plan/hls_markers_usability.md`, `71d263a`). It audited the plan against the code (five line references and one source corrected), then made the fixes in `2eab999`, and section 3's fixes 2, 3 and 4 in `2d08592`, `9ca5b66` and `99b9f2f`. Section 4 is D-102. Where the plan was silent, or where the agent went beyond it:
  - Section 1, the check with nothing playing:
    - The launcher docks the inspector as playback does, and centres its card in the space left. Esc closes the inspector there, and a width the user drags is saved.
    - `--ui-snapshot` on the launcher waits for `NetInspector::qa_idle()`, then for `<frame>` frames, and for 300 s at most (the agent's value). A probe never started counts as idle. The first version also waited for a result version that a hidden tab never syncs, so a failed open's capture hung; that was fixed before the commit.
    - A failed open under `--ui-snapshot` now captures the launcher and exits with status 0. Before, it waited for the alarm.
    - "Check it" is offered for an MPD too: this FFmpeg opens none, and the tab has a DASH mode.
    - The launcher's error text is cut to its banner by the existing `ellipsize`, with the whole text on hover. Before, a long one ran past the banner.
    - `run_session` still applies `--ui-net` to every session. A spec applied on the launcher is applied again when a file then plays.
  - Section 2: the 2026-11-05 record's `marker_open=1` opened the demo's `break-1`, the event after `chapter-1`. It is `marker_open=0` now.
  - Section 3: the plan's first rule, a column up to 45% of the card, pushed the offsets and the gauge out of view at the inspector's automatic width (scratch runs, not committed). The column takes the room the other columns leave instead, 130 px at least, as before.
  - Section 3, fixes 2 and 3: on the owner's packages the cut in the middle left every row alike, and so did fix 2 (`2d08592`), which drops what a group's labels share at either end. Those NAMEs carry the language at the head and three codec families' own tails.
    - Fix 3 (`9ca5b66`) keeps only the tokens that not every label of the group has, wherever they are. A bar in the kind's colour replaces the group's head.
    - Fix 2's rows are its fallback.
    - The groups are taken over every rendition of the check, not one card.
    - A scripted `marker_open=` logs the opened card's rows as shown. That is how the record counts them at the real width.
    - Fix 4 (`99b9f2f`), after the agent checked fix 3 on the owner's five packages, which are kept outside the repository. Every row there was unique, but:
      - '.' had split a layout such as "5.1";
      - a role token in 83% to 97% of the labels had stayed, pushing the codec into the cut.
    - Fix 4 splits at ' ', '/' and '_' only. It drops a token at least 80% of the labels have when the rows stay apart (80% is the agent's value), and keeps the first of the tokens that come in exactly the same labels. The rest are joined by spaces, and then the ends the rows share are dropped.
    - On those packages, every card's rows are unique as shown, 71 to 174 a card. 8 rows of the 563 are cut in the middle, where 45 of one package's 102 were with fix 3.
  - Section 4: the JSON gets `"missing_severity"` beside `"missing"`. A key is added and none is changed. The page reads a report without it as warnings.
  - Section 5: `--help` only; the text output stays as it was.
- **Alternatives**: those of the plan's sections; for section 3, the plan's first rule.
- **Rationale**: each follows the plan where it says something, and the owner's report where it says nothing.
- **Open**:
  - No scripted run clicked the launcher's link or the banner's "Check it", or pressed `N` there. "Check it" calls `NetInspector::check_url`, as `hls=` and `dash=` do.
  - The record parsed the HTML page's script with JavaScriptCore and checked the data it reads, but did not open the page in a browser.
  - No run drew the Alignment timeline's circle for a missing marker, now red for a missing tag: the names package has no media to play.
  - On `feat/player-fixes` the inspector's `seek_to` is an absolute PTS (D-089). This branch's "Play from 3 s before the break" gives a position, as PR #7 does. Whichever of the two branches merges later converts it with `ui::pts_at(…, in.start)`, as the Manifest tab's seek does there.
- **Records**:
  - `plan/engineer_tools_runs/hls-markers-usability-2026-11-06/`, at `efed1c7`, whose code is `2eab999`'s. It covers:
    - the check from the launcher with nothing playing, and `tests/hlsmarkers_gui.sh` passing;
    - each tab's JSON report, the command line's byte for byte;
    - the names package's two errors;
    - the session's way in, as before.
  - The unit tests at `efed1c7` (`plan/engineer_tools_runs/tests/macos-2026-11-06-efed1c7.txt`): every case passes in both builds. That is 446 test cases in each, plus the 13 `[audio]` cases in each.
  - Fix 2: `record2.txt` in the same folder, at `7b647a1`, whose code is `2d08592`'s. Its unit tests are `macos-2026-11-06-7b647a1.txt`.
  - Fix 3: `record3.txt`, at `a218aad`, whose code is `9ca5b66`'s. It covers the mixed package, thirty made-up renditions of the owner's shape. Each card's 31 rows, as shown at the inspector's automatic width, are all unique. Its unit tests are `macos-2026-11-06-a218aad.txt`: every case passes in both builds, 448 test cases in the debug build and 448 in the headless one, plus the 13 `[audio]` cases in each.
  - Fix 4: `record4.txt`, at `47b6a46`, whose code is `99b9f2f`'s. It covers the mixed2 package (two bit rates of one codec and one of another per language, a role in two of 32) and the mixed package. Each card's rows, as shown, are all unique. Its unit tests are `macos-2026-11-06-47b6a46.txt`: every case passes in both builds, 448 test cases in the debug build and 448 in the headless one, plus the 13 `[audio]` cases in each.
- **Who**: agent, under D-095
- **Date**: 2026-11-06
- **Status**: pending owner confirmation

### P-087 How round 2's packages are built: WP00b, WP05 and WP07, then WP05b, WP09b, WP09c, WP11b, WP05c and WP09d after the owner's answers, and round 3's WP14 beside them; the design's process choices they use

- **Choice**
  - Round 2's packages were built as P-082's and P-084's were, each by an agent in a worktree of its own, reviewed by a second agent that only read it and fixed by a third, in workflows that ran two lines at once where the packages' files allowed it: WP05 beside WP00b then WP07 (`dbaa5f4`, `52410f8`, `6759f42`); then, on the owner's answers to the questions their reviews raised (D-108, D-109), WP05b beside WP09b (`a36b064`, `5d3e93e`); then WP09c beside WP11b (`10cedf0`, `0cb052f`), and beside them WP05c, on D-110 (`fed0734`); then WP09d, comments and documents only, after D-110 and D-111 (`dab17c1`). Each fix came as a second commit, which the agent folded into the package's one commit when it cherry-picked it onto `vmaf/phase-3`, as P-084 has it. `main` was merged into the branch twice on the way (`4cc29e3`, `fbcaa55`), the decisions kept in number order.
  - Leaves the lead gave beyond §14's lists, each named in its package's commit: WP05 in WP04's `src/PlaylistEvents.cpp`, for D-106 (e)'s hand-on; WP05b in WP04's `src/PlaylistEvents.{h,cpp}` and its test, for D-109 (b) and (d), with additions only to the header; WP09b in WP07's `src/SessionPlan.cpp` and its test, for D-108 (b), and in the comments of `src/SessionPlan.{h,cpp}`, `src/SessionFetch.{h,cpp}` and `Session::wallclock_anchor_utc`; WP09c in `docs/TIMELINE_FORMAT.md`, and in the constructor of WP05b's `tests/Scte35TestSections.h`, whose Ladder decoded each message a second time once `build()` decoded them; WP11b in WP07's `fetch_url()`, whose check compared a URL's text before its dot segments were resolved, a small bug that WP09b's fix found, and in WP06's `tests/test_timeline_media.cpp`; WP09d in the comments of WP05c's, WP07's and WP09c's files and, through its fix, of four test files, comments only.
  - Interruptions, each run again from what was left: a lost network connection cut WP09b's fix off before it had changed anything, and a new agent made it; the machine's sleep, on battery with its lid closed, cut off WP09d's implementer after it had committed and before it reported, whose review was then made of that commit, WP14's first implementer before it had committed, whose files a new agent finished, and the last step of Phase 4's survey.
  - Two lapses of the lead's, and what changed after them. A message the lead sent WP09c's agent while it worked started a second copy of that agent in the same worktree; the lead stopped the copy once the agent reported it, and the package's commit is the workflow agent's. The lead no longer answers a workflow's agent while it runs. And an agent read the lead's notes outside the repository, which say where the work order is kept; it opened nothing of the work order, and the agents' prompts now forbid reading those notes, the workflow journals and other agents' transcripts.
  - WP14, a package of round 3, was started once its own questions were answered, before round 3's others were, for D-112's aim of finishing sooner.
  - The design's process choices these packages use, as built:
    - P-AI: the subset validator also takes `const`, `allOf`, `if` and `then` (WP09b), tested in `tests/test_timeline_doc.cpp`, by which the schema file types the session part's payloads by their source or type.
    - P-N, its part for round 2: NetworkLogger compiled into `mirage_vmaf` unchanged (D-103) and installed for the fetch alone (WP07); `run_timeline()` installs its own SIGINT and SIGTERM handlers, as `score_ladder()` does, and passes their stop token to the playlist reads, the demux passes and `fetch_session()` (WP09b).
    - P-O: `tests/HttpFileServer.h`'s delay, redirect, stall and Range rules (WP07), the Range rule now testing the demux pass's byte count over HTTP (WP11b; P-082's dated line).
    - P-L and P-M: the decoder's CRC through `av_crc()` and its base64 through `av_base64_decode()` (WP05); the tests' sections built from field values by one header-only writer, `tests/Scte35TestSections.h` (WP05b); the optional vectors case run against the survey's collected messages outside the repository only, no figure of it committed (D-107).
    - P-S: the composite example's ctest case holds the late segment for 1 s (WP11b); the harness for the example's 2.3 s, building the session's document again from the case's kept report and plan against a server of its own (WP14).
    - P-T: the composite example tagged `[timeline][attribution][acceptance]`, as WP11a's case is, where design §9.3 tags it `[attribution][session]`; the harness selects both cases by those tags.
    - P-U: the composite example keeps `<name>.session.json`, `.session.plan.json`, `.session.timeline.json` and `.session.answer.json` beside its ladder.
    - P-AF: `eval/timeline/` in standard-library Python, run as `python3 -I -B`, and POSIX sh; `cmd.txt` and `environment.txt` in each record; the local directories replaced and then searched for, as P-011 has it, exit status 3 where something local is left. `check.py` compares every key and payload member in its order but the options record's members Q75 asks about, leaves the measured values out, checks each request's times against each other and the late one's against its delay, and leaves out the report's model, scaler and pair numbers, which it could compare with D-024's, D-025's and D-092 (b)'s values; a build with steps left, or a HEAD that changed, is a warning, not a failure.
    - P-AK: the quote check of every new file and commit message.
- **Alternatives**: the packages one after another; the reviews' fixes kept as commits of their own; WP14 after round 3's other questions; the composite example tagged as design §9.3 has it; the harness comparing the report's model, scaler and pair numbers, or failing on a stale build.
- **Rationale**: as P-082's and P-084's: two lines at once where no file has two owners, each review's questions asked as they came; a leave lets a package finish what a decision asks of a file it doesn't own without a package of its own for a few lines; and a run started again from what was left keeps the work an interruption cut short.
- **Result** (`eval/test_runs/macos-2026-11-12-f7d5ed8.txt`, at `f7d5ed8`): `mirage_tests '~[audio]'` passed at the first run, 583484 assertions in 709 test cases, the optional vectors case skipped; ctest passed all of its 731 tests, the vectors case skipped; the six Python suites passed, 28, 136, 11, 16, 14 and 19 tests; load averages 5.61, 5.13 and 4.73 at the start. The harness at the same commit (`eval/timeline/run-f7d5ed8/`): `check.py: PASS: 5 records, 16 documents, every answer as the layouts give it` and `run_all.sh: PASS`.
- **Correction** (2026-11-18, P-093): the Result quotes `run_all.sh: PASS`, the line the harness prints to its console, which no committed file holds: the record at `f7d5ed8` shows the harness's pass by `check.txt`'s `check.py: PASS: 5 records, 16 documents, every answer as the layouts give it`, the exit status 0 of each command its seven `cmd.txt` files record and the warnings `(none)` in `environment.txt`.
- **Who**: agent
- **Date**: 2026-11-12
- **Status**: pending owner confirmation

P-088 to P-092 are on a branch not yet merged; whoever merges later puts the entries in number order.

### P-093 How round 3's packages are built: WP00c, WP15b and WP09e, then WP12, WP09f, WP13 and WP12b, and the follow-ups WP12c, WP13b and WP13c after the owner's answers; the design's process choices they use

- **Choice**
  - Round 3's packages were built as round 2's were (P-087), each by an agent in a worktree of its own, reviewed by a second agent that only read it and fixed by a third, in workflows that ran beside Phase 4's packages where the files allowed it: WP00c, WP15b and WP09e on round 3's answers and D-113 (`829df5e`, `a8c352d`, `c7be9aa`), after the panel's plan as the owner approved it (`6e65ffc`; D-114 (a)); WP12 (`e896360`), then WP09f on D-120 (`ad14e88`) and WP13 on WP12 (`ec21c05`); WP12b on D-121 (`3226fb6`); WP12c, then WP13b on its tip, on D-124 (`430a8aa`, `c54db05`), beside Phase 4's follow-up of D-123; and WP13c on D-125 (`dee2da4`). Each fix came as a second commit, which the lead folded into the package's one commit when it cherry-picked it onto `vmaf/phase-3`, as P-084 has it.
  - Follow-ups put in the owner's answers to the questions the packages raised, each with its tests: WP12b those of D-121, WP12c and WP13b those of D-124, WP13c those of D-125; D-126 kept WP13c's readings and changed no code. WP13c was begun on the agent's recommendations ahead of the owner's answer, in a worktree of its own, and its brief cited D-125 once the owner had answered, before anything of it was merged.
  - The lead's own changes, where a review asked for one in a file no package owned, each in a commit of its own after the package's: `timeline::find_report()` moved from the panel's loader header into the core's document header, which both programs compile, so that `mirage_vmaf` no longer includes the loader header for one function, with comments the two packages' files didn't hold (`4f82aa8`); `eval/timeline/README.md`'s rows for the follow-ups' QA cases (`4f82aa8`, `239cc4e`); and the comment that D-126 answered (`140d2ca`).
  - Interruptions, each run again from what was left: the machine's sleep, on battery with its lid closed, cut off WP12's first implementer before it had changed a file (2026-11-12 to 2026-11-13), and a new one made it; the battery ran down and the machine hibernated from 2026-11-13 to 2026-11-16, after which the agents then running, WP13's fixer among them, went on by themselves; and the machine's sleep overnight on 2026-11-17 cut off WP13c's first implementer with its changes uncommitted, which a second implementer read and finished once the machine was back on its charger.
  - Slips, none of which reached the branch: an agent's syntax check wrote a `__pycache__` directory into its worktree, which it removed at once; two agents wrote scratch files into a shared directory outside the repository, perhaps over earlier files of the same names; and the lead's record of D-124 left two sentences stale, the pending document's open paragraph and the status's list of the owner's decisions, which `b8889a8` corrected.
  - The design's process choices these packages use, as built:
    - P-C: WP00c wired round 3's files into the build as empty compiling files, WP12's loader and math with their four test files in `mirage_tests` and the player, WP13's panel in the player only, and the timeline's core in the player; no commit after it changed `CMakeLists.txt` or `CMakePresets.json`.
    - P-AJ: `src/TimelineView.h` has its own copies of `nice_step()` and `axis_label()` (WP12), `src/NetInspectorAlign.cpp` unchanged; on an axis without seconds the panel labels frame numbers itself (D-121 (e)).
    - P-Z, its part for the panel: the loader computes the hashes of the files it reads, and takes the report by the SHA-256 of its bytes or, for a redacted copy, of its scores digest (WP12).
    - P-T: `tests/test_timeline_cli.cpp` runs `mirage_vmaf attribute` as a program for the report path's rule (WP12c).
    - P-U and P-AF: the panel's scripted QA, `eval/timeline/ui-qa-2026-11-16/run.sh` and its checker, takes D-069's ladders from the acceptance case run with `MIRAGE_KEEP_MEDIA`, its record's local directories replaced as P-011 has it (WP13); `eval/timeline/ui-qa-followups.sh` and its checker follow its method for the follow-ups' three cases (WP13b, WP13c).
    - P-AK: the quote check of every new file, commit message and record.
- **Alternatives**: the packages one after another; the follow-ups' fixes left to the packages after them; WP13c begun only after the owner's answer.
- **Rationale**: as P-087's: parallel lines where no file has two owners, each review's questions asked as they came, a follow-up for each set of answers that changes code, and a run started again from what was left keeps the work an interruption cut short.
- **Result** (`eval/test_runs/macos-2026-11-18-140d2ca.txt`, at `140d2ca`, Phase 3's last code): `mirage_tests '~[audio]'` passed at the first run, 693660 assertions in 765 test cases, the optional vectors case skipped; ctest passed all of its 787 tests, the vectors case skipped; the six Python suites passed, 28, 136, 11, 16, 14 and 20 tests; load averages 7.31, 6.12 and 6.93 at the start. The harness at the same commit (`eval/timeline/run-140d2ca/`): `check.py: PASS: 5 records, 16 documents, every answer as the layouts give it` and `run_all.sh: PASS`, with no warning. The follow-ups' scripted QA of the panel, `eval/timeline/ui-qa-followups.sh`, is written and not run yet, the owner giving the time for runs that open the player's windows.
- **Correction** (2026-11-18): the Result, and `4b86875`'s message, quote `run_all.sh: PASS`, the line the harness prints to its console, which no committed file holds: the record at `140d2ca` shows the harness's pass by `check.txt`'s `check.py: PASS: 5 records, 16 documents, every answer as the layouts give it`, the exit status 0 of each command its seven `cmd.txt` files record and the warnings `(none)` in `environment.txt`; P-087's Result has a line of its own for the same quote.
- **Who**: agent
- **Date**: 2026-11-18
- **Status**: pending owner confirmation

P-094 to P-097 are on branches not yet merged; whoever merges later puts the entries in number order.

### P-098 The HLS check: an audio-only variant and its audio group are not added up

- **Choice**
  - `analyze_conformance` (`src/HlsConform.cpp`) measured a variant's peak and average segment bit rates as its own playlist's plus those of the largest audio rendition of its group that has a playlist of its own. For a variant without video that counts too much, in two ways. Where the rendition's playlist is the variant's own, an audio-only variant listed again in its group, the one playlist was counted twice. Where it is another playlist, that rendition plays in place of the variant, not on top of it.
  - Since `3276558` a rendition whose URI is the variant's own is not added, and for a variant without video the measured value is the larger of the two. A variant has no video when the segments read of its playlist hold audio and no video or, where no segment says, when its CODECS lists audio formats alone. In every other case the two are added as before. The notes of the BANDWIDTH and AVERAGE-BANDWIDTH checks say which was done.
  - Made under D-095, without asking: a defect of the check, found on the way of other work.
- **How it was found**: on 2026-12-04 the agent ran the check and Apple's `mediastreamvalidator` over the HLS URLs of five open-source players' test lists, for a paper's survey, and set the two tools' measured rates side by side. They differed on audio-only variants with an audio group: `audio-only-dupe-groups` and `demuxed-ts-with-audio-only-rendition` of video.js http-streaming's list, whose audio-only variants are listed again as the renditions of their groups; the two `alt-audio-no-video` streams of hls.js's list and the audio-only variant of Apple's `bipbop_16x9`, whose groups hold another rendition. The validator's messages give, for such a variant, the rendition's rate alone. The record of that comparison is not committed yet: MEASUREMENT PENDING for its numbers, which this entry does not quote.
- **Alternatives**
  - Skip only a rendition whose URI is the variant's own. That leaves the sum for an audio-only variant with another rendition in its group.
  - Tell an audio-only variant by its CODECS alone. A master without CODECS would keep the sum where the segments read show audio only.
  - The larger of the two for every variant. A variant with video plays together with a rendition of its group, and RFC 8216 §4.3.4.2 asks for their sum.
- **Rationale**: RFC 8216 §4.3.4.2 makes BANDWIDTH "the largest sum of peak segment bit rates that is produced by any playable combination of Renditions". An audio-only variant's playlist and an audio rendition of its group are two renditions of the one audio track, of which a player plays one: they are not a combination. Reading what the media holds before what the master declares is the check's rule everywhere else.
- **Result**: `tests/test_hls_conform.cpp`, "analyze_conformance: an audio-only variant and its audio group are not added up": a variant listed again in its own group, a smaller and a larger rendition beside it, an unread playlist with and without CODECS, and a video variant of the same group, which is unchanged. No record of the unit test suite at `3276558` is committed: MEASUREMENT PENDING.
- **Addition** (2026-12-10): the comparison that showed the defect is committed since 2026-12-07 (`2c8c4e9`), in `eval/public-survey/validator/`, and what the correction changed in the six manifests run again is in `eval/public-survey/table-2026-12-07/fix_effect.txt`; so "How it was found" no longer has a MEASUREMENT PENDING. The Result's, for the unit test suite at `3276558`, still holds.
- **Who**: agent
- **Date**: 2026-12-04
- **Status**: confirmed by the owner (2026-12-10, D-134)

### P-099 The scorer's two time origins as built (D-133 (a))

- **Choice**: what D-133 (a) leaves to the implementation (`3ef0a5d`, documents `b7bb3a7`):
  - **Each input's own start** (`VMAFTimeOrigin::InputStart`; an explicit pair, a mezzanine). `DecodeCtx::clock()` starts an input at its video stream's start when the format has `AVFMT_TS_DISCONT` and that start is later than the container's, and at the container's start otherwise, as before. This is what `correct_input_start_times()` does when the video stream is the only one a command enables; the analysis reads no other stream. The alignment record's `start_from` then says `video-stream`.
  - **A common origin** (`VMAFTimeOrigin::Common`; a ladder against its top rung). The origin is timestamp zero for both inputs, not the earlier of the two starts: zero is the one instant that needs neither input's start to be known, and any common instant pairs the same frames (`tests/test_vmaf_align.cpp` has the case with another origin). The record's `timestamp_origin` is `common`, both `start` values are 0 and `start_from` is `zero`; each input's first timestamp is still in its `sequences`.
  - **Discontinuity sequences with a common origin** keep that origin: a later sequence is not measured from its own first frame, as D-046 has it for each input's own start, so equal timestamps go on pairing after a restart. Two rungs whose sequences restart at timestamps they do not share then pair nothing in that sequence, and the failure rate and its warning say so (D-028); no frame is paired by guessing.
  - **A warning** in a pair's `warnings` when, with a common origin, the two videos start more than the tolerance apart: the frames before the later start have no partner, and the counts alone do not say why.
  - **No option** on the command line chooses the origin: the mode does, as D-133 (a) states it.
- **Alternatives**: the earlier of the two video starts as the common origin, which needs both starts known and changes nothing in the pairs; each sequence's common origin taken anew from the earlier of the two sequences' first frames, which pairs sequences that share no timestamps by their starts, the guess D-133 (a) rules out for a ladder; an information line in place of the warning.
- **Rationale**: the least that D-133 (a) asks for, with the pairs a reader can check from the timestamps alone.
- **Result**: `tests/test_vmaf_align.cpp`, "a common origin pairs frames of equal timestamps, in every sequence (D-133)"; `tests/test_vmaf_analyzer.cpp`, "an MPEG-TS input starts at its video, whatever its audio does (D-133)" and "with a common origin, frames of equal timestamps pair (D-133)"; `tests/test_vmaf_ladder.cpp`, the two modes' origins. The first of the analyzer's cases fails with the origin as it was, in a build that was not committed. No record of the unit test suite at these commits is committed, nor a comparison with FFmpeg's libvmaf on the streams that showed the defect when this entry was written; that comparison is now `eval/public-ladders/time-origin-2026-12-07/` (`summary.txt`).
- **Who**: agent
- **Date**: 2026-12-07
- **Status**: confirmed by the owner (2026-12-10, D-134)

### P-100 The checks' frame-rate estimate as built: the median of half-segment spans (D-133 (f))

- **Choice**: `hls::frame_rate_of()` (`1aae696`) does not take the median of the intervals between neighbouring frames, which is what the agent recommended and D-133 (f) records. With the timestamps in presentation order and k half the number of intervals, it takes k over the median of the spans of k intervals, one span from each frame that has a frame k places after it. Timestamps that repeat count once. `kRateSlack` is unchanged, and both checks use the function through `conformprobe::read_segment()`.
- **Why not the decision's letter**: a frame of 59.94 fps is 1501.5 ticks of MPEG-TS's 1/90000 s, written as 1501 and 1502 ticks in turn. The median of single intervals is one of the two, a rate of 59.96 or 59.92, and the check would report the most common frame rate of broadcast-derived streams as wrong. The agent saw this while writing the function, after the owner had answered.
- **Alternatives**: the median of single intervals with a wider `kRateSlack`, which would no longer tell 30 from 30000/1001; a fit of a line through all timestamps, which one frame far off still moves.
- **Rationale**: D-133 (f)'s own: an irregular first or last timestamp must not become a frame-rate finding, and 30 must still be told from 30000/1001. An irregular timestamp is the end of two spans at most, so the median does not move; a span of many intervals keeps the rounding small.
- **Result**: `tests/test_hls_conform.cpp`, "frame_rate_of: the median of half-segment spans": regular cadences in any order, 59.94 fps in ticks of 1/90000 s within `kRateSlack`, 30 told from 30000/1001, a late first frame, leading pictures and an early last frame, one timestamp off in the middle, few frames and repeated timestamps. The manifests of the survey that the old estimate flagged, checked again: see the Addition.
- **Addition** (2026-12-07): the estimate alone left one of the survey's false findings, on a stream whose timestamps tick in 1/600 s: a frame of 90 fps is 6 or 7 such ticks, and over the second and a half the rate is taken from, one tick is a tenth of a frame per second, fifty times `kRateSlack`. No estimate from those timestamps tells 90.00 from 90.04. `hls::frame_rate_of()` now returns, with the rate, the resolution the time base gives it, one tick on the median span, and both checks allow that resolution beside `kRateSlack` (`ab05bcb`). `kRateSlack` itself is as D-084 has it; at MPEG-TS's 1/90000 s the resolution is far below it and nothing changes. The seven manifests the old estimate flagged, run again: `eval/public-survey/table-2026-12-07/framerate_effect.txt`.
- **Who**: agent
- **Date**: 2026-12-07
- **Status**: confirmed by the owner (2026-12-10, D-134): the estimate and the allowance for the time base's resolution, as built, stand for D-133 (f)

### P-101 The survey of public manifests: its population, its records and what of them is committed (D-133 (d))

- **Choice**
  - **The population** is not chosen stream by stream: it is every `.m3u8` and `.mpd` URL in the test and demo lists of five open-source players, as their repositories had them on 2026-12-04 (`eval/public-survey/lists/sources.tsv` has each list's commit and SHA-256). The lists themselves, other projects' files, are not copied into the repository; the URLs taken from them are (`lists/candidates.tsv`).
  - **Committed**: the scripts; each scan's `index.tsv` and `run.txt` and every report, compressed with xz as the repository's other large outputs are; the tables made from them. **Not committed**: the checkers' text output; the data files and pages that Apple's tools write, of which `validator/msv_extract.py`'s tables are committed and are all that `validator/compare_hls.py` reads.
  - **A later scan's line replaces an earlier one's** for a manifest: a second pass with a longer limit, a retry of a request a host refused for its rate, and the six manifests run again with P-098's correction count in place of the first observation.
  - **A failure of this machine is not an observation of a stream**: where its network dropped during a scan and manifests failed within a second with an input/output error, their lines were taken out of the scan's `index.tsv` and the manifests run again; the scan's `run.txt` says which.
  - **Findings that state a limit of the check** (a format it does not know, a segment it could not read) are counted apart and make no report one with a defect; `survey_table.py`'s header has the rule and the whole mapping of findings to categories.
- **Alternatives**: a hand-picked set of streams; the reports uncompressed, which is seven times the size; Apple's tools' output committed, about 80 MB of another party's pages and data files; every manifest run again with the corrected checker, a second observation of streams that change.
- **Rationale**: a population somebody else chose answers the question which streams were looked at; the records are what a number is traced to (hard rule 2 of the work order), and the tables are reproduced from them by the commands of `eval/public-survey/README.md`.
- **Result**: `eval/public-survey/table-2026-12-07/survey.txt` and `eval/public-survey/validator/result-2026-12-07/`, as `eval/public-survey/README.md` quotes them. Six manifests of one host are still refused for the rate of requests and are being tried again; the tables are made again when they answer.
- **Who**: agent
- **Date**: 2026-12-07
- **Status**: confirmed by the owner (2026-12-10, D-134)

### P-102 The fault ladders: how they are made, what is recorded, and how the faults are checked (D-133 (b), (c))

- **Choice**: what D-133 (b) and (c) leave to the implementation (`eval/fault-ladders/README.md`):
  - **One program in every rung and in the mezzanine**: each rung is three encoder runs, the main content before the ad, the ad, and the main content after it, as a stitched ad is encoded apart from the stream; the timestamps go on through both splices and each PID's continuity counter goes on from one run to the next, so that a splice is a change of content and of nothing else. Every segment is one closed GOP. The rungs are video only.
  - **Where the faults are**: the starved segment is main segment 50 and the cut packets are in main segment 60, both after the ad; the cut starts halfway into the file. The response held is that of `v540/main_040.ts`. The ad is the trailer's seconds 10 to 42. D-133 (b) names none of these places.
  - **The mezzanine** is the program encoded once, losslessly, in one file with the timestamps of the rungs; the three fault ladders use the fault-free ladder's.
  - **Found** means that a drop on the fault rung's curve has a frame of the fault. For the ad, whose 768 frames several drops cover, the record gives how many of its frames lie in such drops. A drop with no frame of the fault is counted as another drop, on the fault rung's curve or on the others; on the fault-free ladder every drop is one.
  - **The sweep** asks each timeline for the drops of T 6, 8, 10, 12, 15, 20, 25 and 30 with W 50 and N 12, from the document and the report, scoring nothing again.
  - **The events** listed for a fault's drops are counted without margins and with 0.5 s on either side.
  - **Committed**: the scripts, each ladder's layout, commands and playlists, each run's report, timeline and answers (xz), the tables; the bytes cut out of the one segment. **Not committed**: the clips, the segments, the mezzanine.
- **Alternatives**: one encoder run per rung with the ad spliced in before encoding, in which the encoder carries its rate control across the splice; faults before the ad; a mezzanine per ladder; a fault counted as found only when a drop covers a given share of its frames.
- **Rationale**: a ladder as a packager with an ad stitcher would make it, with one difference from the fault-free ladder at a place the layout records; and counts that say what the detector marked without a threshold of their own.
- **Result**: `eval/fault-ladders/README.md` quotes `check_faults.tsv`, `sweep/sweep.tsv` and `fault-events/fault_events.tsv`. The encodes are not the same bytes from run to run: the rungs' measured BANDWIDTH differs between the four ladders, so a number of this record is that of these encodes.
- **Addition** (2026-12-07): **found**, as defined above, says that a drop has a frame of the fault. It does not say that the fault made the drop, and the first record had nothing to say so with. `sweep.py` now gives a control beside each count: how many of the fault's frames lie in drops on the ladder without a fault, in the same mode at the same T, and the deepest drop there. At T 6 the control is clean for the starved segment alone. Of the ad's 768 frames, 412 are in drops without the fault (464 against the mezzanine), and the ladder without a fault has a drop over the same frames, 6577 to 6614, as the drop at the cut packets, 13 points deep where the fault's is 82. From T 12 the control has no drop at any fault's frames, in either mode. The sweep also gives, for the ladder without a fault, the frames its drops cover on each rung: at T 6, 6910 and 7874 of the 7968 frames of the two lowest rungs. The values of the first sweep are unchanged; `eval/fault-ladders/README.md` has the tables with the control.
- **Who**: agent
- **Date**: 2026-12-07
- **Status**: confirmed by the owner (2026-12-10, D-134)

### P-103 The public ladders: which are scored, and what of their runs is committed (D-133 (d))

- **Choice**
  - **Which**: of the HLS manifests of the survey's scans with more than one video size, those the scorer and the timeline take: MPEG-TS segments alone, not encrypted, on demand (`eval/public-ladders/candidates-2026-12-07.tsv`: 19 of 58). Of the 19, a ladder that is a copy of another is left out (3), and so is one in which each rung shows its own name (3), since a score between two such rungs measures the label. The other 13 are scored and counted (`eval/public-ladders/selection.tsv`).
  - **One ladder was scored and is not counted**: `h033`, whose rungs are cards with their names. It was among the twelve ladders first chosen on 2026-12-04, from their manifests alone. Its pictures were looked at on 2026-12-07, when one frame of the top and of the bottom rung of every ladder scored was. Its run stays in the record.
  - **Two ladders were added on 2026-12-07**: `h037` and `h136`, Apple's test pattern in forms whose rungs show the same picture. They were not among the twelve first chosen, which had none of the pattern's six packagings.
  - **Committed**: per ladder its steps, its logs (compressed when large), and its report, timeline and answers, compressed with xz; the totals. A failed attempt of a ladder is not committed: it records this machine's network, as P-101 has it for the survey.
- **Alternatives**: every one of the 19, in which the copies count twice and the labelled patterns add 30-minute ladders whose scores measure a label; the twelve first chosen as they were, in which one label card is counted and two ladders that show the same pictures in every rung are not.
- **Rationale**: a rule that a reader can check from the record without the results, in place of a list of ladders.
- **Result**: `eval/public-ladders/README.md`.
- **Who**: agent
- **Date**: 2026-12-07
- **Status**: confirmed by the owner (2026-12-10, D-134)

### P-104 After a second reading of the records and two rounds of review of the paper's draft: which runs count, which reruns compare, two LCEVC streams among the ladders, and the records added (D-133 (c), (d), (f))

- **Choice**
  - **A run that this machine slept through or lost its network during is not an observation of a stream, also when it wrote a report.** P-101 took out the manifests that failed within a second when the network dropped; a run that went on and wrote a report with requests lost is the same failure in a quieter form. Two signs tell such a run. `index.tsv`'s seconds, which `scan.py` counts on a clock that stops while the machine sleeps, are well below the time the checker's own output gives. Or the checker's output names the manifest's own host as not resolved, or the network as unreachable, after the manifest was fetched from that host. The agent applied both on 2026-12-10 to the output of every run of every scan, which is not committed:
    - `scan-2026-12-08-retry429/`: `d275` and `d276` at their first runs (491.8 s against the checker's 1234.8 s, 10.5 s against 664.5 s) and `d276` again at its second (22.7 s against 61.2 s, the lid shut). Their lines were taken out and the manifests run again; `run.txt` says so.
    - `scan-2026-12-07-retry429/`: `d271` and `d109`, whose output names their own host as not resolved during the run; `d271`'s report sized 994 of the 3600 segments that have a size, `d109`'s 5396 of 5400. Both were run again in `scan-2026-12-08-retry429/`, whose lines replace theirs in the tables.
    - `scan-2026-12-07-framerate/`: `d072` and `d073`, which sized 2474 and 4795 segments where their earlier reports sized 3125 and 6262. They read the same segments as before, and that scan serves the frame-rate comparison alone, so they stay; their bit rates are not to be quoted.
    - No run of the scans of 2026-12-04 and 2026-12-05 shows either sign, the tables of Apple's tools hold no message of a lost connection or an unresolved host, and the logs of the public ladders' runs hold no line of a failed read.
    - A request that timed out on a connection that otherwise answered is neither sign. `d312`'s report of 2026-12-10 sized 1787 of 1800 segments, 13 requests having timed out, and `d305`'s log has one connection attempt that timed out. Both runs took as long by `index.tsv` as by the checker's own clock, name no host as unresolved, and count as they are.
  - **A run that the host refused part-way is not an observation either, and is made again once the host counts anew.** On 2026-12-10 `d109`'s run of 12:14:53Z was answered 429 Too Many Requests after 859 of its 5400 segments had a size. The host, the DASH-IF live simulator, allows an address 10000 requests in an interval, 24 hours by the default of its source; its page `/reqcount` gave the count, 14555, and the interval's end, 14:39 UTC. The line was taken out and the manifest run again after that end: 5400 of 5400 segments sized, in 1222.6 s by `index.tsv` and 1222.3 s by the checker. After that end the runs of `d276` and `d109` made 5469 requests of the new interval's 10000, by the same page.
  - **The frame-rate comparison counts the manifests whose two reports read alike** (`framerate_effect.py`, `read_alike`): the same number of segments of each variant or Representation, in the same order. `d308` is a dynamic MPD that lists other periods at each request, 18 Representations in three periods before and 12 in two after, so what its two reports find is of different media. Over the six manifests that read alike, 18 findings before, 17 of them within 0.25% of the declared rate, and 1 after; over all seven, as the script counted until now, 22 and 4.
  - **The public ladders' totals stay those of the reports as they are.** `h016` (`pts_shift`) lists each of its four renditions twice, so 4 of its 7 pairs repeat another or set a rendition against its own copy, and its 2 drops are one drop twice. The paper says so; the totals are not recounted.
  - **Two of the 13 public ladders are LCEVC streams, decoded as their base layer; they stay in the totals until the owner has said whether they should.** `h152` and `h153` are "Tears of Steel LCEVC H264" and "eSports LCEVC H264" of Shaka Player's list. Their playlists declare the enhanced picture's size, and the reports of the runs give half that width and height: FFmpeg, as these programs link it, decodes the H.264 base layer. The agent noticed it on 2026-12-10, after the runs had been counted, when a reviewer's question about what the listings show led to the reports' decoded sizes; the survey's reports had it as a warning that `RESOLUTION` is not the video's, and the selection of P-103 did not read them for it. The two hold 6 of the 49 rungs, 67269 of the 562565 frame pairs and 176 of the 779 drops. `selection.tsv`, the README and the paper now say what they are. The agent's recommendation is that they stay: what was decoded is what a player without the enhancement shows, and the scores are stated as being of the base layers.
  - **Records added on 2026-12-10**, each read from committed records or measured on public or self-made material, none changing a score:
    - the public ladders' drops by threshold, T 6 to 30 with W 50 and N 12 as D-133 (c) has them for the fault ladders (`eval/public-ladders/ladder_sweep.py`, `run-2026-12-07/sweep/`);
    - where a playlist's clock leaves the frames and where a rung's key frames leave the reference's, over every ladder (`clocks_and_keyframes.py`); a rung is called displaced when more than half of its key frames inside segments sit at another difference from the reference's than most of its key frames at segment starts do;
    - how many drops begin or end at a key frame of their rung (`drop_edges.py`, `run-2026-12-07/drop_edges.txt`);
    - one rung of each of three ladders that the key-frame count does not flag, scored by FFmpeg at fixed offsets as `x36xhzz`'s rungs were (`origin_evidence.py`'s case `offsets`, `key-frame-controls-2026-12-10/`). The three are the ladders of the 13 with key frames inside segments near the reference's and no displaced rung, less the two synthetic ones, the two LCEVC streams and the two that their lists name for a defect (`pts_shift`, `misaligned-playlists`): `h024`, `h346` and `h167`, and of each the pair with the highest mean;
    - the pictures at the edges of two faults, by their sizes, with the picture stored before the first damaged one, where the packet flagged as corrupt is (`eval/fault-ladders/edge_frames.py`), and the drops' frames in the fault ladders' sweep (`sweep.json`);
    - Apple's tools on the four fault ladders, served from this machine (`validator_diff.py`, `ladders-2026-12-07/validator/`), and again with each fault ladder given the master playlist of the ladder without a fault (`validator-declared/`), since each ladder's own master playlist declares the bit rates of its own segments;
    - the consistency check with the program of the ladder runs, on the first 3000 frames and on every frame (`eval/consistency/defaults-3000-3ef0a5d/`, `defaults-full-3ef0a5d/`);
    - what `hlsreport` prints under each issue (`msv_extract.py`, `issue_details.tsv`), with the page's footer, which has the time of the report, left out;
    - what the count of reports with an error rests on (`survey_table.py`): the reports whose only error is the bit rate, the count when that rule allows 10%, the hosts, the reports for which no segment was read.
- **Alternatives**: the affected reports kept with a note; the manifests concerned left as not fetched; `d109` left with its report of 2026-12-07, which lacks four segments' sizes; the frame-rate comparison over all seven manifests, as before; `pts_shift`'s repeated pairs taken out of the totals, which needs a rule for a repeated rendition that the selection (P-103) does not have; the two LCEVC streams taken out of the totals, which leaves 11 ladders, 43 rungs and 603 drops and changes every count the paper gives of the public ladders.
- **Rationale**: a count in the survey is a statement about a stream, and a request that this machine lost, or that the host refused for the number of requests this work had made, says nothing about one. The two signs can be checked on a run's output without looking at its findings. The comparison of two reports means something only where both read the same media. A ladder is counted for what was decoded of it, and the paper has to say what that was.
- **Result**: `eval/public-survey/README.md` and `table-2026-12-10/`; `eval/public-ladders/README.md` and `selection.tsv`; `eval/fault-ladders/README.md`; `eval/consistency/README.md`.
- **Correction** (2026-12-10, from an audit of the paper's draft against the records): "half that width and height" holds for the upper rungs of the two LCEVC streams. The lowest rung of each is decoded at half the declared width and at its full height: 856x356 declared and 428x356 decoded on `h152`, 856x480 and 428x480 on `h153` (the runs' reports). Every rung of both is decoded at half its declared width.
- **Addition** (2026-12-10, once release 2.0.284 of Apple's tools was at hand; the runs above and the survey's comparison used 1.24.5): the runs that the paper's cases cite Apple's tools on were made again with that release, each with the validator's compatible data file and `hlsreport` and with the validator alone in its own data format: `x36xhzz` and `pts_shift` (`eval/public-survey/validator/release-2.0.284/`), and the four fault ladders with their own master playlists and with that of `none` (`eval/fault-ladders/ladders-2026-12-07/validator-2.0.284/`). The tools were taken from Apple's signed package, unpacked and not installed (`release-2.0.284/tools.txt`). What the records of 1.24.5 say of those six ladders holds with 2.0.284: the same issue of `hlsreport` about segment boundaries on `x36xhzz`, with the same values; the same duration mismatch on `pts_shift`; the same measured rates on every playlist; and no message or issue that tells a fault ladder from `none`. The validator's own messages name no boundary on `x36xhzz` in either release: the issue is `hlsreport`'s, which release 2.0.284 calls deprecated. The survey's comparison (`result-2026-12-07/`) stays that of 1.24.5, and making it again with 2.0.284 is the owner's to ask for. For these runs `msv.py` takes a tool directory and options for the validator, `msv_extract.py` writes the page's table of variants (`page_variants.tsv`, added to `extract-2026-12-04/` from the pages of that run), `msv3_extract.py` reads the validator's own format, `versions_diff.py` sets two releases side by side, and `validator_diff.py` reads an extract without `hlsreport`'s issues; the committed extracts and comparisons of 1.24.5 come out of the changed scripts byte for byte.
- **Decided** (2026-12-10): the Addition above is confirmed by D-135 (a). The rest of this entry stays pending.
- **Who**: agent
- **Date**: 2026-12-10
- **Status**: pending owner confirmation

### P-105 The survey's comparison with release 2.0.284 of Apple's tools: the first run over the list is not used, which run is, and how that release's words are paired (D-135 (b))

- **Choice**
  - **No comparison is drawn from the run of 2026-12-10 over the whole list; it is kept as a record.** The validator stops at its limit of 300 s and writes what it has. During that run this machine's connection was several times slower than on 2026-12-04, so the validator got less far: 23 manifests ran into the limit that release 1.24.5 had finished within, and 499 playlists were processed to the last segment where 722 had been (`eval/public-survey/validator/coverage_diff.py`, `release-2.0.284/survey-2026-12-10/`). The cause is the connection and not the release. Release 1.24.5, started again when the run had finished, processed 66 of `h077`'s 2024 segments in the limit, where it had processed 1667 in 60.1 s on 2026-12-04, and 271 of `h143`'s 445, where it had processed all in 98.8 s. Release 2.0.284, started again alone on `h011`, processed in 6.9 s the playlist of which it had processed 5 of 16 segments during the run. Where both runs processed alike, on 77 manifests, the two releases measured the same peak and average on all 437 playlists with rates. This is the first choice of P-104 in another form: what a tool says of a stream that it read a part of, for a reason on this machine's side, is not an observation of the stream. Set beside the checker's reports, the run would count as a message of Apple's tools, or as their silence, what the limit made.
  - **The comparison is drawn from a run in which the validator gets as far as it did on 2026-12-04**, with the first run's parameters: a limit of 300 s, two manifests at a time, the compatible data file, then `hlsreport`. It is made when the connection is again what it was, which is for the owner to say, since the agent does not choose this machine's network. The whole list is run again, and that run alone is used. `coverage_diff.py` against `extract-2026-12-04/` is the check: no manifest at the limit in the later run alone, and no playlist processed less far, the live streams apart. Should the connection hold for less than the whole list, the 23 manifests alone are run, and their lines replace those of the run of 2026-12-10, as the lines of a later scan replace those of an earlier one (P-101).
  - **The limit stays 300 s.** A longer limit for the manifests cut short would be another parameter than the first run's, and at the rate of the check `h077` alone would need more than two hours.
  - **How the words of release 2.0.284 are paired with the checker's findings** (`compare_hls.py`, `CATEGORIES`). The pairs of release 1.24.5 are as they were, and the script reproduces `result-2026-12-07/` byte for byte. Release 2.0.284 words several messages anew, and each new wording goes to the category of the message it replaces:
    - the measured peak: "Measured peak bitrate is too far above the multivariant playlist declared value" pairs with the checker's error on a `BANDWIDTH` below the measured peak. "... too far below ..." never does: the checker has a declared peak above the measured one as a note. Release 1.24.5 had one message for both directions, and the direction was read from its detail;
    - the measured average: "Measured average bitrate is too far above" and "too far below" both pair with the checker's finding on `AVERAGE-BANDWIDTH`, which is of either direction;
    - `RESOLUTION`: "Variant declared video resolution doesn't match resolution found in variant playlist track", and the same for a rendition's playlist;
    - `CODECS`: the 15 messages of the release's rule set 35001, on a codec of the media that is not declared, a declared codec whose attributes are not the media's, and a declared codec that no playlist holds;
    - `FRAME-RATE`: "Detected variant segment video frame rate exceeds variant declared frame rate", and the same for a rendition, pair with the checker's finding that `FRAME-RATE` is not the video's. With release 1.24.5 that category had no message of Apple's tools;
    - a rule number in brackets at the end of a title of `hlsreport`, which release 2.0.284 appends, is left out before the titles are compared.
    The list is settled on the run that counts: its table of messages in no category is read for further words of the release that state a defect one of the categories has.
- **Alternatives**: the run of 2026-12-10 used as it is, with 21 of the 84 manifests that both tools reported on cut short; a longer limit for those manifests; the 23 manifests alone run again, without a run of the whole list; the comparison left with release 1.24.5, as the agent had recommended before D-135.
- **Rationale**: D-135 asks what the comparison gives with the later release. A run in which the validator read less than before answers another question, how much the limit cuts on a slower connection, and the two answers cannot be told apart in its counts. One run of the whole list under one condition is the simplest record to check, and `coverage_diff.py` checks the condition by its outcome and not by a measurement of the connection. The pairs follow the rule the mapping already had: a category pairs a finding with the message that states the same defect, by the tools' own words.
- **Result**: `eval/public-survey/README.md`; `eval/public-survey/validator/coverage_diff.py`, `compare_hls.py`, `release-2.0.284/survey-2026-12-10/`. The comparison with release 2.0.284 is not made yet, and the paper's draft still gives that of release 1.24.5.
- **Who**: agent
- **Date**: 2026-12-11
- **Status**: confirmed by the owner (2026-12-11, D-136)

### P-106 The alignment check from the command line, the HLS against DASH comparison, and their records

- **Choice**
  1. `mirage_hlscheck --align` runs the check of `src/HlsAlign.h` that the player's inspector had; `--align-only` runs it and the markers without the conformance check's requests. Both are off by default: without them the text and the JSON of `mirage_hlscheck` are what they were, byte for byte on the packages of `eval/alignment/`.
  2. The start timestamps come from the segments read in full, from the first 256 kB of the first and last segment of every period of every playlist, and, where the two put the media a different distance from the playlist's times (more than `kAlignOk`, 100 ms), from the segments between them, halving, down to two neighbours.
  3. `mirage_crosscheck` (`src/CrossManifest.h`) compares an HLS master playlist with a DASH MPD from the manifests alone. A rendition is paired with a Representation by the segment addresses the two share (URI and byte offset), else by kind with the same picture height or language, in order of bit rate. A Representation is followed through the Periods by its kind, height or language and its rank by `@bandwidth`, not by its `@id`.
  4. Lengths within 100 ms are the same. A larger difference is an error above 500 ms and a warning below it between two that list the same segments, a warning between two paired by height or language, a note between two paired by order alone. Segments both list at times that differ by more than 100 ms are an error, and so are segments one lists and the other does not.
  5. Live manifests are not compared by `mirage_crosscheck`.
  6. Records: `eval/alignment/` as its README describes; of Apple's tools the titles of their messages only (P-101).
- **Open**: whether the alignment check's finding of timestamps later than the reference's is folded into the finding of the jump that causes it; the two thresholds of (4); unit tests of `--align` through `ConformProbe` (the analysis has its own; the request path has none).
- **Alternatives**: the check on by default, which would change every committed report of `mirage_hlscheck`; every segment's head read, in place of two per period and a search; pairs by `@id` and name, which packagers do not keep alike across formats.
- **Rationale**: an option leaves the survey's records reproducible; two heads per period find a jump wherever it lies at the cost of a few requests; shared addresses pair two manifests of one set of segments without a guess.
- **Result**: `eval/alignment/README.md`; `tests/test_cross_manifest.cpp`.
- **Who**: agent
- **Date**: 2026-12-13
- **Status**: confirmed by the owner (2026-12-13, D-138)

### P-107 The sizes and the parse times of the XML and the JSON form of the same MPDs: what is measured, how often, on which documents, and what counts as the result (D-141, the order of work)

- **Choice**
  1. **What is compared, and what is not.** The two forms of one document as Mirage has them: the XML MPD as fetched, and the JSON MPD that `dashjson::to_json` writes from it. One machine, one process, one thread, and the two parsers the repository has: pugixml for the XML, `json::parse` (`src/JsonRead.h`) for the JSON. It is a measurement of these two C++ parsers on these documents. It is not a measurement of a browser's `JSON.parse` against its `DOMParser`, which is the case the draft's motivation has in mind, nor of any other parser. `json::parse` was written to be correct, with no new dependency (D-079), and nothing was done to make it fast. No statement that either form parses faster in general is drawn from it.
  2. **The documents**: the well-formed `.mpd` test vectors of the pinned tag (D-141, point 2), the ones the record of `run_vectors.py` lists, each held against that record by its SHA-256 and its size (`eval/json-mpd/vectors-2026-12-22-954f311/vectors.tsv`). They are fetched to a directory outside the repository and not committed (point 4).
  3. **Sizes**, in bytes: the XML; the JSON indented, as `mirage_mpdjson to-json` writes it, and compact (`dashjson::JsonLayout::Compact`); each of the three compressed by the system's `gzip` at its default level, run by the script. The build links no zlib, and none is added for this (point 6).
  4. **Times**, six operations on each document (`tests/mpd_parse_bench.cpp`):
     - `xml_tree`: pugixml reads the XML text into its tree, with the options `dash::parse_mpd` gives it;
     - `json_tree`: `json::parse` reads the compact JSON text into its tree, as `dashjson::to_xml` calls it;
     - `xml_model`: `dash::parse_mpd` on the XML text, to Mirage's model;
     - `json_model_convention` and `json_model_table`: `dashjson::to_xml` on the compact JSON text, then `dash::parse_mpd` on what it wrote; the first by the naming convention, as `mirage_dashcheck` and `mirage_crosscheck` read a JSON MPD, the second by the table of the MPD schema, as `mirage_mpdjson check` does (`docs/JSON_MPD.md`, "Two models");
     - `xml_to_json`: `dashjson::to_json` on the XML text, compact.
     What is timed is the making of the result: the results of a batch are destroyed after the clock is read, before the next batch. What an operation makes and drops on its way (the pugixml document inside `dash::parse_mpd`, the JSON tree and the XML text inside the two `json_model` operations) is inside the timed region. The thread asks macOS for the user-interactive quality-of-service class; no core is chosen.
  5. **How often** (`tests/ParseBench.h`; the values are `RULE` in `eval/json-mpd/run_parse.py`): the operation is repeated in batches, timed with one reading of `std::chrono::steady_clock` before a batch and one after, nothing subtracted. A batch starts at one repetition and is doubled until it takes 50 microseconds. Three batches are then run and not counted. Batches are counted until there are 30 of them and they took 0.1 s together. The operations are timed one after the other for a vector, the vectors in the order of their paths, all in one process that read every vector before the first timing.
  6. **Statistics.** For a vector and an operation: the minimum and the median, over the counted batches, of a batch's time per repetition, and how many repetitions were counted. Over the vectors: the totals of bytes per form; and the distribution (minimum, quartiles, maximum) of each vector's JSON-to-XML ratio: of size, the indented and the compact JSON against the XML, plain and compressed; of time, `json_tree` against `xml_tree` and each `json_model` operation against `xml_model`. The same for four classes of the XML's size: under 4 KiB, 4 KiB to under 64 KiB, 64 KiB to under 1 MiB, 1 MiB and over.
  7. **What counts as the result**: the distributions over the vectors, by size class, of the ratio of the two operations' minima, from a definitive run. The ratio of their medians stands beside it as the check of how disturbed the run was. The ratio of the totals is given and is not the result: one vector holds most of the bytes (`vectors.tsv` of the pilot).
  8. **The committed run is a pilot, and not the result** (`eval/json-mpd/parse-2026-12-22-b362cfd/`). It was made to try the method, on a machine that was not quiet: other background work of the same project was running that night, and the machine ran on its battery (`environment.txt`). A definitive run is made after the owner has confirmed this choice, with nothing else running, with `--kind definitive`, twice, and with the difference between the two runs stated.
  9. The script stops unless the model `dash::parse_mpd` reads from the JSON MPD is the one it reads from the XML MPD, but for the nine vectors and the `segment_alignment` fields the record of `run_vectors.py` lists.
- **Open, for the owner**: which of the two `json_model` operations is reported as Mirage's path for a JSON MPD (both are measured; it follows the open question of `docs/JSON_MPD.md` on which model the two checking tools convert with); whether the destruction of the result belongs in the timed region; the quality-of-service class; the bounds of the size classes; the values of the rule; whether the definitive run needs mains power.
- **Alternatives**
  - A process for each operation, or for each operation and vector, so that no operation runs in a heap another has used. Every sample would then hold the start of a process and a cold cache, which for the small vectors is far more than what is measured. No measurement of this branch repeats a timed operation, and it has no built benchmark mode to follow: `docs/VMAF_GAP_REPORT.md` has the VMAF work order's benchmarks (§6) as not implemented; `eval/baseline/` timed whole runs of the player once each with `/usr/bin/time -l`, and `eval/run_all/` records the load averages and the power log of its runs, which this record follows for the load averages.
  - Whole runs of `mirage_mpdjson` timed from outside: the same objection, and it would add reading and writing files.
  - Single repetitions timed, without batches: the clock's step is too coarse for the smallest vectors (`environment.txt` of the pilot has the step and `vectors.tsv` the times).
  - The destruction of the result inside the timed region; the indented JSON timed too; the mean in place of the minimum and the median; the ratio of totals as the result.
  - Other parsers beside the two: libxml2, or a JSON library written for speed. Each would be a new dependency of the build (D-141, point 6), and the comparison would be of libraries, not of what Mirage does with an MPD. They can be added as further operations if the owner wants the question widened.
  - A browser measurement, the case the draft's motivation has in mind. It needs a harness in a browser and a record of its own, and measures nothing of Mirage.
  - zlib linked into the harness for the compressed sizes: a dependency for a number the system's `gzip` gives.
- **Rationale**: the draft motivates the JSON form partly by the cost of parsing, and a literature search of 2026-12-21 found no published measurement of JSON against XML parsing for MPDs (the search was made in the session that ordered this work; no record of it is committed). What Mirage can measure honestly is narrow, and the choice keeps it narrow: its own two parsers, in the form its tools use them. One process with batches is the form in which the small vectors, which are most of the vectors (`summary.json` of the pilot, `by_size_class`), can be timed against the clock's step; the minimum is the statistic that other work on the machine can only raise and never lower, so the ratio of minima is the least disturbed, and the median beside it shows the disturbance. The distribution by size class is the result because one ratio over all would be the largest vector's.
- **Result**: `eval/json-mpd/README.md`; `eval/json-mpd/run_parse.py`, `tests/mpd_parse_bench.cpp`, `tests/ParseBench.h`, `tests/test_parse_bench.cpp`; the pilot `eval/json-mpd/parse-2026-12-22-b362cfd/`. No definitive run is made yet.
- **Who**: agent (Claude)
- **Date**: 2026-12-22
- **Status**: pending owner confirmation

### P-108 The consistency check at `a5fd920` and on inputs the record does not cover: which inputs, how many frames, and what counts, written before the runs

- **Choice**: this entry was committed before any of the runs on new inputs was made, with the pairs files it names, so that what is run and how it is judged cannot follow the results.
  - **The program** is `mirage_vmaf` built once from `a5fd920` with the `macos-headless` preset (`docs/BUILD.md`, step 3), for every run below. The runs are made from the branch's head, which differs from `a5fd920` in documents, pairs files and the check script named below, and in no source the program is built from; each record's `build.txt` gives the `git diff` that shows it.
  - **Currency**, on the record's own inputs and with its own commands (`eval/consistency/README.md`): the four pairs of bipbop 16x9 over their first 300 frames as `defaults-300/` was run, over every frame as `defaults-full/` was run, and the ladder check of `ladder-300/`. The two 300-frame runs were made at `a5fd920` itself before this entry was committed: their inputs are the record's, so nothing was chosen for them, and their outcomes are in their records whatever they are.
  - **Breadth**: four ladders that no run of `eval/consistency/` has read, all from the lists the repository's records already use (`eval/public-survey/lists/candidates.tsv`, `eval/public-ladders/candidates-2026-12-07.tsv`), of which only the multivariant playlists were fetched before this entry, to write the pairs files:
    - **Apple's advanced example in fragmented MP4**, H.264 (`h339`; `pairs/apple_adv_fmp4.txt`): the seven other video playlists against `v9`. It is the fragmented-MP4 form of the advanced example in MPEG-TS that `eval/public-ladders/` scored (`h136`), from the host of the record's own input; three of its rungs are at half the reference's frame rate.
    - **Apple's advanced example with HEVC in fragmented MP4** (`h029`; `pairs/apple_adv_hevc.txt`): the four HEVC playlists at 60 fps below `v18`, against `v18`. Another decoder, and playlists whose CODECS name the Main 10 profile; the rungs at half the frame rate are left to the H.264 ladder, where that case is covered.
    - **Elephants Dream in MPEG-TS** on JW Player's test host (`h024`; `pairs/elephants_dream_v4.txt`): the three lower playlists against the top one. MPEG-TS from another source than Apple's, at 24 fps, and a ladder `eval/public-ladders/` scored.
    - **Tears of Steel in fragmented MP4** among Shaka Player's demo assets (`h065`; `pairs/tears_of_steel_fmp4.txt`): the six lower playlists against the top one, 2592x1080. Fragmented MP4 from another packager than Apple's, at sizes that are not 16:9.
    - In each ladder the reference is the playlist of the entry with the highest BANDWIDTH, as ladder mode takes it (D-029); among the HEVC playlists, the highest of those.
  - **Frames, fixed here**: the first 300 frame pairs of every pair above (`--frames 300`), and every frame of three pairs (`pairs/apple_adv_fmp4_full.txt`, `pairs/elephants_dream_v4_full.txt`): `v6` against `v9` and `v4` against `v9` of the H.264 ladder, the largest rung at the reference's frame rate that is not of its size and the largest at half its rate, and the second rung of Elephants Dream against its top one. No other length is run, and no pair is added or left out after a result.
  - **Ladder mode**, first 300 frames, on three ladders: bipbop 16x9 (the record's), Elephants Dream, and Apple's advanced example in fragmented MP4. `ladder_check.py` is run as it is, with its criterion as it is; and each pair of the ladder report is set against FFmpeg's libvmaf log of the 300-frame delta run of the same pair, over the pairs both scored, the same pair being the same reference and distorted frames by their positions in the inputs, as the delta tool has it (P-047).
  - **What counts**, for every pair: the delta tool's own verdict with its defaults (D-019's threshold 0.01, the same pairs at the same timestamps, bicubic, `vmaf_v0.6.1`), the pairs both sides scored and those only one side scored, the largest |delta|, and how many of the scores both sides have are equal when Mirage's is written with the six decimals of FFmpeg's log. A pair that fails is recorded with its frames and its differences. No threshold, scaler, model or script criterion is changed to make a pair pass, and no C++ source is changed.
  - **What is expected of the script, stated before the runs.** `run_delta.sh --frames N` stops each of FFmpeg's inputs after N frames (`trim`), and `mirage_vmaf --frames N` stops after N pairs. For a rung at half the reference's frame rate, N frames of the reference end where half of the rung's N frames are still to come, and FFmpeg's framesync repeats the reference's last frame for them (`eval/consistency/README.md`, "Pairing by timestamp"). So for `v4`, `v3` and `v2` at 300 frames the tool is expected to report a pairing mismatch that is the script's and not the scorer's; over every frame, `a04_half_rate` of `align-cases-d028/` shows what the two rules do at the end of such a pair. The runs are made and recorded as they come out, and the expectation is not a result. Likewise ladder mode measures both inputs from a common origin since D-133 (a) and an explicit pair measures each from its own start (P-099), so where a rung's video starts at another timestamp than the reference's, the ladder's pairs are not those of the pair scored on its own, nor FFmpeg's.
  - **One script is changed**: `ladder_check.py` gets `--ladder-jobs N`, which gives the ladder run `--jobs N`. Without it `mirage_vmaf --ladder` scores as many pairs at a time as the machine has physical cores less one, which for the seven pairs of the fragmented-MP4 ladder is more than the six scoring processes these runs keep to. A run that does not give the option has the command it always had; the bipbop ladder check is run again after the change, without the option, to show it.
  - **A run that this machine's network cuts short is not an observation of a stream** (P-101, P-103, P-104): it is run again, and the record says that it was and why; its files are not kept.
  - **Timings are not measurements here.** The machine is shared and not quiet. The tool's reports carry each process's wall time and the run's start and end as they always do; none of them is quoted.
  - **Committed**: the pairs files; per run its directory as the existing records have it; of a run over every frame that reproduces a committed run's scores, the reports and the checksums of every file, without the large raw outputs, as `eval/run_all/` keeps its reruns. **Not committed**: media, and the multivariant playlists fetched to write the pairs files.
- **Alternatives**: more pairs of the record's own ladder, which answers the objection to one ladder with the same ladder; ladders picked after a first look at how they score; only pairs whose two inputs have one frame rate, which would leave out what a ladder of mixed frame rates does to the comparison; a new host with material under a stated licence, which the repository's lists do not have for fragmented MP4 and which was not to be looked for; `--frames` made to cut both sides at the same time instead of the same count, a change of the delta tool's comparison that is the owner's to decide.
- **Rationale**: the objection to the record is that it is four pairs of one MPEG-TS ladder, scored by a program older than the head's sources. One run on the old inputs with the head's program answers the second part. For the first, the inputs differ from the record's in the things the comparison can be sensitive to: the container (fragmented MP4 from two packagers), the decoder (HEVC), the source and frame rate (24, 30 and 60 fps, and a mix), the sizes, and the color tags as they come. Both programs call the same libvmaf with the same model, so these runs check decoding, pairing, scaling and pixel format on those inputs, not the metric (D-005).
- **Terms**: the Apple streams are Apple's public examples, which the repository's records already read (`eval/streams.md`). The other two are served for testing by the players' own test lists (`eval/public-survey/lists/sources.tsv`); their terms were not looked up in this work, which made no request to any other host, and nothing of any stream is committed but its address, its parameters and its scores.
- **Result**: `eval/consistency/README.md`, "The check at `a5fd920` and on other inputs", and the records it names. MEASUREMENT PENDING until those records are committed.
- **Addition** (2026-12-23, after the runs): the records are committed, and `eval/consistency/README.md`, "The check at `a5fd920` and on other inputs", states what they show; the Result's MEASUREMENT PENDING holds only for what follows as not run.
  - **Made as written**: the record's four pairs over 300 frames and over every frame; its ladder check, before and after the script's change; the 300-frame runs of all 20 pairs of the four ladders; ladder mode on Elephants Dream and on Apple's advanced example in fragmented MP4; every frame of the one pair of Elephants Dream.
  - **Not made**: every frame of `v6` and `v4` of Apple's advanced example in fragmented MP4. The run was started, this machine lost its network while it ran, and the agent stopped it. By this entry it was to be run again; it was not, because the machine had gone on battery power by then and the session that started the agent had told it to start no other long run. Its files are not kept (`eval/consistency/breadth-full-a5fd920/apple-adv-fmp4-not-run.txt`). MEASUREMENT PENDING.
  - **The outcomes**, each from its record's `checks.txt`: on the record's own inputs every frame pairs and every score is FFmpeg's at six decimals, 300 of 300 and 53946 of 53946 in each of the four pairs, and each full-length report is byte for byte the one the program of `3ef0a5d` wrote. Of the 20 new pairs over 300 frames, 17 pass with 300 of 300 scores equal, and the three at half the reference's frame rate fail as this entry expected of the script, 150 pairs in common and 149 of them equal. `ladder_check.py` fails every ladder, bipbop included, on the `alignment` its criterion compares, which D-133 (a) made different; where a rung's video starts at the reference's timestamp the ladder's frames are those of the pair alone and its scores FFmpeg's, 300 of 300, and on the three 30 fps rungs of Apple's example ladder mode and FFmpeg have no pair in common. Over every frame, the pair of Elephants Dream fails: FFmpeg pairs 592 of its 15552 distorted frames with the reference frame before, where that rung's timestamp is 0.000333 to 0.000667 s behind the reference's, and Mirage does not; of the 14960 pairs both scored, 14503 are equal and 456 are over 0.01, all next to those frames.
  - **What was decided on the way, beyond this entry's text**: of the full-length run on bipbop none of the four raw outputs of a pair is kept, since `mirage_vmaf`'s reports are byte for byte the committed ones and FFmpeg's metrics are all in the committed logs; this entry had named only the large ones. The second run of the bipbop ladder check, of 300 frames, was made after the machine had gone on battery power. Two segments of one input in the full-length run on bipbop, and one connection each in two 300-frame runs (Tears of Steel's `stream_5`, and the second run of the bipbop ladder check), were opened again after a failed read and then answered, with every frame scored; those runs count (P-104).
  - **Left as they are**: every threshold, the pair list, the criteria of both scripts and every C++ source.
- **Who**: agent (Claude), under the owner's words of 2026-12-23 ("put your best effort on it and make decisions by yourself"); to be confirmed by the owner
- **Date**: 2026-12-23
- **Status**: pending owner confirmation

### P-109 Which pairing shows the same pictures, on the two inputs where Mirage and FFmpeg, or ladder mode and a pair alone, pair other frames: a probe outside the record's scripts

- **Choice**
  - **What is asked.** `breadth-full-a5fd920/` and `breadth-ladder-300-a5fd920/` (P-108) left open which pairing is of the same pictures: Mirage's or FFmpeg's default on 592 frames of one pair of Elephants Dream, and ladder mode's or the pair's own on the 30 fps rungs of Apple's advanced example. The probe answers from the pictures, not from VMAF scores, which is what the two pairings disagree in.
  - **Elephants Dream.** (i) FFmpeg's `psnr` filter over copies of the two playlists' video, each frame given a timestamp from its position alone, the distorted frame scaled as the scoring graph scales it: the luma MSE against the reference frame of the same position, the one before and the one after. The closer picture is the lower MSE. (ii) One of the frames in question written out with its two candidate reference frames and looked at. (iii) FFmpeg's scoring graph as `run_delta.sh` writes it, with one option added to the libvmaf filter, `ts_sync_mode=nearest`, over the first 1000 frames beside the same graph without it, and over every frame; its scores set against those of Mirage's committed full-length report by position, at FFmpeg's six decimals.
  - **Apple's advanced example.** The first frames of the reference and of one 30 fps rung written out and the frame counter in the pictures read.
  - **What it changes.** Nothing: no C++ source, no script of `eval/consistency/`, no threshold, no pair list, no earlier record's verdict. `mirage_vmaf` is not run. The probe's commands are in its record, not in `run_delta.sh`.
  - **What counts.** A run whose log has a failed read is not used. The media is not kept, nor the pictures written out.
  - **Not written before the runs.** Unlike P-108, this entry was written after the probe: it was made in one evening on the owner's request, and what was run is what is recorded, each command in the record. What would have counted against Mirage's pairing is plain from the method: a lower MSE against the frame before on the frames in question.
- **Result** (`eval/consistency/pairing-probe-2026-12-25/`, its `README.md` and `checks.txt`): on all 240 of the 592 frames that lie in the copied part of the stream, the distorted picture is closest to the reference frame of its own position, Mirage's pairing, with a median luma MSE of 18.13 against 493.80 for the frame before; the frame looked at shows the same. With `ts_sync_mode=nearest`, FFmpeg's scores are Mirage's on all 999 frames compared of the first 1000, and on all 15552 of the whole pair, with the pooled mean and minimum of Mirage's report. On Apple's advanced example the 30 fps rung's frame k shows the counter 2k, the picture of the reference's frame 2k, which a pair alone and FFmpeg pair it with; ladder mode pairs it with frame 2k + 1 (D-133 (a), D-134).
- **Left to the owner**: whether `run_delta.sh` gets an option for FFmpeg's sync mode, so that the comparison of such a pair can be made by the record's own tool; how the consistency statement is worded; whether D-134 is looked at again in view of Apple's own example.
- **Known limits**: one pair, and four frames of one rung; 240 of 592 frames compared by their pictures, since the host served the copy too slowly and the copying was stopped; each run made once; the frame was looked at by the agent. Why the two rungs' timestamps differ is not found.
- **Who**: agent (Claude). The owner asked on 2026-12-25, in Chinese, that the cause of the disagreement be found out, and said the same evening, in Chinese, that the agent should decide itself how to run that night; to be confirmed by the owner
- **Date**: 2026-12-25
- **Status**: confirmed by the owner on 2026-12-26, in the words below
- **Owner's words**, translated by the agent: "Go with the recommendations, then", on 2026-12-26, in answer to the agent's report of that day, which listed the confirmation of P-109, P-110 and D-144 among the items waiting for her and stated no recommendation of its own beside it. The agent took the words as confirming this entry. The owner had not read the record when she answered and may reverse it.

### P-110 Every frame of the two pairs of Apple's advanced example, read from copies on this machine: written before the run

- **Choice**: this entry is committed before the run it describes, with the pairs file and the script it names.
  - **What is run.** The run that P-108 fixed and left pending: every frame of `v6` against `v9` and of `v4` against `v9` of Apple's advanced example in fragmented MP4, with `eval/consistency/run_delta.sh` as it is, its defaults as they are, and the `mirage_vmaf` of `eval/consistency/breadth-full-a5fd920/build.txt` (built from `a5fd920`).
  - **What differs from P-108's run.** The two programs do not read the stream from its host. The three playlists and the three media files they name are fetched once, with transfers that resume where they stop, and served on this machine by `eval/consistency/range_server.py` (new; it answers the byte ranges the playlists ask for, listens on 127.0.0.1 alone and reads only the directory it is given). The pairs file is `eval/consistency/pairs/apple_adv_fmp4_full_local.txt`, the two pairs of `apple_adv_fmp4_full.txt` with this machine's address. Both programs read the copies through the same HLS demuxer and the same commands as before; the address and the protocol (http from this machine, not https from the host) are all that changes for them.
  - **That the copies are the host's files** is checked, and the record has the check: each media file's size is the Content-Length the host states, and the host's ETag of each has the form of a multipart upload's (an MD5 of the parts' MD5s, a dash, the number of parts), which is recomputed from the copy with parts of 16 MiB and must be the host's. The playlists are kept as fetched and their SHA-256 recorded. If the ETags cannot be reproduced the record says so and states the sizes alone.
  - **Why.** The run was started three times against the host and cut short each time: on 2026-12-23 the machine lost its network (P-108's Addition), and twice on 2026-12-25 reads of the media files timed out or were reset part of the way through. A run takes more than half an hour of unbroken reads of about 0.6 GB per input, and `mirage_vmaf` stops with an error when the demuxer goes on without part of a file, as it is meant to. The two attempts of 2026-12-25 are not measurements (P-101, P-104, P-108); the record of this run says what each logged, and their files are not kept.
  - **What counts**: as P-108 has it, unchanged: the delta tool's verdict with its defaults (D-019's threshold 0.01, bicubic, `vmaf_v0.6.1`), the pairs both sides scored and those only one side scored, the largest |delta|, and how many scores are equal at the six decimals of FFmpeg's log. The run is used only if neither program logs a failed read and each decodes every frame of its inputs (36000 of `v9` and of `v6`, 18000 of `v4`, as the playlists' durations and frame rates give them); otherwise it is not a measurement and the record says so. Whatever the pairs show is recorded, pass or fail; nothing is changed to make a pair pass.
  - **What is not expected, stated before the run.** Over their first 300 frames `v6` passed and `v4` failed in the way P-108 expected of `--frames` (`breadth-300-a5fd920/`). This run has no `--frames`. P-109 found that a pair alone and FFmpeg pair frame k of a 30 fps rung with the reference's frame 2k; if that holds for every frame, both sides score 18000 pairs of `v4` and the same ones. Nothing else is predicted.
  - **What it is and is not.** It compares the two programs on the stream's bytes. It is not an observation of the host's delivery, and no timing of it is quoted.
  - **Committed**: the pairs file, the script and its tests, and the run's record as `breadth-full-a5fd920/` has one, in `eval/consistency/breadth-full-local-a5fd920/`. **Not committed**: the copies.
- **Alternatives**: starting the run against the host again until one attempt gets through, which three attempts did not, and which leaves the result to the evening's network; giving the two programs options to reconnect, which changes the commands the comparison is defined by and, for `mirage_vmaf`, would be a change to how it reads; local file paths in the pairs file, which the delta tool refuses to leave in a record and which would read the playlists through another protocol than every other run; leaving the pairs unmeasured.
- **Rationale**: what the comparison asks is whether the two programs give the same scores for the same bytes. The host is not part of that question, and the bytes can be shown to be the host's.
- **Terms**: Apple's public examples, which the repository's records already read (`eval/streams.md`); nothing of the stream is committed but its address, its parameters and its scores.
- **Result**: MEASUREMENT PENDING until the record is committed.
- **Addition** (2026-12-25, after the run): the record is committed (`eval/consistency/breadth-full-local-a5fd920/`), and `eval/consistency/README.md`, "The pairing probe and the two full-length pairs of Apple's advanced example", states what it shows; the Result's MEASUREMENT PENDING no longer holds.
  - **Made as written**, once, from a clean working tree at `fb36cea`: both programs read every frame, 36000 of `v9` and of `v6` and 18000 of `v4`, with no failed read.
  - **Not as written: the part size.** Parts of 16 MiB do not reproduce the host's ETags. Parts of 17179870 bytes do, for all three files; that size was found by trying sizes on the smallest file and was then applied to the other two (`copies.txt`, checks 3 and 4). The sizes are the host's, and the playlists fetched again after the run are byte for byte the copies.
  - **One change to the script after this entry and before the run**: `range_server.py` ignores a reader that drops a connection it has kept alive, which a trial with FFmpeg had shown to log a traceback (`fb36cea`).
  - **The outcome** (`checks.txt`): `v6_vs_v9` passes, 36000 of 36000 scores equal at six decimals. `v4_vs_v9` fails by the tool's verdict: both sides score the same 18000 pairs, frame k of the rung with frame 2k of the reference, as this entry said they would if P-109's finding held; FFmpeg scores one pair more, the reference's last frame with the rung's last frame a second time, which this entry did not foresee; 17999 of the 18000 scores are equal, and the last differs by 5.750931, because in FFmpeg's log the added frame follows it and lowers its motion2.
  - **Left as they are**: every threshold, the pair list, the delta tool's criteria and every C++ source. The pair that fails is recorded as failing.
- **Who**: agent (Claude), under the owner's words of 2026-12-25, in Chinese, that the agent should decide itself how to run that night; to be confirmed by the owner
- **Date**: 2026-12-25
- **Status**: confirmed by the owner on 2026-12-26, in the words below
- **Owner's words**, translated by the agent: "Go with the recommendations, then", on 2026-12-26, in answer to the agent's report of that day, which listed the confirmation of P-109, P-110 and D-144 among the items waiting for her and stated no recommendation of its own beside it. The agent took the words as confirming this entry. The owner had not read the record when she answered and may reverse it.
