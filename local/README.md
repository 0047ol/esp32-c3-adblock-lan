# ESP32-C3 AdBlock · Local DNS edition

[简体中文](README_CN.md) · [Project](../README.md)

Source baseline: **2026.11.16-local.1**, with shared runtime parity and the bilingual UI. A standalone DNS filtering server for an ESP32-C3 with 4 MiB Flash and no PSRAM. Built with Arduino / PlatformIO, not a native ESP-IDF CMake project.

Derived from [M-Abozaid/esp32-c3-adblock](https://github.com/M-Abozaid/esp32-c3-adblock). No JSON data service. The ten regional/international upstreams, retry/cooldown, password-only tab login, logout, per-device allowlist and cooperative HTTP/OTA scheduling match the data edition. Basic authentication remains available to scripts.

## Changes from upstream

The `local` edition already includes these UI and behavior improvements:

- **Reworked dashboard:** the familiar dark card style, automatic light/dark theme, responsive phone/tablet/desktop layouts, bounded scrolling lists, search and accessible icon actions. Chinese and English follow the browser language, with automatic detection on each page load.
- **Hardware and service status:** estimated CPU activity, free heap percentage, filesystem use, DNS query rate and pending queries, Wi-Fi strength, chip temperature and uptime, plus a clearer filtering switch.
- **Client management:** persistent notes, search by IP/MAC/note, and bulk disable/enable. Disabling rejects DNS resolution for the device; it does not disconnect it at the network gateway.
- **Custom rules:** domains and `*.example.com` wildcard rules, search, bulk add/delete, and independent persistent storage.
- **Public blocklist management:** one upload/scheduled-update panel, BIN, TXT/hosts and JSON input, JSON field paths, hours/minutes/seconds intervals, and hash membership checks. A successful update replaces the single active public list.
- **Logic and fixes:** import format/order validation, preserving the old list after failure, atomic batch changes, persistent client notes and storage-error feedback. The Flash index builder reuses repeated sample positions to avoid redundant reads for small lists.

The public list retains compact 5-byte FNV40 hashes, Flash lookup and bounded caches, without a plaintext browsing index. These changes do not establish long-term stability. Shared runtime parity is checked by host tests; the JSON service is excluded from this edition.

## Screenshots and offline preview

Synthetic demo data; these are not live device captures.

![Local DNS dashboard in English](../docs/images/local-en-desktop.png)

[Phone](../docs/images/local-en-mobile.png) · [Chinese dashboard](../docs/images/local-zh-desktop.png) · Download and open [demo.html](demo.html) locally to explore the simulation.

## Build and use

Run from the repository root:

```console
python tools/setup_secrets.py local
pio run -d local -e c3
```

Read the [build, USB flashing and OTA guide](../docs/BUILD_FLASH.md) before flashing. The generated `src/secrets.h` and `.pio/build/c3/firmware.bin` contain your configuration and must remain private. Wi-Fi can be provisioned through the initial setup hotspot.

See [DNS and blocklists](../docs/USAGE.md), [known limitations](../docs/KNOWN_ISSUES.md), [security](../SECURITY.md) and [contributing](../CONTRIBUTING.md). DNS filtering cannot revoke cached answers/connections, filter HTTPS URL paths or block clients that bypass this resolver. The shared runtime is aligned, but each edition still requires its own device/load validation.

MIT License; existing copyright and third-party notices remain. See [LICENSE](LICENSE) and [third-party notices](../THIRD_PARTY_NOTICES.md).
