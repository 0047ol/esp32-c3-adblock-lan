# ESP32-C3 AdBlock · LAN DNS and JSON endpoints

**Data-only 2026.12.09-data.5** reserves 544 KiB for atomic updates. The 40 GET/s load target remains unverified.

[简体中文](README.zh-CN.md) · English

An ESP32-C3 LAN DNS filtering project derived from [M-Abozaid/esp32-c3-adblock](https://github.com/M-Abozaid/esp32-c3-adblock). It retains compact hashed blocklists, Flash lookup and bounded caches, and adds a responsive bilingual dashboard, custom rules, client management and an optional JSON data service.

Three independently buildable Arduino / PlatformIO projects target a 4 MiB ESP32-C3 without PSRAM. This is not a native ESP-IDF CMake project.

This development candidate has not passed hardware performance acceptance. Shared HTTP fixes apply to all three editions; JSON optimizations apply to both data editions. It is not a stable firmware release.

## Choose an edition

| Feature | `local` · Local DNS | `local-data` · DNS + data | `data-only` · LAN data |
| --- | --- | --- | --- |
| Candidate source | `2026.12.09-local.1` | `2026.12.09.3` | `2026.12.09-data.3` |
| DNS filtering / blocklists / client controls | Yes | Yes | Removed |
| Chinese / English, automatic theme, hardware status | Yes | Yes | Yes |
| JSON endpoints | No | 32 × up to 100 KiB, shared storage | 64 × up to 256 KiB, shared storage |
| Data sources | — | Manual / remote fetch / authenticated POST | Same |
| Password login / tab session / logout | Yes | Yes | Yes |
| Wi-Fi, static IP with rollback, custom mDNS, OTA | Yes | Yes | Yes |
| Default hostname | `c3adblock.local` | `c3adblock.local` | `c3data.local` |

The new [data-only edition](data-only/README.md) removes the DNS server, filtering state, blocklist storage/indexes and client management. Its provisioning hotspot is `C3-Data-XXXX`; manually open `http://192.168.4.1/`. The original two editions remain available. Use `python tools/setup_secrets.py data-only` and `pio run -d data-only -e c3`; data-only clients need no DNS configuration changes. [Offline preview](data-only/demo.html).

The DNS/client/authentication/HTTP code is now aligned. The DNS-only edition does not compile the JSON service. Export user data and back up before changing editions or partitions. Builds and short load trials do not establish long-term stability.

## Improvements to the Local DNS edition

`local` includes the redesigned card dashboard, light/dark theme, responsive layouts, CPU/heap/storage indicators, clearer filter controls, persistent client notes, search/bulk actions and wildcard rules. Blocklist import validates input, converts text/JSON to compact BIN, and retains the previous list on failure. Batch changes commit atomically; small-list index construction avoids redundant Flash reads. See the [full Local DNS description](local/README.md).

## Screenshots

Synthetic demo data only. Chinese and English, desktop and phone views are included; no real device addresses, credentials or user documents are shown.

| Local DNS | DNS + data |
| --- | --- |
| ![Local DNS desktop](docs/images/local-en-desktop.png) | ![DNS and data desktop](docs/images/local-data-en-desktop.png) |
| [Phone](docs/images/local-en-mobile.png) · [Chinese](docs/images/local-zh-desktop.png) | [Phone](docs/images/local-data-en-mobile.png) · [Chinese](docs/images/local-data-zh-desktop.png) |

Download and open [local/demo.html](local/demo.html) or [local-data/demo.html](local-data/demo.html) in a browser for the offline simulation. GitHub displays HTML source; download the file to interact. Language is detected from the browser at page load; user documents and configuration inputs are not translated.

Standalone data: [desktop screenshot](docs/images/data-only-en-desktop.png) · [phone screenshot](docs/images/data-only-en-mobile.png) · [interactive preview](data-only/demo.html).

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

Both data editions stream JSON to LittleFS. The 32 DNS + data slots or 64 data-only slots share **1,376,256 bytes** with configuration, staging files and any retained blocklist. Slot count times the per-document maximum is not guaranteed total capacity. In this unreleased candidate, unchanged reports up to 2 KiB avoid Flash writes; larger reports still stage a temporary file. Cache reads, reduce write frequency and back off on errors.

**Stability:** mixed traffic has produced brownout/power-on resets, including a brownout in the data-only trial; the underlying cause remains unresolved, with anomalies also observed in minimal network firmware. None of the three editions is certified for continuous or critical workloads. See [known issues](docs/KNOWN_ISSUES.md).

## License and publication

MIT, preserving `Copyright (c) 2026 zed`. See [LICENSE](LICENSE); SDKs, tools and subscribed blocklists retain their own licenses.

This source tree excludes real passwords, Wi-Fi credentials, Flash/NVS backups, user JSON, databases, raw field logs and old binaries. Your locally compiled firmware can embed secrets; do not publish it as a universal release. Keep private workspaces, backups and `secrets.h` out of Git.
