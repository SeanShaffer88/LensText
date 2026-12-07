# Contributing to LensText

## Project status

LensText is early and small. The C ABI is stable and append-only.
The stub backend is complete. The Tesseract backend works on Linux.
The Tesseract backend builds and passes in CI on Linux and Windows.

## Welcome contributions

- Bug fixes with a test that fails before the fix.
- New test fixtures (see `tests/fixtures/README.md`).
- Docs fixes and clearer build instructions.
- Performance work with before/after numbers from `lenstext-bench`.

## Not welcome yet

- Changes that break the C ABI. Existing signatures never change.
  New config fields go at the end of `LenstextConfig` and are read
  only when `struct_size` covers them.
- New external dependencies without a short justification in the PR.
- Committed model files. `*.traineddata` stays out of git; use
  `scripts/get-tessdata` instead.

## How to work

1. Build the stub backend and run the full test suite:
   `cmake -S . -B build && cmake --build build && ctest --test-dir build`
2. If you touch the Tesseract backend, also build with
   `-DLENSTEXT_WITH_TESSERACT=ON` (see `docs/BUILDING.md`).
3. If exports change on purpose, update `scripts/expected-exports.txt`
   in the same commit and say why in the PR.
4. Keep diffs surgical. Follow the style of the file you are editing.
5. Add a `CHANGELOG.md` entry under Unreleased.

## Pull requests

One substantial PR beats several tiny ones. Say what you changed,
what you tested, and what is still unverified.
