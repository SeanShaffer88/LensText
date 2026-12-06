# Changelog

All notable changes to LensText. Versioning follows SemVer; the C ABI is
append-only (existing signatures never change).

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
