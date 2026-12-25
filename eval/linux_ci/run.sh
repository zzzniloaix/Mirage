#!/bin/sh
# The hosted Linux build (docs/DECISIONS.md D-143), one phase at a time: the
# image of docker/Dockerfile, the unit tests in it, one rerun of committed
# measurements with eval/run_all.sh, and the environment. Each phase writes
# its output into <dir>, which .github/workflows/linux-build.yml uploads as
# one artifact and eval/linux_ci/collect.sh turns into a record
# (eval/linux_ci/README.md). It was written on a machine without a container
# runtime; its first run is that of 2026-12-25 (the same file).
#
# usage: eval/linux_ci/run.sh image <dir>
#        eval/linux_ci/run.sh tests <dir>
#        eval/linux_ci/run.sh rerun <dir> [eval/run_all.sh options]
#        eval/linux_ci/run.sh environment <dir>
#
#   image        docker build -f docker/Dockerfile, as docker/README.md gives
#                it: <dir>/build.log. The image configures and builds the
#                linux-release preset from the commit checked out in this
#                clone, not from its working tree.
#   tests        mirage_tests '~[audio]' in the image with the 900 s limit of
#                docs/BUILD.md, step 4: <dir>/tests.txt
#   rerun        eval/run_all.sh in the image, into <dir>/rerun/, its console
#                output in <dir>/rerun.log. Without options: the three
#                300-frame steps that read Apple's CDN, the command of
#                eval/run_all/2026-10-29-d055/. For that default rerun the
#                phase's exit status is eval/linux_ci/rerun_verdict.py's
#                (<dir>/rerun_verdict.txt; D-145), and run.txt keeps
#                eval/run_all.sh's own as rerun_exit.
#   environment  <dir>/environment.txt: the host, then the image's system,
#                compilers, FFmpeg, libvmaf, x264 and the built programs;
#                <dir>/packages.txt: the image's Debian packages
#
# <dir>/run.txt gets the commit, the runner and each phase's exit status.
# LINUX_CI_RUNNER names the runner in it (default: local-<machine>), and
# LINUX_CI_IMAGE the image's tag (default: mirage-eval).
#
# Needs docker and git, and the network. Exit status: the phase's own; 2 for
# bad arguments or a phase that could not start.

set -u

IMAGE=${LINUX_CI_IMAGE:-mirage-eval}
TESTS_LIMIT=900   # seconds, docs/BUILD.md step 4
DEFAULT_RERUN="--only defaults-300,pooling-defaults-300,ladder-300 --jobs 4"

usage() {
    sed -n '10,13p' "$0" | sed 's/^# //' >&2
    exit 2
}

# show <command line>: the command, then its output, as the environment
# captures of eval/ are written.
show() {
    printf '$ %s\n' "$*"
    sh -c "$*" 2>&1 || printf '(exit status %s)\n' "$?"
    printf '\n'
}

# ── Inside the image: `docker run --entrypoint sh <image> eval/linux_ci/run.sh inside`

inside() {
    echo "# The image, from inside it: docker run --rm --entrypoint sh $IMAGE eval/linux_ci/run.sh inside"
    echo
    show 'cat /etc/os-release'
    show 'uname -srvm'
    show 'grep -m 1 "model name" /proc/cpuinfo; nproc'
    show 'ldd --version | head -n 1'
    show 'cc --version | head -n 1'
    show 'c++ --version | head -n 1'
    show 'ld --version | head -n 1'
    show 'cmake --version | head -n 1'
    show 'ninja --version'
    show 'meson --version'
    show 'pkg-config --version'
    show 'nasm --version'
    show 'python3 --version'
    show 'git --version'
    show 'for p in ffmpeg ffprobe vmaf x264; do command -v "$p"; done'
    show 'ffmpeg -hide_banner -version'
    show 'ffmpeg -hide_banner -filters | grep -w libvmaf'
    show 'ffmpeg -hide_banner -encoders | grep -E "libx264|libx265|libvpx|libaom|libsvtav1|librav1e"'
    show 'pkg-config --modversion libavformat libavcodec libavutil libswresample libswscale libavfilter libvmaf x264'
    show 'pkg-config --variable=prefix libvmaf'
    show 'vmaf --version'
    show 'ls /usr/local/share/libvmaf/model | wc -l'
    show 'x264 --version'
    echo "# How docker/Dockerfile at this commit configures x264, libvmaf and FFmpeg; <dir>/build.log"
    echo "# has the commands as they ran."
    echo
    show 'grep -n -A 2 -E "^ && (\./configure|meson setup)" docker/Dockerfile'
    show 'git rev-parse HEAD'
    show 'git status --porcelain'
    show 'grep -E "^(CMAKE_GENERATOR|CMAKE_BUILD_TYPE|CMAKE_C_COMPILER|CMAKE_CXX_COMPILER|CMAKE_CXX_FLAGS|CMAKE_CXX_FLAGS_RELEASE|MIRAGE_HEADLESS|MIRAGE_LIBVMAF_PACKAGE)[:=]" build/linux-release/CMakeCache.txt'
    show 'for d in build/linux-release/_deps/*-src; do printf "%s %s\n" "$(git -C "$d" rev-parse HEAD)" "$d"; done'
    show 'sha256sum build/linux-release/mirage_vmaf build/linux-release/mirage_hlscheck build/linux-release/mirage_dashcheck build/linux-release/mirage_crosscheck build/linux-release/mirage_tests'
    show 'ldd build/linux-release/mirage_vmaf'
    show 'build/linux-release/mirage_vmaf --help | head -n 1'
}

