# tessdata

Place OCR model files here, e.g.:

- `eng.traineddata` (English, required for the default `language = "eng"`)
- `chi_sim.traineddata` (Simplified Chinese, optional)

Download from the official Tesseract repository
(`tessdata` / `tessdata_best` / `tessdata_fast`):

- https://github.com/tesseract-ocr/tessdata

Model file resolution order at engine creation:

1. `LenstextConfig.model_dir` (explicit path)
2. `LENSTEXT_MODEL_DIR` environment variable
3. `./tessdata` relative to the DLL
4. Tesseract's built-in default search path

If `<model_dir>/<language>.traineddata` is missing, `lenstext_create` fails with
`LENSTEXT_ERR_MODEL_MISSING` and the searched path is reported via
`lenstext_last_error()`.
