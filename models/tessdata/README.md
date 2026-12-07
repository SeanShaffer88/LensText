# tessdata

OCR model files live here at runtime. They are **not** committed to
git (see `.gitignore`). Get the English model with one command:

```sh
scripts/get-tessdata.sh        # Linux / macOS
scripts/get-tessdata.ps1       # Windows
```

That downloads `eng.traineddata` from the official `tessdata_fast`
repo and checks its SHA-256. Tesseract and its models are Apache-2.0.
Other languages (for example `chi_sim.traineddata`) can be downloaded
from https://github.com/tesseract-ocr/tessdata_fast the same way.

Model file resolution order at engine creation:

1. `LenstextConfig.model_dir` (explicit path)
2. `LENSTEXT_TESSDATA_DIR` environment variable
3. `LENSTEXT_MODEL_DIR` environment variable (legacy name)
4. `./models/tessdata` relative to the working directory
5. `./tessdata` relative to the working directory
6. `tessdata` next to the running executable

If `<dir>/<language>.traineddata` is missing in every location,
`lenstext_create` fails with `LENSTEXT_ERR_MODEL_MISSING` and
`lenstext_last_error()` lists every path that was searched, in order.
