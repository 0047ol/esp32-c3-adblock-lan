# Attribution and third-party licenses

[简体中文](THIRD_PARTY_NOTICES_CN.md)

## Application

Derived from [M-Abozaid/esp32-c3-adblock](https://github.com/M-Abozaid/esp32-c3-adblock). Both local editions include the MIT License with `Copyright (c) 2026 zed`. That notice is preserved; the maintainer does not replace upstream authorship. New application modifications are also MIT.

Attribution is based on the LICENSE files in the existing local project/archive, rather than a fresh audit of upstream HEAD. Preserve any additional per-file notices when incorporating upstream changes.

## Dependencies

| Component | Pinned / used version | License scope |
| --- | --- | --- |
| PlatformIO Espressif32 | 6.12.0 | Platform: Apache-2.0; individual tool packages retain their own licenses |
| Arduino core for ESP32 | 2.0.17 | Core and some libraries: LGPL-2.1-or-later; check individual files |
| ESP-IDF within Arduino SDK | 4.4.7 | Primarily Apache-2.0; third-party components have separate terms |
| WebServer Parsing.cpp | Pinned SDK input SHA | Copyright (c) 2015 Ivan Grokhotkov, LGPL-2.1-or-later; Hristo Gochkov modification credit preserved |

`local-data/tools/build_http_headers.py` adapts WebServer request-header reads in the local build directory while retaining copyright/license comments and multipart/raw handling. That LGPL-derived SDK file is not MIT application code. The adaptation script, helper header and exact SDK input validation are supplied for reproducibility.

Only application source is published, without SDK/compiler packages, generated modified Parsing.cpp or private firmware. If distributing binaries later, provide matching application source, SDK/modification sources, build instructions and applicable licenses, and satisfy relevant obligations such as modification/relinking under LGPL. The application MIT notice alone does not replace dependency obligations.

License texts: [LGPL 2.1](licenses/LGPL-2.1.txt), [Apache 2.0](licenses/Apache-2.0.txt). Individual component/file notices determine applicability.

## Lists and visual assets

Default subscription examples refer to StevenBlack/hosts and hagezi/dns-blocklists. Lists retain their original attribution, licenses and redistribution terms; this source tree contains synthetic examples, not real subscribed lists or user databases.

Screenshots are generated from this project's offline Demo with synthetic data. The UI requires no external CDN fonts, images or scripts. SDK/host-test dependencies are not relicensed by this application.
