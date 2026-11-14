# ESP32-C3 AdBlock · Local DNS + data edition

[简体中文](README_CN.md) · [Project](../README.md)

Source baseline: **2026.11.14.3 (diagnostic; mixed-load stability unverified)**, with the 2026-11-14 bilingual UI update.

LAN DNS filtering, per-device allowlisting, a responsive Chinese/English dashboard, multiple upstream retries and 32 independent JSON endpoints. Each endpoint supports manual editing, remote fetch or key-authenticated POST reports, with ETag concurrency protection. Management uses password login and a per-tab session.

Derived from [M-Abozaid/esp32-c3-adblock](https://github.com/M-Abozaid/esp32-c3-adblock). Retains FNV40 BIN and Flash lookup. Targets 4 MiB ESP32-C3 without PSRAM, using Arduino / PlatformIO.

## Screenshots and preview

Synthetic demo data, not live device captures.

![English desktop dashboard](../docs/images/local-data-en-desktop.png)

[Phone](../docs/images/local-data-en-mobile.png) · [Chinese](../docs/images/local-data-zh-desktop.png) · Download and open [demo.html](demo.html) for the offline simulation.

## Build

From the repository root:

```console
python tools/setup_secrets.py local-data
pio run -d local-data -e c3
```

Read the [build / USB / OTA guide](../docs/BUILD_FLASH.md) first. `src/secrets.h` and `.pio/build/c3/firmware.bin` contain private configuration. Wi-Fi can be set up using the initial hotspot.

## Use and limits

[DNS management](../docs/USAGE.md) · [JSON endpoints / POST](../docs/API.md) · [Known issues](../docs/KNOWN_ISSUES.md) · [Security](../SECURITY.md) · [Contributing](../CONTRIBUTING.md).

Public GET `/data/{name}` requires no login. Management and writes require authentication. Up to 32 endpoints / 100 KiB per document share a 1,376,256-byte filesystem with lists/configuration; replacement needs temporary free space. Use cached reads, stagger clients and limit POST frequency.

High-load resets remain unresolved; this build is not certified for unattended or critical services. `local` has a different feature/fix baseline.

MIT License, retaining upstream copyright. See [third-party notices](../THIRD_PARTY_NOTICES.md).
