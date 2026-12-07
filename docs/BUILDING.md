# Building LensText

## Requirements

- CMake ≥ 3.15, a C11 compiler (MSVC 2019+, MinGW-w64, GCC, or Clang)
- For the OCR backend: Tesseract (with `tesseract/capi.h`) and Leptonica

## Default build (stub backend — ABI shell only)

```sh
cmake -S . -B build
cmake --build build
ctest --test-dir build
```

The stub backend compiles the full C ABI; `lenstext_ocr_rgba` returns
`LENSTEXT_ERR_UNSUPPORTED`. Use it to verify the ABI, packaging, and tests.

## Tesseract backend (production DLL)

Pick one route:

**Linux (apt) — the easy route**

```sh
sudo apt install libtesseract-dev libleptonica-dev
cmake -S . -B build -DLENSTEXT_WITH_TESSERACT=ON
cmake --build build
```

**Windows (vcpkg)**

```bat
vcpkg install tesseract:x64-windows
cmake -S . -B build -DLENSTEXT_WITH_TESSERACT=ON ^
  -DCMAKE_TOOLCHAIN_FILE=<vcpkg-root>\scripts\buildsystems\vcpkg.cmake
cmake --build build --config Release
```

**Manual paths** — Discovery tries, in order: the CMake config
packages (`TesseractConfig.cmake` / `LeptonicaConfig.cmake`, which is
what vcpkg installs), a manual library search under `TESSERACT_ROOT`
and the vcpkg prefix (including the versioned Windows filenames
vcpkg produces, e.g. `tesseract55.lib` and `leptonica-1.87.0.lib`),
then pkg-config. If nothing is found it stops with a message that
lists these routes.

```sh
cmake -S . -B build -DLENSTEXT_WITH_TESSERACT=ON \
  -DTESSERACT_INCLUDE_DIR=/path/to/include \
  -DTESSERACT_LIBRARY=/path/to/libtesseract.lib \
  -DLEPTONICA_LIBRARY=/path/to/liblept.lib
cmake --build build --config Release
```

A FetchContent route is not shipped: Tesseract's own build pulls in
many optional image libraries, and a half-working vendored build is
worse than the clear package routes above.

On Windows with MSVC, `LENSTEXT_STATIC_CRT=ON` (default) builds with `/MT` so
no VC++ Redistributable is required. If your Tesseract binaries are `/MD`,
set `-DLENSTEXT_STATIC_CRT=OFF` and ship `vcruntime*.dll` alongside.

## Verifying exports

The DLL must export only the functions in `include/lenstext.h`.
CI enforces this against `scripts/expected-exports.txt`:

```sh
sh scripts/check-exports.sh build/liblenstext.so   # Linux
scripts/check-exports.ps1 build\Release\lenstext.dll  # Windows (dumpbin)
```

If you change the ABI on purpose, update `scripts/expected-exports.txt`
in the same commit.

## Vendoring models

Place `*.traineddata` files in `models/tessdata/` and ship them next to the
DLL as described in `models/tessdata/README.md`.

## Swapping the OCR engine

The engine is isolated behind `src/backend.h` (`LenstextBackend`). To swap
Tesseract for another engine (e.g. RapidOCRLite), implement the four function
pointers in a new `src/engine_<name>.c` and select it with a
`LENSTEXT_ENGINE_<NAME>` compile definition. The C ABI does not change.