[ $# -ge 1 ] || usage
phase=$1
case "$phase" in
inside)
    inside
    exit 0
    ;;
image|tests|rerun|environment)
    ;;
*)
    usage
    ;;
esac
[ $# -ge 2 ] || usage
dir=$2
shift 2

repo=$(cd "$(dirname "$0")/../.." && pwd) || exit 2
mkdir -p "$dir" || exit 2
dir=$(cd "$dir" && pwd) || exit 2
run_txt=$dir/run.txt

# note <key> <value>: one line of <dir>/run.txt.
note() {
    printf '%s: %s\n' "$1" "$2" >> "$run_txt"
}

have_image() {
    docker image inspect "$IMAGE" > /dev/null 2>&1
}

case "$phase" in
image)
    [ $# -eq 0 ] || usage
    : > "$run_txt" || exit 2
    echo "# The hosted Linux build (eval/linux_ci/README.md): what ran, and each phase's exit status." >> "$run_txt"
    note date_utc "$(date -u +%Y-%m-%dT%H:%M:%SZ)"
    note runner "${LINUX_CI_RUNNER:-local-$(uname -m)}"
    note machine "$(uname -m)"
    note commit "$(git -C "$repo" rev-parse HEAD)"
    if [ -z "$(git -C "$repo" status --porcelain)" ]; then
        note working_tree "clean"
    else
        note working_tree "NOT CLEAN (the image is built from the commit, not from the working tree)"
    fi
    # Set on GitHub's runners: which run this is.
    [ -z "${GITHUB_REPOSITORY:-}" ] || note repository "$GITHUB_REPOSITORY"
    [ -z "${GITHUB_REF:-}" ] || note ref "$GITHUB_REF"
    [ -z "${GITHUB_EVENT_NAME:-}" ] || note event "$GITHUB_EVENT_NAME"
    [ -z "${GITHUB_RUN_ID:-}" ] || note workflow_run "$GITHUB_RUN_ID attempt ${GITHUB_RUN_ATTEMPT:-1}"
    note image_command "docker build --progress=plain -f docker/Dockerfile -t $IMAGE <clone>"
    echo "$ docker build --progress=plain -f docker/Dockerfile -t $IMAGE <clone>   (output: build.log)"
    docker build --progress=plain -f "$repo/docker/Dockerfile" -t "$IMAGE" "$repo" > "$dir/build.log" 2>&1
    status=$?
    note image_exit "$status"
    tail -n 40 "$dir/build.log"
    echo "docker build: exit status $status"
    exit "$status"
    ;;
tests)
    [ $# -eq 0 ] || usage
    have_image || { echo "run.sh: no image $IMAGE; run the image phase first" >&2; exit 2; }
    # --init: with perl, and after its exec mirage_tests, as the container's
    # process 1, the kernel would not deliver the alarm's signal to it.
    note tests_command "docker run --rm --init --entrypoint perl $IMAGE -e 'alarm $TESTS_LIMIT; exec @ARGV' build/linux-release/mirage_tests '~[audio]'"
    echo "$ docker run --rm --init --entrypoint perl $IMAGE -e 'alarm $TESTS_LIMIT; exec @ARGV' build/linux-release/mirage_tests '~[audio]'   (output: tests.txt)"
    docker run --rm --init --entrypoint perl "$IMAGE" -e "alarm $TESTS_LIMIT; exec @ARGV" \
        build/linux-release/mirage_tests '~[audio]' > "$dir/tests.txt" 2>&1
    status=$?
    note tests_exit "$status"
    tail -n 30 "$dir/tests.txt"
    echo "mirage_tests: exit status $status (142: stopped by the $TESTS_LIMIT s limit)"
    exit "$status"
    ;;
rerun)
    have_image || { echo "run.sh: no image $IMAGE; run the image phase first" >&2; exit 2; }
    # shellcheck disable=SC2086  # the default options are words
    [ $# -gt 0 ] || set -- $DEFAULT_RERUN
    out=$dir/rerun
    if [ -e "$out" ] && [ -n "$(ls -A "$out" 2>/dev/null)" ]; then
        echo "run.sh: $out exists and is not empty; eval/run_all.sh needs a new or empty directory" >&2
        exit 2
    fi
    mkdir -p "$out" || exit 2
    note rerun_command "docker run --rm -v <dir>/rerun:/out $IMAGE /out $*"
    echo "$ docker run --rm -v <dir>/rerun:/out $IMAGE /out $*   (output: rerun.log, rerun/)"
    docker run --rm -v "$out:/out" "$IMAGE" /out "$@" > "$dir/rerun.log" 2>&1
    status=$?
    note rerun_exit "$status"
    # The container wrote as root: let the host's user read and remove it.
    docker run --rm -v "$out:/out" --entrypoint chmod "$IMAGE" -R a+rwX /out
    tail -n 30 "$dir/rerun.log"
    [ ! -f "$out/rerun_check.md" ] || sed -n '1,40p' "$out/rerun_check.md"
    echo "eval/run_all.sh: exit status $status (0: everything compared is as committed; 1: a step failed or something differs)"
    # The default rerun has a verdict of its own (D-145): the committed outputs
    # are macOS's, so "something differs" is what another machine gives and is
    # not by itself a failure. Other reruns keep eval/run_all.sh's status.
    if [ "$*" = "$DEFAULT_RERUN" ] && [ "$status" -le 1 ]; then
        docker run --rm -v "$out:/out:ro" --entrypoint python3 "$IMAGE" \
            -I -B eval/linux_ci/rerun_verdict.py /out > "$dir/rerun_verdict.txt" 2>&1
        verdict=$?
        cat "$dir/rerun_verdict.txt"
        if [ -n "${GITHUB_STEP_SUMMARY:-}" ]; then
            { echo '```'; cat "$dir/rerun_verdict.txt"; echo '```'; } >> "$GITHUB_STEP_SUMMARY"
        fi
        case $verdict in
            0) note rerun_verdict "PASS (eval/linux_ci/rerun_verdict.py; rerun_verdict.txt)" ;;
            1) note rerun_verdict "FAIL (eval/linux_ci/rerun_verdict.py; rerun_verdict.txt)" ;;
            *) note rerun_verdict "none: rerun_verdict.py exited $verdict (rerun_verdict.txt)" ;;
        esac
        echo "rerun: the phase's exit status is the verdict's, $verdict"
        exit "$verdict"
    fi
    exit "$status"
    ;;
