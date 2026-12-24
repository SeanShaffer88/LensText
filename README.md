<div align="center">

<h1>LensText</h1>
<p><strong>An offline OCR component with a stable C ABI and an English model.</strong></p>
<p><a href="https://github.com/SeanShaffer88/LensText/releases/download/v1.2.0/LensText-1.2.0-windows-x64.zip">Windows OCR bundle</a> · <a href="https://github.com/SeanShaffer88/LensText/releases/download/v1.2.0/SHA256SUMS.txt">SHA-256</a> · <a href="https://github.com/SeanShaffer88/LensText/releases/tag/v1.2.0">Release notes v1.2.0</a> · <a href="#quick-start">Quick start</a> · <a href="CHANGELOG.md">Changelog</a></p>
<p><a href="https://github.com/SeanShaffer88/LensText/releases/tag/v1.2.0"><img src="https://img.shields.io/github/v/release/SeanShaffer88/LensText" alt="Latest release"></a>
<a href="#quick-start"><img src="https://img.shields.io/badge/platform-Windows%20x64%20bundle-555555" alt="Supported target"></a>
<a href="LICENSE"><img src="https://img.shields.io/github/license/SeanShaffer88/LensText" alt="MIT license"></a>
<a href="https://github.com/SeanShaffer88/LensText/releases"><img src="https://img.shields.io/github/downloads/SeanShaffer88/LensText/total?label=asset%20downloads" alt="Release asset downloads"></a>
<a href="https://github.com/SeanShaffer88/LensText/actions/workflows/ci.yml"><img src="https://github.com/SeanShaffer88/LensText/actions/workflows/ci.yml/badge.svg?branch=main" alt="CI on main"></a></p>
<p>Quick guides: <a href="#quick-start">English</a> · <a href="docs/i18n/README.es.md">Español</a> · <a href="docs/i18n/README.fr.md">Français</a> · <a href="docs/i18n/README.de.md">Deutsch</a> · <a href="docs/i18n/README.it.md">Italiano</a> · <a href="docs/i18n/README.pt-BR.md">Português (Brasil)</a> · <a href="docs/i18n/README.pl.md">Polski</a> · <a href="docs/i18n/README.ja.md">日本語</a> · <a href="docs/i18n/README.zh-Hans.md">简体中文</a></p>
<p><sub>Localized quick guides are machine-assisted and pending native-language review; they do not imply app-interface localization.</sub></p>
</div>

Offline text recognition for Windows apps, with an English model in the download.

**On this page:** [Start here](#start-here) · [Guide](#help-and-reference)

## Start here

Download the Windows x64 OCR bundle. This is a component for other apps. [Snipit](https://github.com/SeanShaffer88/Snipit) can use LensText as an optional text reader. Snipit uses Windows text recognition by default.

[Download and release notes](https://github.com/SeanShaffer88/LensText/releases/tag/v1.2.0)

## Quick start

```sh
cmake -S . -B build && cmake --build build && ctest --test-dir build
```

Production build with Tesseract: see [docs/BUILDING.md](docs/BUILDING.md).
Get the English model with `scripts/get-tessdata.sh` (or `.ps1` on Windows).
Snipit integration: see [docs/INTEGRATION.md](docs/INTEGRATION.md) and
[integration/README-integration.md](integration/README-integration.md).

Try it without Snipit: build, then run
`lenstext-cli [--json] image.bmp` (BMP and PPM input) or `lenstext-bench`.

## Help and reference

<details>
<summary>Usage and troubleshooting</summary>

Offline OCR from a screenshot drag-box, using the Whisper-DLL pattern: **one
clean DLL, one stable C ABI** — raw RGBA in, JSON text out. Example host integration is included. Snipit can select LensText in Settings after you download this bundle separately. No cloud OCR, no network dependencies.

## Layout

```
include/lenstext.h          The only header a host includes (C ABI)
src/                        ABI shell, preprocessing, JSON writer, UTF-8, engines
  engine_tesseract.c        Tesseract backend (built with -DLENSTEXT_WITH_TESSERACT=ON)
  engine_stub.c             ABI-verification backend (default build)
integration/                Snipit loader + example host + README
tests/                      host stub, unit tests, fuzz test
docs/                       ABI.md, INTEGRATION.md, BUILDING.md, PERFORMANCE.md
models/tessdata/            Model files live here (fetched, not committed)
tools/                      lenstext-cli and lenstext-bench
scripts/                    get-tessdata and the ABI export guard
CMakeLists.txt
```

## Project status

The Windows x64 release includes the text-recognition engine, required files, and an English model. The release checks the bundle on a clean Windows runner. The source build has a stub for testing. See [CONTRIBUTING.md](CONTRIBUTING.md).

## Performance

Measured numbers and how to reproduce them: [docs/PERFORMANCE.md](docs/PERFORMANCE.md).

## Limitations

- One engine is single-threaded. Do not call OCR on one engine from
  two threads at once. Use one engine per thread.
- Tesseract is good at clear printed text. It is weak on tiny text,
  handwriting, and busy photos. UI text at normal size works best.
- LensText does no DPI scaling. The host must pass physical pixels.
  Small captures are upscaled by preprocessing, but text under about
  10 pixels tall will still read poorly.
- Memory use grows with image size. A 1920x1080 capture needs a few
  tens of megabytes while it is processed. Engines hold their model
  in memory for their whole life.
- Only line-level blocks are on by default. Word-level output is
  opt-in (see [docs/ABI.md](docs/ABI.md)).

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

</details>
