# LensText Integration Kit for Snipit

## Files

- `lenstext_loader.h` / `lenstext_loader.c` — dynamic loader: `lenstext_load()`
  resolves all seven ABI functions from `lenstext.dll` (or `liblenstext.so`);
  `lenstext_unload()` releases the module. Compiles with MSVC and MinGW-w64.
- `example_snipit_hook.c` — minimal host: load DLL, create engine, OCR a
  cropped RGBA region, extract `"text"`, free the JSON, destroy engine.

## Minimal integration (one source file, three calls)

```c
#include "lenstext_loader.h"

LenstextApi api;
lenstext_load(&api, "lenstext.dll");        /* 1. load once at startup */

LenstextConfig cfg = {0};
cfg.struct_size = sizeof(cfg);
cfg.language = "eng";
cfg.model_dir = "C:\\Program Files\\Snipit\\lenstext\\tessdata";
cfg.enable_preprocessing = 1;
LenstextEngine* engine = NULL;
api.create(&cfg, &engine);                   /* 2. create once */

char* json = NULL;
api.ocr_rgba(engine, cropped_rgba, w, h, w * 4, &json);  /* 3. per selection */
/* parse "text" from json, then: */
api.free_string(json);                       /* never free() it yourself */

api.destroy(engine);                         /* shutdown */
lenstext_unload(&api);
```

## Packaged layout

```
Snipit/
  Snipit.exe
  lenstext/
    lenstext.dll
    lenstext.h
    tessdata/
      eng.traineddata
      chi_sim.traineddata
    LICENSE-lenstext.txt
    LICENSE-tesseract.txt
    README-integration.md
```

## Rules

- Free every returned string with `lenstext_free_string` only.
- One engine handle per thread; serialize calls on a shared handle.
- Pass physical-pixel, straight-alpha RGBA; `stride_bytes = w * 4` or larger.
- Check `api.last_error()` after any non-OK status.