environment)
    [ $# -eq 0 ] || usage
    {
        echo "# Environment of a hosted Linux build (eval/linux_ci/run.sh environment): the host,"
        echo "# then the image. Each command, then its output."
        echo
        show 'date -u +%Y-%m-%dT%H:%M:%SZ'
        show 'uname -srvm'
        show 'cat /etc/os-release'
        # GitHub's runner image, where these are set.
        show 'printf "ImageOS=%s\nImageVersion=%s\nRUNNER_OS=%s\nRUNNER_ARCH=%s\nRUNNER_ENVIRONMENT=%s\n" "${ImageOS:-}" "${ImageVersion:-}" "${RUNNER_OS:-}" "${RUNNER_ARCH:-}" "${RUNNER_ENVIRONMENT:-}"'
        show 'lscpu'
        show 'nproc'
        show 'grep MemTotal /proc/meminfo'
        show 'docker version'
        show "docker image inspect --format '{{.Id}} {{.Os}}/{{.Architecture}} {{.Created}}' $IMAGE"
    } > "$dir/environment.txt"
    status=0
    if have_image; then
        docker run --rm --entrypoint sh "$IMAGE" eval/linux_ci/run.sh inside >> "$dir/environment.txt" 2>&1 || status=$?
        docker run --rm --entrypoint cat "$IMAGE" /usr/local/share/mirage-image/packages.txt \
            > "$dir/packages.txt" 2>&1 || status=$?
    else
        echo "# No image $IMAGE: it was not built, so nothing from inside it." >> "$dir/environment.txt"
    fi
    [ -f "$run_txt" ] && note environment_exit "$status"
    cat "$dir/environment.txt"
    [ ! -f "$run_txt" ] || cat "$run_txt"
    exit "$status"
    ;;
*)
    usage
    ;;
esac
