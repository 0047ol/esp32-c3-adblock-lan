## 2026-11-16 · Custom LAN hostname and static IPv4 verification

Versions: `2026.11.16-local.1` / `2026.11.16.1`. Both editions add authenticated DHCP/static IPv4 and configurable `NAME.local`, with revision checks, restart, a two-minute confirmation window and rollback. mDNS requires client/multicast support; input validation cannot guarantee an address is unused. Endpoint paths and data do not change with the hostname.

Both private and independently configured public builds passed. Host tests: 29/34 with no skips; root: 11; Node: 6 per edition; responsive bilingual browser: 16 groups. One Windows temporary executable cleanup lock required a complete successful host rerun; it was not a firmware failure.

COM8 data-edition tests passed after a verified 4 MiB recovery backup and application-only flash: DHCP/static/DHCP transitions, custom hostname resolution and public reads of the existing endpoint, unchanged data hashes/settings, stale confirmation rejection, DNS and real unconfirmed two-minute rollback. Static testing retained the board's leased IP to avoid taking an unknown neighbour's address. DHCP and the original hostname were restored. Other boards were not touched. Real browser login/refresh/logout checks are recorded separately.

Compared with .14.3, static RAM increases 152/160 bytes and application Flash 12,198/12,504 bytes (local/data). The NVS record payload is 124 bytes plus NVS bookkeeping/alignment, written only on configuration transitions. Partitions and data limits are unchanged. Previous high-load/reset/OTA issues were not retested or claimed fixed. See the release commit's CI for public build results.

## 2026-11-16 · Static IPv4 with recovery

Both editions add DHCP/static IP settings and bounded authenticated writes. Save and restart, sign in at the new address, then explicitly confirm within two minutes. Timeout, reconnect failure or reset during the trial restores the previous confirmed network configuration. A 124-byte atomic NVS record preserves Wi-Fi credentials and filesystem data. No background Flash writes or DNS-path allocations are added. Previous sustained-load issues remain unresolved.

# Validation · 2026-11-14 automatic-language repair (.3)

[简体中文](VALIDATION_CN.md)

Versions: `2026.11.14-local.3` / `2026.11.14.3`. The same-window login → dashboard transition previously redeclared a global `const I18n`; separate-script parse checks and direct previews did not catch this. The localization runtime now uses a private scope and installs a fresh page-specific dictionary. Login, dashboard and Wi-Fi setup detect the browser's first preferred language at page load (Chinese variants → Simplified Chinese; others → English), ignore the old stored language preference and offer no manual switch. Logout is an accessible icon immediately to the right of connection status, including mobile.

38 real-browser groups pass: both editions, four browser locales, 320/390/768/1280-pixel previews; reproduction of the original exception; and actual generated login/dashboard HTML with mocked HTTP responses covering login, reload/session restore, logout, repeated login, and logout failure feedback. The HTTP backend is simulated here; this is not a board test. Eight sanitized screenshots were refreshed. Root parity/publication checks and six Node checks per edition also pass. ESP32-C3 builds succeed for private configurations and separately for public sample configurations. Host regression: 26 local and 31 data tests passed; the SDK parser test was rerun separately with the pinned framework path. Root checks: 11 passed. Linux CI results belong to the current published commit.

| Resource | Local DNS | DNS + data |
| --- | ---: | ---: |
| Static RAM | 80,804 B (unchanged) | 90,052 B (unchanged) |
| Private application Flash | 1,126,136 B (-1,856) | 1,180,876 B (-1,816) |
| Private BIN | 1,170,800 B (-1,856) | 1,230,112 B (-1,808) |
| Public application Flash | 1,126,342 B | 1,181,082 B |
| Public BIN | 1,171,008 B | 1,230,320 B |
| Public dashboard gzip | 32,453 B | 47,116 B |

DNS, JSON processing, authentication protocol, partitions, stored data and device settings are unchanged. No board was connected or flashed for this UI repair. It does not resolve or retest the previously observed load/OTA failures. Both editions remain diagnostic releases; prior measurements below remain historical evidence, not acceptance for this revision.

Public binaries use blank Wi-Fi and public example passwords `CHANGE_ME_WEB_PASSWORD` / `CHANGE_ME_OTA_PASSWORD`; local private release binaries retain original credentials and are never uploaded.

---

# Validation · 2026-11-14 shared runtime parity

[简体中文](VALIDATION_CN.md)

