# Changelog

All notable changes to LensText. Versioning follows SemVer; the C ABI is
append-only (existing signatures never change).

## [Unreleased]

- Refresh README release links and add eight localized documentation-only quick guides.

## [1.2.0] - 2026-12-10

### Added
- Real Windows bundle: the Tesseract-backed `lenstext.dll`, every
  runtime DLL it needs, the English model, licenses for all parts,
  a bundle README, and `SHA256SUMS.txt`. The release workflow builds
  it, and a clean-runner job proves the unpacked bundle reads known
  text with no repo files and no network in the proof steps.
- `test_packaged` tool: loads the shipped DLL at run time and proves
  recognition of known fixture text. It has no skip path. It also has
  separate missing-model and damaged-model modes, and a bench mode
  that reports real startup, per-fixture time, accuracy, and memory.
- Small fixture now has a known word: SAVE.

### Fixed
- The bundle `SHA256SUMS.txt` now names paths from the bundle root, so a checksum run inside the bundle passes. The bundle also no longer ships the Windows system DLLs IPHLPAPI.DLL and XmlLite.dll.
- The release publish step now passes `--repo` to `gh release create`, so it works in the clean-machine-proof job, which has no git checkout for `gh` to read the repo from.
- The clean-machine missing-model proof now renames the bundle `tessdata` folder out of the way before the test and restores it right after, so model discovery beside the DLL no longer makes the missing-model test pass in error.
- The dependency walk in `scripts/package-windows.ps1` no longer
  follows DLLs it copies from System32. It walks vcpkg DLLs only.
  The old walk followed the Visual C++ runtime into the whole
  Windows DLL tree, tried to ship Windows DLLs, and failed on deep
  Windows DLLs that it could not find.
- `scripts/package-windows.ps1` now puts the `param(...)` block first,
  before `$ErrorActionPreference`. PowerShell requires `param(...)`
  as the first statement. The old order made the release bundle step
  fail at once.
- The fuzz test now scales by backend. The stub still runs the full
  iteration count. The Tesseract backend runs a smaller count, and
  the test has a time limit. The full count held the Windows
  Tesseract CI test step for tens of minutes, because each fuzz
  iteration is a full OCR call on a noise image.
- A damaged or truncated model file now gives a clear error. The
  error names the model file and says the file is corrupt or
  unreadable. A damaged model no longer looks like a generic engine
  failure. A missing model still gives the not-found error with the
  searched paths.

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
