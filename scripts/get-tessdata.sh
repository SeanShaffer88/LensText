#!/bin/sh
# Download eng.traineddata (tessdata_fast) into models/tessdata/.
# The binary is NOT committed to the repo (see .gitignore); this script
# is the supported way to fetch it. Licence: Apache-2.0 (Tesseract).
set -eu
URL="https://github.com/tesseract-ocr/tessdata_fast/raw/main/eng.traineddata"
SHA256="7d4322bd2a7749724879683fc3912cb542f19906c83bcc1a52132556427170b2"
ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
DEST="$ROOT/models/tessdata/eng.traineddata"
mkdir -p "$ROOT/models/tessdata"
TMP="$DEST.tmp"
curl -fL --retry 3 --retry-delay 2 --max-time 300 -o "$TMP" "$URL"
if command -v sha256sum >/dev/null 2>&1; then
    echo "$SHA256  $TMP" | sha256sum -c -
elif command -v shasum >/dev/null 2>&1; then
    echo "$SHA256  $TMP" | shasum -a 256 -c -
else
    # Never install an unverified model: the checksum is the whole
    # point of this script, and a warning is easy to miss in CI logs.
    echo "error: no sha256sum or shasum found, cannot verify download" >&2
    rm -f "$TMP"
    exit 1
fi
mv "$TMP" "$DEST"
echo "Installed $DEST"
