#!/bin/sh
# Turns one downloaded artifact of the hosted Linux build into a record
# directory, eval/linux_ci/<date>-<runner>/, ready to be read and committed
# (eval/linux_ci/README.md; docs/DECISIONS.md D-143). First used for the two
# records of the run of 2026-12-25.
#
# usage: eval/linux_ci/collect.sh [--reviewed] <artifact_dir> [<name>]
#
#   <artifact_dir>  the artifact, unpacked: the directory with run.txt that
#                   eval/linux_ci/run.sh wrote on the runner
#   <name>          the record's directory name (default: the date and the
#                   runner of run.txt, <YYYY-MM-DD>-<runner>)
#   --reviewed      write the record although the check below lists strings:
#                   they were read and name nothing local
#
# What it does, in a temporary directory, before anything reaches the
# repository:
#   1. copies the artifact;
#   2. leaves out the files that are not text, the logs that
#      eval/consistency/ compresses (*.xz) aside: the programs eval/run_all.sh
#      keeps under builds/, and the clips it encodes;
#   3. replaces, in every text file, the runner's directories and this
#      machine's (the home directory, the artifact's and the repository's
#      paths) with placeholders;
#   4. searches every text file, and every *.xz log where xz is installed,
#      for what is left of a home directory's path or an e-mail address, and
#      stops if it finds one;
#   5. writes collect.txt (what it left out and replaced) and SHA256SUMS.
# Then it moves the directory into eval/linux_ci/. It never overwrites a
# record, commits nothing, and changes no other file.
#
# Exit status: 0 the record is written; 1 the check found something, or the
# record exists; 2 bad arguments or a step failed.

set -u

usage() {
    echo "usage: $0 [--reviewed] <artifact_dir> [<name>]" >&2
    exit 2
}

reviewed=no
if [ "${1:-}" = --reviewed ]; then
    reviewed=yes
    shift
fi
[ $# -ge 1 ] && [ $# -le 2 ] || usage
[ -d "$1" ] || { echo "collect.sh: $1 is not a directory" >&2; exit 2; }
artifact=$(cd "$1" && pwd) || exit 2
here=$(cd "$(dirname "$0")" && pwd) || exit 2
repo=$(cd "$here/../.." && pwd) || exit 2
[ -f "$artifact/run.txt" ] || {
    echo "collect.sh: $1 has no run.txt: not an artifact of eval/linux_ci/run.sh" >&2
    exit 2
}

# field <key>: the value of a "key: value" line of run.txt.
field() {
    sed -n "s/^$1: //p" "$artifact/run.txt" | head -n 1
}

date_utc=$(field date_utc)
runner=$(field runner)
name=${2:-${date_utc%%T*}-$runner}
case "$name" in
""|-*|.*|*[!A-Za-z0-9._-]*)
    echo "collect.sh: '$name' is not a usable directory name (letters, digits, '.', '_', '-');" \
         "run.txt gives date_utc '$date_utc' and runner '$runner'" >&2
    exit 2
    ;;
esac
dest=$here/$name
if [ -e "$dest" ]; then
    echo "collect.sh: $dest exists; a record is not overwritten. Give another name." >&2
    exit 1
fi

if command -v sha256sum > /dev/null 2>&1; then
    sum="sha256sum"
elif command -v shasum > /dev/null 2>&1; then
    sum="shasum -a 256"
else
    echo "collect.sh: neither sha256sum nor shasum is installed" >&2
    exit 2
fi

stage=$(mktemp -d "${TMPDIR:-/tmp}/linux_ci_collect.XXXXXX") || exit 2
trap 'rm -rf "$stage"' EXIT
record=$stage/record
mkdir "$record" && cp -R "$artifact/." "$record/" || exit 2
chmod -R u+rwX "$record" || exit 2

# is_text <file>: an empty file, or one grep takes for text.
is_text() {
    [ ! -s "$1" ] || LC_ALL=C grep -Iq '' "$1"
}

# sed_literal <string>: the string as a sed pattern that matches it, '#' the delimiter.
sed_literal() {
    printf '%s' "$1" | sed 's/[][\\.*^$#]/\\&/g'
}

# 2. Files that are not text, the compressed logs aside.
find "$record" -type f ! -name '*.xz' | LC_ALL=C sort > "$stage/files"
: > "$stage/left_out"
: > "$stage/text"
while IFS= read -r f; do
    if is_text "$f"; then
        echo "$f" >> "$stage/text"
    else
        echo "${f#"$record"/}" >> "$stage/left_out"
        rm -f "$f" || exit 2
    fi
done < "$stage/files"
find "$record" -depth -type d -empty -exec rmdir {} \; 2>/dev/null

