# Test fixtures

Screenshot-style OCR cases, rendered in memory by `fixtures.h` from a
tiny 5x7 bitmap font. No binary files, no image loader, same pixels on
every machine.

| Case | Looks like | Checks |
|---|---|---|
| `ui_light` | Dark text on a light window | Shape, brightness, OCR word |
| `dark_mode` | Light text on a near-black window | Shape, brightness, OCR word |
| `small_text` | 7px-tall text | Shape and preprocessing only (too small to assert OCR words) |
| `mixed_lang` | French + English words on one line | Shape, brightness, OCR word |

Run with `ctest -R fixtures`. With the stub backend the test checks the
rendered shape and preprocessing. With the Tesseract backend and a
model present (`scripts/get-tessdata` + `LENSTEXT_TESSDATA_DIR`) it also
checks the JSON structure and the expected word per case. If no model is
present the OCR part is skipped, not failed.
