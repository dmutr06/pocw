#!/bin/sh
# Downloads the PG-19 subset listed in the manifest into DATASET_DIR.
# Complete files are kept, so an interrupted run resumes where it stopped.
set -eu

DATASET_DIR=${DATASET_DIR:-/dataset}
MANIFEST=${MANIFEST:-/manifest.tsv}
BASE_URL=${BASE_URL:-https://storage.googleapis.com/deepmind-gutenberg/train}
JOBS=${JOBS:-16}
MARKER=.pg19

# Worker mode: fetch one file and check its size against the manifest.
if [ "${1:-}" = --one ]; then
    name=$2 size=$3
    target="$DATASET_DIR/$name"
    [ -f "$target" ] && [ "$(wc -c <"$target" | tr -d ' ')" = "$size" ] && exit 0
    if ! curl -fsSL --retry 3 --retry-delay 2 -o "$target.part" "$BASE_URL/$name"; then
        rm -f "$target.part"
        echo "download failed: $name" >&2
        exit 1
    fi
    actual=$(wc -c <"$target.part" | tr -d ' ')
    if [ "$actual" != "$size" ]; then
        rm -f "$target.part"
        echo "size mismatch: $name ($actual bytes, expected $size)" >&2
        exit 1
    fi
    mv "$target.part" "$target"
    exit 0
fi

if [ ! -f "$MANIFEST" ] || [ ! -s "$MANIFEST" ]; then
    echo "Manifest not found or empty: $MANIFEST" >&2
    exit 1
fi

mkdir -p "$DATASET_DIR"
if [ ! -e "$DATASET_DIR/$MARKER" ] && [ -n "$(find "$DATASET_DIR" -name '*.txt' | head -n 1)" ]; then
    echo "Using the existing documents in the dataset directory."
    exit 0
fi
touch "$DATASET_DIR/$MARKER"

total=$(wc -l <"$MANIFEST" | tr -d ' ')
echo "Fetching $total PG-19 documents; files already present are skipped."
if ! tr '\t' ' ' <"$MANIFEST" | xargs -n 2 -P "$JOBS" sh "$0" --one; then
    echo "Some documents could not be fetched; restart to retry." >&2
    exit 1
fi
echo "Dataset ready: $total documents."
