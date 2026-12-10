# Performance

## Real OCR numbers (Tesseract backend)

Measured on 2026-12-10 on a small Linux VM (shared CPU, Linux
x86-64, Release build, Tesseract 5.3.4 system libraries) with the
packaged build: `test_packaged.exe bench` loads the shipped
`lenstext.dll`, creates one engine with the `tessdata_fast` English
model (`eng.traineddata`), and reads each fixture image 5 times.
The fixtures are the repo test fixtures: light UI text, dark UI text,
small UI text, and a mixed fixture. A read counts as a hit when the
known fixture word appears in the OCR text.

| Measure | Value |
|---|---|
| Engine startup (create + model load) | 121.51 ms |
| Peak working set during the bench | 34,852 KB |

| Fixture | Known word | Hits | Best read time |
|---|---|---|---|
| light | HELLO | 5/5 | 11.62 ms |
| dark | OPEN | 5/5 | 9.28 ms |
| small | SAVE | 5/5 | 3.12 ms |
| mixed | HELLO | 5/5 | 13.39 ms |

The English model alone is 4.0 MB on disk. The full bundle size is
listed on the release page for `LensText-1.2.0-windows-x64.zip`.

These are one small VM's numbers, not reference-machine numbers.
A home desktop CPU will differ. Windows CI runs the same bench on
the shipped Windows DLL and uploads the raw output as the
`bench-results-windows` artifact; CI timings are not quoted here
as reference numbers. The shape of the result is the point: UI
crops read in tens of milliseconds after a one-time startup cost.

## Windows OCR comparison - the limit, stated plain

No Windows OCR numbers are claimed here. No WinRT harness was built
for this release, so there is no measured Windows OCR accuracy,
startup, or memory figure to set beside the LensText numbers.
Any table that filled that column in would be invented.

What is known without a harness: Windows OCR ships inside Windows.
It adds no download size and no extra process or DLL set to an app
that uses it. LensText adds the bundle above and its working set.

## Verdict: do not bundle LensText in Snipit

LensText reads the test fixtures well: every fixture word was
found on every round, and a single UI crop reads in about 3 to
14 ms after startup. But startup costs about 122 ms once, the
engine holds about 34 MB of working set while it lives, and the
bundle adds megabytes of DLLs plus a 4.0 MB model to every copy
of Snipit. Windows OCR costs none of that: it is already on the
machine. With no measured Windows OCR accuracy gap to close (see
the limit above), the measured LensText numbers do not earn a
place inside every Snipit download.

Snipit keeps LensText as an optional engine. A user who wants it
places the LensText bundle in a folder and points Snipit at it.
Windows OCR stays the default. If a future WinRT harness produces
real Windows OCR numbers that change this picture, the verdict can
be revisited with data.

## Stub backend numbers (ABI overhead only)

`lenstext-bench` with the stub backend measures the call path only.
The stub does no OCR, so these numbers are **not** OCR latency.

| Capture size | Per call | What this means |
|---|---|---|
| 200x50 | under 0.001 ms | ABI + dispatch overhead only |
| 800x200 | under 0.001 ms | ABI + dispatch overhead only |
| 1920x1080 | under 0.001 ms | ABI + dispatch overhead only |

## How to reproduce the real numbers

    cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DLENSTEXT_WITH_TESSERACT=ON
    cmake --build build
    ./build/test_packaged bench ./build/lenstext.dll models/tessdata 5

On Windows, CI runs the same bench from the packaged DLL in the
windows-tesseract job and uploads the raw output as the
`bench-results-windows` artifact.
