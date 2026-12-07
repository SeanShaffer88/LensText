# LensText C ABI Reference

`lenstext.h` is the only header a host includes. The ABI is append-only:
existing function signatures never change; new functions may be added.
`LenstextConfig.struct_size` allows new fields to be appended safely.

## Types

- `LenstextEngine` — opaque handle. Never dereference; pass to API functions only.
- `LenstextStatus` — `LENSTEXT_OK` (0) or an error code:
  `LENSTEXT_ERR_INVALID_ARG` (1), `LENSTEXT_ERR_OUT_OF_MEMORY` (2),
  `LENSTEXT_ERR_ENGINE_INIT` (3), `LENSTEXT_ERR_OCR_FAILED` (4),
  `LENSTEXT_ERR_MODEL_MISSING` (5), `LENSTEXT_ERR_UNSUPPORTED` (6).
- `LenstextConfig` — set `struct_size = sizeof(LenstextConfig)` before filling fields.
  `language` (e.g. `"eng"`, `"chi_sim"`, NULL = default), `model_dir`
  (NULL = search order in `models/tessdata/README.md`),
  `enable_preprocessing` (1 = grayscale/invert/upscale pipeline),
  `thread_count` (0 = engine default), `flags` (appended after 1.0;
  read only when `struct_size` covers it, so old callers are safe).
  Flag `LENSTEXT_FLAG_INCLUDE_WORDS` adds a word-level `words` array
  to the JSON. Paragraph-level output is not offered: Tesseract's
  paragraph breaks on cropped UI regions are unreliable, and hosts
  can group lines by their bounding boxes.

## Functions

| Function | Purpose |
|---|---|
| `lenstext_create(config, &engine)` | Create engine. Returns status. |
| `lenstext_destroy(engine)` | Destroy engine. NULL is a safe no-op. |
| `lenstext_ocr_rgba(engine, rgba, w, h, stride, &json)` | OCR a raw RGBA buffer (primary path). `stride_bytes` = 0 means `w*4`. |
| `lenstext_ocr_file(engine, path, &json)` | OCR an image file (PNG/BMP/… via Leptonica). |
| `lenstext_free_string(str)` | Free any string returned by LensText. NULL is a safe no-op. |
| `lenstext_last_error()` | Thread-local message; valid until the next LensText call on the same thread. |
| `lenstext_version()` | `"MAJOR.MINOR.PATCH"` string. |

## Memory ownership (non-negotiable)

- Every `char** out_json_utf8` is allocated by LensText and must be freed **only**
  with `lenstext_free_string`. Never `free()`, `delete`, or another allocator.
- Input buffers (`rgba_pixels`, `language`, `model_dir`, `image_path_utf8`) are
  borrowed for the duration of the call; LensText copies what it retains.
- `lenstext_last_error()` is owned by LensText; copy it if it must outlive the
  next call on the same thread.

## Input contract

- RGBA is **straight (non-premultiplied) alpha**, 4 bytes per pixel, row-major.
- `stride_bytes >= width * 4`; pass 0 for tightly packed `width * 4`.
- The buffer must be physical pixels; LensText performs no DPI/coordinate scaling.

## Threading contract

- One `LenstextEngine*` is **not** safe for concurrent OCR calls; serialize calls
  on the same handle. Different threads may each create their own handle.
- `lenstext_last_error()` is thread-local.

## Engine lifetime in a real host

- Create engines lazily on first use, not at process start: model load
  is the slow part, and most sessions never OCR.
- Keep one engine per worker thread for the life of that thread.
  Do not create and destroy an engine per capture; that reloads the
  model every time and is the main avoidable cost.
- Destroy engines before unloading the DLL, and never call into a
  destroyed engine or after `lenstext_load`'s library is unloaded.
- A typical host has one background OCR thread with one engine, a
  small job queue, and results posted back to the UI thread. That
  shape keeps the UI responsive and needs no locks around LensText.

## Output schema

```json
{
  "version": "1.0",
  "text": "full concatenated text\n",
  "blocks": [
    { "text": "...", "bbox": { "x": 0, "y": 0, "w": 0, "h": 0 },
      "confidence": 92.5, "level": "line" }
  ],
  "engine": "tesseract",
  "language": "eng",
  "image": { "width": 800, "height": 600 },
  "elapsed_ms": 142
}
```

`text` is the primary field; `confidence` is 0–100; output is UTF-8 JSON.

With `LENSTEXT_FLAG_INCLUDE_WORDS`, one extra top-level field appears:

```json
"words": [
  { "text": "...", "bbox": { "x": 0, "y": 0, "w": 0, "h": 0 },
    "confidence": 92.5, "level": "word" }
]
```

The default output is byte-for-byte the old schema; `words` is only
present when the flag is set.
