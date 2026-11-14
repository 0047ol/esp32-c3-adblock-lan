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
