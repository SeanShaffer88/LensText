# Performance

## What was measured

`lenstext-bench` builds a synthetic text-like RGBA pattern at three
common capture sizes, runs one warm-up call, then times repeated
`lenstext_ocr_rgba` calls and reports the average per call.

Reproduce:

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
./build/lenstext-bench 5000
```

## Numbers from this repo's test machine

Measured on a small Linux VM (shared CPU, Linux x86-64, Release build)
with the **stub backend**:

| Capture size | Per call | What this means |
|---|---|---|
| 200x50 | under 0.001 ms | ABI + dispatch overhead only |
| 800x200 | under 0.001 ms | ABI + dispatch overhead only |
| 1920x1080 | under 0.001 ms | ABI + dispatch overhead only |

The stub does no OCR, so these numbers only prove the call path is
cheap. They are **not** OCR latency.

## Tesseract numbers

Real OCR latency must be measured with the Tesseract backend:

```sh
sudo apt install libtesseract-dev libleptonica-dev
scripts/get-tessdata.sh
cmake -S . -B build-tess -DLENSTEXT_WITH_TESSERACT=ON
cmake --build build-tess
LENSTEXT_TESSDATA_DIR=models/tessdata ./build-tess/lenstext-bench 20
```

On the VM used for this batch, the apt install of the Tesseract dev
libraries failed (broken held packages), so no local Tesseract
numbers are claimed here. The Linux Tesseract CI job builds the
backend, but CI runners are shared and their timings should not be
quoted as reference numbers either.

What to expect, as a rough guide only: Tesseract on a small UI crop
(200x50 to 800x200) is normally fast enough for interactive use on a
desktop CPU. Full-screen 1920x1080 captures cost much more, mostly in
preprocessing and layout analysis. Measure on your own machine with
the commands above before depending on a budget.

These are not reference-machine numbers. No Windows numbers were
measured for this batch.
