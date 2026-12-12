# LensText roadmap

## Available now

Version 1.2.0 supplies the Windows x64 text reader, its required files, and an English model. It runs offline. Snipit uses Windows text recognition by default; LensText is an optional reader.

## Next checks

- Try the published bundle in the current Snipit release on a clean Windows 11 PC. Verify that missing or damaged model files give a useful error and let users return to the default reader.
- Compare readability and response time on small text, scaled displays, and dark backgrounds. Record results for both readers before changing the defaults.
- Add a language model only after checking its download size, license, and recognition results with sample images.

See [host integration](docs/INTEGRATION.md) and [performance checks](docs/PERFORMANCE.md).
