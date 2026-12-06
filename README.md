# LensText

Offline OCR from a screenshot drag-box, using the Whisper-DLL pattern: **one
clean DLL, one stable C ABI** — raw RGBA in, JSON text out. Pairs directly with
Snipit (the drag-box front-end). No cloud OCR, no network dependencies.

## Layout

```
include/lenstext.h          The only header a host includes (C ABI)
src/                        ABI shell, preprocessing, JSON writer, UTF-8, engines
  engine_tesseract.c        Tesseract backend (built with -DLENSTEXT_WITH_TESSERACT=ON)
  engine_stub.c             ABI-verification backend (default build)
integration/                Snipit loader + example host + README
tests/                      host stub, unit tests, fuzz test
docs/                       ABI.md, INTEGRATION.md, BUILDING.md
models/tessdata/            Place *.traineddata model files here
CMakeLists.txt
```

## Quick start

```sh
cmake -S . -B build && cmake --build build && ctest --test-dir build
```

Production build with Tesseract: see [docs/BUILDING.md](docs/BUILDING.md).
Snipit integration: see [docs/INTEGRATION.md](docs/INTEGRATION.md) and
[integration/README-integration.md](integration/README-integration.md).

## ABI in one glance

```c
LenstextConfig cfg = {0};
cfg.struct_size = sizeof(cfg);
cfg.language = "eng";
LenstextEngine* engine = NULL;
lenstext_create(&cfg, &engine);

char* json = NULL;
lenstext_ocr_rgba(engine, rgba, w, h, w * 4, &json);
/* use json->"text" ... */
lenstext_free_string(json);   /* the ONLY way to free it */
lenstext_destroy(engine);
```

Full contract (memory ownership, threading, error codes, JSON schema):
[docs/ABI.md](docs/ABI.md).

## License

MIT (see [LICENSE](LICENSE)). Tesseract is Apache-2.0, Leptonica BSD-2-Clause —
see `LICENSE-tesseract.txt` notes in the packaged `lenstext/` folder.
