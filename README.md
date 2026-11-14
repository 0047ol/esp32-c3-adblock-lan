# ESP32-C3 AdBlock · LAN DNS and JSON endpoints

[简体中文](README.zh-CN.md) · English

An ESP32-C3 LAN DNS filtering project derived from [M-Abozaid/esp32-c3-adblock](https://github.com/M-Abozaid/esp32-c3-adblock). It retains compact hashed blocklists, Flash lookup and bounded caches, and adds a responsive bilingual dashboard, custom rules, client management and an optional JSON data service.

Two independently buildable Arduino / PlatformIO projects target a 4 MiB ESP32-C3 without PSRAM. This is not a native ESP-IDF CMake project.

## Choose an edition

| Feature | `local` · Local DNS | `local-data` · DNS + data |
| --- | --- | --- |
| Source baseline | `2026.11.08-local.1` | `2026.11.13.1`, diagnostic |
| Chinese / English dashboard, automatic theme | Yes | Yes |
| Hardware status, responsive layout | Yes | Yes |
| Custom / wildcard rules, search and bulk actions | Yes | Yes |
| Client notes, search and bulk disable | Yes | Yes |
| Per-device filtering allowlist | No | Yes |
| Public BIN, TXT/hosts/JSON import, scheduled update | Yes | Yes |
| JSON endpoints | No | Up to 32, up to 100 KiB each; shared storage |
| Data sources | — | Manual / remote fetch / authenticated POST |
| Login | HTTP Basic: username + password | Password, per-tab sessionStorage, logout |
| Default upstream DNS | Single Quad9, build-time configurable | 10 addresses from AliDNS, DNSPod, 114, Cloudflare, Google, Quad9; retry/fallback |
| Newer HTTP scheduling fixes | Not merged | Included; mixed-load stability still unverified |

These editions have different maintenance histories. Cross-flashing does not guarantee compatible configuration/authentication/data; export user data and back up the device first. The 2026-11-14 UI update does not certify stability or update previously distributed binary files.

## Improvements to the Local DNS edition

`local` includes the redesigned card dashboard, light/dark theme, responsive layouts, CPU/heap/storage indicators, clearer filter controls, persistent client notes, search/bulk actions and wildcard rules. Blocklist import validates input, converts text/JSON to compact BIN, and retains the previous list on failure. Batch changes commit atomically; small-list index construction avoids redundant Flash reads. See the [full Local DNS description](local/README.md).

## Screenshots

Synthetic demo data only. Chinese and English, desktop and phone views are included; no real device addresses, credentials or user documents are shown.

| Local DNS | DNS + data |
| --- | --- |
| ![Local DNS desktop](docs/images/local-en-desktop.png) | ![DNS and data desktop](docs/images/local-data-en-desktop.png) |
| [Phone](docs/images/local-en-mobile.png) · [Chinese](docs/images/local-zh-desktop.png) | [Phone](docs/images/local-data-en-mobile.png) · [Chinese](docs/images/local-data-zh-desktop.png) |

Download and open [local/demo.html](local/demo.html) or [local-data/demo.html](local-data/demo.html) in a browser for the offline simulation. GitHub displays HTML source; download the file to interact. Language changes preserve user documents and configuration inputs; only UI text is translated.

## Quick start

1. Install VS Code with PlatformIO IDE, or PlatformIO Core CLI.
2. From the repository root, run `python tools/setup_secrets.py local-data` (use `local` for DNS only). This creates a missing `src/secrets.h` with unique management and ArduinoOTA passwords; it never overwrites an existing file.
3. Keep the generated passwords private. Wi-Fi fields may remain empty: connect to `C3-AdBlock-XXXX`, then visit `http://192.168.4.1` to provision it.
4. Run `pio run -d local-data -e c3`. Read the [build and flash guide](docs/BUILD_FLASH.md) before first USB flashing.
5. Point clients at the device's LAN DNS address; reserve its DHCP address in your router.

Guides: [Build / USB / OTA](docs/BUILD_FLASH.md), [DNS and blocklists](docs/USAGE.md), [JSON / POST API](docs/API.md), [known issues](docs/KNOWN_ISSUES.md), [security](SECURITY.md), [contributing](CONTRIBUTING.md), [third-party licenses](THIRD_PARTY_NOTICES.md), [validation](docs/VALIDATION.md).

## Design and limits

The public blocklist is sorted, deduplicated 5-byte little-endian FNV40 hashes, queried from Flash. Custom rules are independent. Manual import and scheduled downloads replace the same public list; they do not accumulate multiple lists. No plaintext public-domain browsing index is stored.

DNS filtering cannot inspect HTTPS paths or immediately terminate established connections. Client/browser caching, DoH/private DNS, IPv6 DNS and direct-IP access may bypass filtering. An unfiltered secondary DNS can also bypass it.

The data edition streams JSON to LittleFS. All 32 slots share **1,376,256 bytes** with blocklists/configuration and update temporary files; 32 × 100 KiB is not guaranteed. Even unchanged POST reports write a temporary file. Cache reads, reduce write frequency and back off on errors.

**Stability:** mixed DNS/read/POST load has produced brownout/power-on resets; the underlying cause remains unresolved, including anomalies with minimal network firmware. Neither edition is certified for continuous or critical workloads. See [known issues](docs/KNOWN_ISSUES.md).

## License and publication

MIT, preserving `Copyright (c) 2026 zed`. See [LICENSE](LICENSE); SDKs, tools and subscribed blocklists retain their own licenses.

This source tree excludes real passwords, Wi-Fi credentials, Flash/NVS backups, user JSON, databases, raw field logs and old binaries. Your locally compiled firmware can embed secrets; do not publish it as a universal release. Keep private workspaces, backups and `secrets.h` out of Git.
