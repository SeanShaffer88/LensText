# Changelog

All notable changes to LensText. Versioning follows SemVer; the C ABI is
append-only (existing signatures never change).

## [Unreleased]

## [1.1.0] - 2026-12-07

### Added
- GitHub Actions CI: Windows MSVC and Linux, stub and Tesseract
  backends, with an ABI export guard (`scripts/check-exports.*` and
  `scripts/expected-exports.txt`).
- Easier Tesseract builds: pkg-config fallback, `TESSERACT_ROOT` and
  vcpkg hints in CMake, a clear error message when the libraries are
  missing, and vcpkg/apt/manual routes in `docs/BUILDING.md`.
- `scripts/get-tessdata.sh` / `.ps1`: download `eng.traineddata`
  (tessdata_fast, Apache-2.0) with SHA-256 verification. The binary is
  no longer expected in git.
- Screenshot-style test fixtures (`tests/fixtures/`, `tests/test_fixtures.c`):
  light UI text, dark mode, small text, and mixed-language cases,
  rendered in memory from a tiny bitmap font.
- `lenstext-cli` tool: OCR a BMP or PPM file from the command line.
- `lenstext-bench` tool and `docs/PERFORMANCE.md` with measured numbers.
- Opt-in word-level output: set `LENSTEXT_FLAG_INCLUDE_WORDS` in the
  appended `LenstextConfig.flags` field to get a `words` array in the
  JSON. Existing callers and the existing schema are unchanged.
- `CONTRIBUTING.md`, a Limitations section in the README, and expanded
  threading and engine-lifetime guidance.

### Changed
- Model discovery now searches the config path, `LENSTEXT_TESSDATA_DIR`,
  `LENSTEXT_MODEL_DIR`, `./models/tessdata`, `./tessdata`, and a
  `tessdata` folder next to the executable. A missing model error lists
  every searched path in `lenstext_last_error()`.

### Fixed
- The JSON writer now fails as a whole on invalid UTF-8 input instead
  of returning a truncated string with no closing quote.

## [1.0.0] - 2026

### Added
- Public C ABI in `include/lenstext.h`: `lenstext_create`, `lenstext_destroy`,
  `lenstext_ocr_rgba`, `lenstext_ocr_file`, `lenstext_free_string`,
  `lenstext_last_error`, `lenstext_version`.
- Stub backend (default build) returning `LENSTEXT_ERR_UNSUPPORTED`.
- Tesseract backend (`-DLENSTEXT_WITH_TESSERACT=ON`) with preprocessing
  (alpha compositing, Rec. 709 grayscale, dark-mode inversion, small-text
  upscaling, border padding) and structured JSON output.
- Internal `LenstextBackend` adapter so the engine can be swapped without
  changing the C ABI.
- Snipit integration kit: dynamic loader, example host, integration README.
- Tests: dynamic-load host stub, unit tests, 20k-iteration fuzz test.
- Docs: ABI reference, Snipit integration guide, build guide.
