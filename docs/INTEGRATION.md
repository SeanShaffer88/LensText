# Snipit Integration Guide

LensText does not implement the drag-box overlay. Snipit captures the screen,
lets the user drag a rectangle, crops it to raw RGBA, and calls LensText.

## Sequence

1. User triggers Snipit (hotkey / tray).
2. Snipit freezes the screen with a full-screen topmost overlay and handles
   `Left-click + drag`, `Left release` to confirm.
3. Snipit crops the rectangle from the full-screen RGBA buffer (stride-aware
   subregion copy, physical pixels — Snipit owns per-monitor DPI awareness).
4. Snipit loads `lenstext.dll` dynamically (see `integration/lenstext_loader.c`).
5. Snipit creates one engine (lazily on first OCR is fine):

```c
LenstextConfig cfg = {0};
cfg.struct_size = sizeof(cfg);
cfg.language = "eng";
cfg.model_dir = "C:\\Program Files\\Snipit\\lenstext\\tessdata";
cfg.enable_preprocessing = 1;
LenstextEngine* engine = NULL;
lenstext_create(&cfg, &engine);
```

6. Snipit calls OCR:

```c
char* json = NULL;
LenstextStatus st = lenstext_ocr_rgba(engine, cropped_rgba, w, h, w * 4, &json);
```

7. Snipit parses `json`, shows or copies `"text"`.
8. Snipit frees the string: `lenstext_free_string(json);`
9. On shutdown: `lenstext_destroy(engine);`

## Error handling

- `LENSTEXT_ERR_MODEL_MISSING` → show "OCR language data not installed";
  the searched path is in `lenstext_last_error()`.
- `LENSTEXT_ERR_INVALID_ARG` → Snipit bug (bad stride/NULL buffer).
- DLL missing/corrupt → check `lenstext_load()` return; OCR stays optional.

## DPI contract

The overlay must be per-monitor DPI aware and the cropped RGBA must be in
physical pixels. LensText assumes the buffer is exactly the region to OCR.
Test at 125%, 150%, and 200% scaling.

See `integration/example_snipit_hook.c` for a complete minimal host and
`integration/README-integration.md` for the packaged layout.

## Engine lifetime

Create the engine once (lazily, on the first capture) and keep it for
the life of the process. One engine per thread, never shared across
threads. Destroy it on shutdown, before the DLL is unloaded. See the
"Engine lifetime" section of [ABI.md](ABI.md) for the full guidance.
