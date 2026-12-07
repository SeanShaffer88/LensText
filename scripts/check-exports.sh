#!/bin/sh
# Fail if the shared library's exported lenstext_* symbols differ from
# scripts/expected-exports.txt. Usage: check-exports.sh <liblenstext.so>
set -eu
LIB="${1:?usage: check-exports.sh <shared library>}"
HERE=$(dirname "$0")
ACTUAL=$(mktemp)
trap 'rm -f "$ACTUAL"' EXIT
if command -v nm >/dev/null 2>&1; then
    nm -D --defined-only "$LIB" | awk '{print $NF}' | grep '^lenstext_' | sort > "$ACTUAL"
else
    echo "check-exports: nm not found" >&2
    exit 2
fi
if diff -u "$HERE/expected-exports.txt" "$ACTUAL"; then
    echo "check-exports: export surface matches expected-exports.txt"
else
    echo "check-exports: EXPORT SURFACE CHANGED - update the ABI deliberately," >&2
    echo "then update scripts/expected-exports.txt in the same commit." >&2
    exit 1
fi
