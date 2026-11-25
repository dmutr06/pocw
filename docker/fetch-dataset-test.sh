#!/bin/sh
# Tests fetch-dataset.sh against a local HTTP server. Run: sh docker/fetch-dataset-test.sh
set -eu

here=$(cd "$(dirname "$0")" && pwd)
work=$(mktemp -d)
server_pid=
cleanup() {
    [ -n "$server_pid" ] && kill "$server_pid" 2>/dev/null || true
    rm -rf "$work"
}
trap cleanup EXIT

failures=0
fail() {
    echo "FAIL: $1" >&2
    failures=$((failures + 1))
}

mkdir -p "$work/remote"
printf 'alpha beta\n' >"$work/remote/1.txt"
printf 'gamma delta epsilon\n' >"$work/remote/2.txt"
printf '1.txt\t11\n2.txt\t20\n' >"$work/manifest.tsv"

port=$(python3 -I -c 'import socket; s=socket.socket(); s.bind(("127.0.0.1", 0)); print(s.getsockname()[1])')
python3 -I -m http.server "$port" --bind 127.0.0.1 --directory "$work/remote" >/dev/null 2>&1 &
server_pid=$!
until curl -fs "http://127.0.0.1:$port/1.txt" >/dev/null; do sleep 0.1; done

fetch() {
    DATASET_DIR="$1" MANIFEST="$work/${2:-manifest.tsv}" BASE_URL="http://127.0.0.1:$port" JOBS=2 \
        sh "$here/fetch-dataset.sh" >/dev/null 2>&1
}

# Downloads every listed file into an empty directory.
fetch "$work/fresh" || fail "fresh fetch exited non-zero"
cmp -s "$work/remote/1.txt" "$work/fresh/1.txt" || fail "1.txt not downloaded"
cmp -s "$work/remote/2.txt" "$work/fresh/2.txt" || fail "2.txt not downloaded"
[ -z "$(find "$work/fresh" -name '*.part')" ] || fail "partial files left behind"

# Rerunning keeps complete files and replaces truncated ones.
printf 'kept' >"$work/fresh/1.txt"
printf 'gamma' >"$work/fresh/2.txt"
fetch "$work/fresh" || fail "rerun exited non-zero"
cmp -s "$work/remote/2.txt" "$work/fresh/2.txt" || fail "truncated 2.txt not replaced"

# A size mismatch with the manifest fails without leaving the bad file.
printf '1.txt\t99\n' >"$work/bad.tsv"
if fetch "$work/bad" bad.tsv; then fail "size mismatch accepted"; fi
[ ! -e "$work/bad/1.txt" ] || fail "mismatched file kept"

# A missing remote file fails.
printf '404.txt\t5\n' >"$work/missing.tsv"
if fetch "$work/missing" missing.tsv; then fail "missing file accepted"; fi

# A missing manifest fails.
if fetch "$work/nomanifest" absent.tsv; then fail "missing manifest accepted"; fi

# A directory of the user's own documents is left untouched.
mkdir -p "$work/own"
printf 'mine\n' >"$work/own/notes.txt"
fetch "$work/own" || fail "own dataset exited non-zero"
[ ! -e "$work/own/1.txt" ] || fail "downloaded into a user dataset"

if [ "$failures" -ne 0 ]; then
    echo "$failures failure(s)" >&2
    exit 1
fi
echo "fetch-dataset: all tests passed"