# 3. Local directories, longest first. The runner's are those of GitHub's
# hosted Linux runners; this machine's are whatever they are here.
set -- -e 's#/home/runner/work/_temp#<runner_temp>#g' \
       -e 's#/home/runner/work/[A-Za-z0-9._-]*/[A-Za-z0-9._-]*#<workspace>#g' \
       -e 's#/home/runner#<runner_home>#g'
for pair in "$artifact=<artifact>" "$repo=<repo>" "${HOME:-}=<home>"; do
    path=${pair%=*}
    [ "${#path}" -gt 1 ] || continue
    set -- "$@" -e "s#$(sed_literal "$path")#${pair##*=}#g"
done
: > "$stage/replaced"
while IFS= read -r f; do
    LC_ALL=C sed "$@" "$f" > "$stage/scrubbed" || exit 2
    if ! cmp -s "$f" "$stage/scrubbed"; then
        cat "$stage/scrubbed" > "$f" || exit 2
        echo "${f#"$record"/}" >> "$stage/replaced"
    fi
done < "$stage/text"

# 4. What is left of a home directory's path, or an e-mail address.
local_pattern='/(home|Users)/[A-Za-z0-9._-]+|[A-Za-z0-9._%+-]+@[A-Za-z0-9-]+(\.[A-Za-z0-9-]+)*\.[A-Za-z][A-Za-z]+'
: > "$stage/found"
while IFS= read -r f; do
    LC_ALL=C grep -n -o -E "$local_pattern" "$f" | sed "s#^#${f#"$record"/}:#" >> "$stage/found"
done < "$stage/text"
xz_checked="not searched: xz is not installed here"
if command -v xz > /dev/null 2>&1; then
    xz_checked="searched too"
    find "$record" -type f -name '*.xz' | LC_ALL=C sort > "$stage/xz"
    while IFS= read -r f; do
        xz -dc "$f" | LC_ALL=C grep -a -n -o -E "$local_pattern" | sed "s#^#${f#"$record"/}:#" >> "$stage/found"
    done < "$stage/xz"
fi
if [ -s "$stage/found" ]; then
    echo "collect.sh: these strings look like a home directory's path or an e-mail address" \
         "(file:line:string):" >&2
    LC_ALL=C sort -u "$stage/found" | head -n 50 >&2
    echo "collect.sh: $(LC_ALL=C sort -u "$stage/found" | wc -l | tr -d ' ') in all." >&2
    if [ "$reviewed" != yes ]; then
        echo "collect.sh: nothing was written. Read them; if none names anything local, run again" \
             "with --reviewed." >&2
        exit 1
    fi
fi

# 5. What this script did, and the checksums.
{
    echo "# How eval/linux_ci/collect.sh made this record from the artifact of the run that run.txt"
    echo "# names. The other files are the artifact's, with the replacements below."
    echo
    echo "Files of the artifact left out (not text, and not a compressed log):"
    if [ -s "$stage/left_out" ]; then sed 's/^/  /' "$stage/left_out"; else echo "  none"; fi
    echo
    echo "Files in which a local directory was replaced by <runner_temp>, <workspace>,"
    echo "<runner_home>, <artifact>, <repo> or <home>:"
    if [ -s "$stage/replaced" ]; then sed 's/^/  /' "$stage/replaced"; else echo "  none"; fi
    echo
    echo "Search for what is left of a home directory's path or an e-mail address: every text file;"
    echo "the compressed logs (*.xz): $xz_checked."
    if [ -s "$stage/found" ]; then
        echo "It listed these strings, which the person who ran it read and kept (--reviewed):"
        LC_ALL=C sort -u "$stage/found" | sed 's/^/  /'
    else
        echo "It found none."
    fi
} > "$record/collect.txt"
(
    cd "$record" || exit 2
    find . -type f ! -name SHA256SUMS | LC_ALL=C sort > "$stage/to_sum"
    while IFS= read -r f; do
        $sum "$f" >> "$stage/sums" || exit 2
    done < "$stage/to_sum"
    sed 's#  \./#  #' "$stage/sums" > SHA256SUMS
) || exit 2

mv "$record" "$dest" || exit 2
echo "collect.sh: wrote eval/linux_ci/$name/ ($(find "$dest" -type f | wc -l | tr -d ' ') files)."
echo "  commit of the run: $(field commit)"
echo "  exit statuses: image $(field image_exit), tests $(field tests_exit), rerun $(field rerun_exit)"
echo "Read it before committing it: run.txt, tests.txt's last lines, rerun/rerun_check.md."
echo "The documents' statements about Linux change only with what the record shows"
echo "(eval/linux_ci/README.md, \"After a run\")."