Versions: `2026.11.14-local.2` / `2026.11.14.2`. This supersedes the earlier translation-only stage. Both editions were built and tested separately; shared authentication, DNS and transport code has an additional parity regression. DNS-only does not compile the JSON service.

| Check | Local DNS | DNS + data |
| --- | ---: | ---: |
| Public-example ESP32-C3 build | Pass | Pass |
| Static RAM | 80,804 B | 90,052 B |
| Application Flash | 1,128,190 B | 1,182,890 B |
| Application BIN | 1,172,864 B | 1,232,128 B |
| Dashboard gzip | 32,589 B | 47,211 B |
| Host tests | 26 passed | 31 passed |
| Node checks | 3 passed | 3 passed |

Private-config builds use 1,127,992 / 1,182,692 B application Flash and 1,172,656 / 1,231,920 B BINs. Relative to the same-day bilingual source baseline on the same toolchain, local grows by 896 B static RAM, 22,540 B application Flash and 24,336 B BIN; data grows by 8 B, 970 B and 1,296 B respectively. Configuration string lengths affect image sizes and hashes. LittleFS remains 1,376,256 B.

Local gains per-client allowlisting, password-only login, tab sessions/logout, ten-resolver failover, bounded cooperative HTTP reads/writes and OTA scheduling. Both fix BIN exports bypassing cooperative writes, using a 512 B buffer. Data additionally avoids repeated filesystem probes for manual endpoints without source files, using existing Item padding and no extra persistent writes or in-memory URL/key cache. Host checks cover short reads/writes, truncation, a 2 MiB stream and 100 catalog reads without missing-source probes.

Sixteen browser groups cover both languages/editions, responsive layouts, light/dark themes, draft/search/selection retention and actual generated login/setup pages. Additional local allowlist/dialog checks pass. Eight screenshots use sanitized Demo data.

Authorized-board local login/logout, real DNS blocking/allowlist/ban transitions pass. Final BIN upload/export matches byte-for-byte in both editions. Both final web OTA connections were interrupted. The latest local 17-way short trial completed 37/43 HTTP requests and 234/272 DNS requests (33 timeouts, 5 SERVFAIL); sampled uptime did not regress, but error rates fail acceptance. Final local login reruns also timed out; the earlier same-version functional pass must not replace these failures. High-load stability FAILS: local 17-way HTTP plus DNS produced prolonged timeouts; data two-reader plus 10 DNS/s traffic produced a power-on reset, and 17 logical GET/POST/DNS clients again produced timeouts/resets, with brownout evidence in serial capture. About 140 KiB heap remained before one reset; this does not establish memory exhaustion or a definitive root cause. Successful reports retained other computer records; failed body transfers preserved old data. One load generator is not equivalent to 17 physical Wi-Fi clients.

**Both releases are diagnostic/prerelease, not a sustained-load certification.** Some slow-header and larger-body cases failed due to timeouts. Hardware OTA/final cleanup outcomes must be taken from the final device record; historical passes do not establish this trial passed. Watchdogs and brownout detection remain enabled.

Public release binaries are built separately from `secrets.example.h`, with blank Wi-Fi and public sample passwords `CHANGE_ME_WEB_PASSWORD` / `CHANGE_ME_OTA_PASSWORD`. Use only for trusted-LAN evaluation; configure unique credentials and build for regular use. Installing a public application image changes the compiled management/ArduinoOTA credentials. Private configuration, full Flash backups and raw field logs are excluded. Linux results are supplied by GitHub Actions for the actual published commit.


## 2026-12-08 Standalone LAN data edition

Added `data-only` (2026.12.08-data.1), removing DNS listeners/forwarding, filtering state, blocklists and client controls. JSON modes/protocol, bounded storage, authentication, Wi-Fi/static IP/mDNS, OTA and automatic language/theme remain. Limits remain 32 endpoints / 100 KiB each and 1,376,256-byte shared LittleFS. New defaults: c3data.local, C3-Data-XXXX; manually open 192.168.4.1 for provisioning. Original two editions remain unchanged. CI now builds three projects.

Private/public ESP32-C3 builds, 28 host, 12 root, 6 Node tests and 16 browser groups passed. Static RAM: 54,396 B, 35,816 B (39.7%) less than local-data; application Flash: 1,131,170 B, 62,210 B less. No board was flashed/tested in this task. Previous load/reset/OTA limitations remain; build/host/browser checks do not certify long-term stability. Screenshots contain synthetic data only.
