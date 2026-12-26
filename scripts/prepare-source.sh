#!/bin/sh
# Copyright 2026 okajimamas
# SPDX-License-Identifier: BSD-3-Clause
#
# Downloads Mozc, applies the AIX port, and creates the source tree for the build on AIX.
# Run this on x86-64 Linux.
#
# Usage: scripts/prepare-source.sh WORK_DIR
#   The result is WORK_DIR/mozc-aix-src and WORK_DIR/mozc-aix-src.tar.gz.
# Environment:
#   BAZEL  the command to run Bazel, with startup options if needed (default: bazelisk)

set -eu
if [ $# -ne 1 ]; then
  echo "Usage: $0 WORK_DIR" >&2
  exit 2
fi
COMMIT=3ad5dc3e78f4104d9ce24ab573eb0767ce87052d
BAZEL=${BAZEL:-bazelisk}
top=$(cd "$(dirname "$0")/.." && pwd)
mkdir -p "$1"
work=$(cd "$1" && pwd)
if [ -e "$work/mozc" ] || [ -e "$work/mozc-aix-src" ]; then
  echo "$work already has mozc or mozc-aix-src. Use another directory." >&2
  exit 1
fi

git init -q "$work/mozc"
cd "$work/mozc"
git fetch -q --depth 1 https://github.com/google/mozc.git "$COMMIT"
git checkout -q FETCH_HEAD
for patch in "$top"/patches/*.patch; do
  echo "Applying $(basename "$patch")"
  git apply "$patch"
done
cp -R "$top/src/." src/

cd src
flags="--config=oss_linux --config=release_build"
targets="//server:mozc_server //unix/emacs:mozc_emacs_helper"
$BAZEL build $flags $targets //data_manager/oss:mozc_dataset_for_oss //dictionary:pos_map
$BAZEL aquery $flags "mnemonic('CppCompile', deps(set($targets)))" \
  --output=jsonproto > "$work/aquery.json"
python3 aix/make_bundle.py --aquery="$work/aquery.json" --output="$work/mozc-aix-src"
tar --owner=0 --group=0 --numeric-owner -C "$work" -czf "$work/mozc-aix-src.tar.gz" mozc-aix-src
echo "Created $work/mozc-aix-src.tar.gz"
