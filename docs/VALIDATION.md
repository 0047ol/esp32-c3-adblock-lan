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


## 2026-12-08 Final standalone data revision .2

This supersedes the same-day .1 capacity/resource measurements. `2026.12.08-data.2` supports 64 endpoints and 262,144-byte (256 KiB) request/stored/merged documents. The original two editions and their binaries remain unchanged; DNS + data retains 32 / 100 KiB. All documents and staging files share 1,376,256 bytes, with an 8 KiB reserve. POST also needs incoming-report staging space. This is not 64 × 256 KiB guaranteed storage.

Static RAM is 60,540 B, down 29,672 B (32.89%) from DNS + data. Private application Flash is 1,137,336 B (56,044 B less); private/public BIN sizes are 1,181,680 / 1,181,888 B. Private/public C3 builds, 28 host tests including a separately rerun SDK parser check, 12 root checks, 6 Node tests and 16 browser groups pass. Host cases include 32/64 slots, 256 KiB documents, a legal >100 KiB report and merged overflow retaining prior data.

The authorized ESP32-C3 was fully backed up. Application-only programming/readback preserved all bytes outside the application. On-device exact 4/100/256 KiB write/read, invalid/over-limit/stale-ETag retention, 64 × 4 KiB endpoints and slot-65 rejection passed. Sequential 17-ID merge/replacement passed earlier; one 17-way POST+GET trial succeeded only 26/51 times. Brownout reset evidence (9/15) and large-report disconnects also occurred after repositioning the device. DNS removal does not establish a stability fix. This remains a diagnostic prerelease; long-term load, OTA and power-loss acceptance have not passed. Updated comparison outcomes belong to the final device report.

Before downgrading to DNS + data, export and reduce to ≤32 endpoints and ≤100 KiB each. Saved hostnames take precedence over c3data.local. The C3-Data-XXXX provisioning AP requires manually opening 192.168.4.1. Public GET and authenticated management/report boundaries remain unchanged.


## 2026-12-08 Stability regression: final publication paused

Controlled same-board 17-way POST+GET trials succeeded 41/51 on the old DNS+data image and 5/51 on standalone data .2. A one-tick receive handoff scored 43/51 and 41/51; another four-worker trial scored 35/51. Sequential requests also failed. None establishes a stability fix. One TCP metadata trace shows the handshake completing but request data remaining unacknowledged before the server closes after about five seconds; its root cause remains unresolved. Standalone .3 and DNS+data 2026.12.08.1 source changes are unreleased candidates; release binaries have not been replaced with them. Final publication is paused. Earlier same-day "final .2" headings describe a superseded stage, not acceptance.


## 2026-12-08 Performance candidate, not acceptance

Ready-first bounded connection dispatch is shared by all three editions. Both data editions reuse the existing span workspace and receive reports up to 2 KiB in one fixed buffer; unchanged small reports write zero Flash bytes. Larger reports retain streaming staging. A host 17-record update reads 52,236 B cold versus 34,530 B warm, with identical output and failure retention. All three C3 builds and host suites (30 / 36 / 30), plus 12 root tests, pass.

Same-board normal candidate trials completed 47/51 and 31/51 operations; the repeat recorded brownout 9/15. Successful-operation median latency in the 47/51 trial was 14.047 s versus the earlier old baseline's 4.813 s. A new old-baseline repeat completed 6/51 and reset with 1/1; unstable conditions prevent a superiority claim. Three silent sockets caused 1/5 ready reads to pass on the old baseline versus 5/5 (0.063?0.203 s) with the candidate. This validates one scheduling case, not overall capacity. Radio/MTU/power experiments were not adopted. Final binary publication remains paused; source candidates are unreleased and high-load acceptance has not passed.

## 2026-12-08 packed report writes: unaccepted candidate

The standalone edition must exceed the old edition under equal workloads; capacity and lower static RAM alone do not pass performance acceptance. The POST+GET comparisons did not inject DNS traffic into the older edition.

A bounded 512-byte report writer packs record boundaries and separators. For the same 16,714-byte output, host measurements reduced live filesystem-space queries from 68 to 34. Each flush retains the current-space and short-write guards; full stored-file validation, ETags and atomic replacement remain. Output bytes are unchanged. This is not evidence of doubled throughput.

Candidate versions are data-only 2026.12.08-data.6, local-data 2026.12.08.4 and local 2026.12.08-local.1. Corrected host suites pass 30/36 tests for the data editions with no skips; shared root checks pass 12 tests. Hardware acceptance is still pending. Normal predecessor runs completed 47/51 and 31/51 operations, with higher latency than the earlier 41/51 baseline and a brownout in the repeat. A diagnostic timing build completed 14/51 and reset; its logging is removed. Do not cherry-pick the later 6/51 baseline reset to claim superiority. No stable firmware Release is promoted.

Latest hardware follow-up: normal .6 completed 0/51 mixed POST+GET operations and became unreachable until tool recovery. Final firmware publication remains paused. Fewer filesystem-space queries did not establish a whole-device improvement.

## 2026-12-09: public reads remain an unaccepted candidate

The data editions send public response bodies in bounded concurrent streams and preserve ETags and coherent file replacement. Busy reads return HTTP 503 (`read_capacity_busy`, `Retry-After: 1`); this counts as a failed request. Idle catalogs are checked at most four times per second, with an earlier check for known remote deadlines. All editions share the request-header improvement.

On one board and LAN at 40 new connections/s, 16 of 888 attempted requests met the one-second full-body deadline on the old DNS + data edition, versus 17 of 823 on the preceding data-only candidate before stopping. Neither passed. The candidate recorded a new brownout reset. A 60-second host loopback control passed all 2,400 requests; it does not validate the device. A separate SDK HTTP server with memory-only responses and no application services also recorded a brownout under light traffic. No passing ten-minute device run or stable firmware update.

On the latest standalone candidate, five of six low-rate preflight reads finished within one second; one timed out before the response headers. The gate stopped the run before 40 requests/s or the ten-minute test.

A subsequent full-load run on the ordinary standalone candidate returned 25 correct responses from 720 connection attempts, with four meeting the deadline and a recorded brownout. A separate experimental two-document cache on the board completed all 2,400 reads over its internal TCP loopback in 60 seconds, with a maximum of 45.171 ms. Over the original LAN the same experimental image completed 30 of 528 attempts, with nine on time. Both LAN runs stopped after five seconds without a complete response. The ten-minute acceptance run is pending. The cache remains experimental.
