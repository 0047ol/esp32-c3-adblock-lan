# Validation · 2026-11-14 bilingual UI and documentation

[简体中文](VALIDATION_CN.md)

Both editions were exported through the source allowlist, copied into a separate validation workspace and compiled using disposable random credentials. Original private configuration and existing release BINs were preserved. No board was connected, flashed or modified for this update.

| Check | Local DNS | DNS + data |
| --- | --- | --- |
| ESP32-C3 build | Pass | Pass |
| Static RAM | 79,908 B, unchanged | 90,044 B, unchanged |
| Application Flash | 1,105,452 B (+12,258 B) | 1,181,722 B (+21,984 B) |
| Application BIN | 1,148,320 B (+12,272 B) | 1,230,624 B (+22,000 B) |
| Dashboard gzip | 28,305 B | 47,211 B |
| Host tests | 18 passed | 30 passed |
| Production gzip / script syntax / demo isolation | 3 passed | 3 passed |

Sizes compare with the previous public-source builds on the same toolchain, using disposable credentials. These are not checksums of old private release images. No firmware binary is included in the public source update. The source baseline version remains unchanged; the documentation date identifies this UI revision.

The bilingual update changes UI sources, generated dashboard/login/setup headers and setup response text. DNS lookup, JSON persistence/merge, authentication rules and partition layouts are unchanged. Translations run in the browser. Static RAM is unchanged; increased program Flash and compressed HTTP page sizes are shown above. Setup HTML grows temporarily during provisioning; no extra persistent device configuration writes are added by language selection.

Browser validation covers both editions, Chinese/English and 390/768/1280px layouts, light/dark themes, no horizontal page overflow, preserved search/selection, preserved literal JSON drafts including large integers and escapes, preserved remote URL/interval inputs, actual generated login errors and Wi-Fi setup text. Eight reviewed screenshots come from sanitized offline Demos, with documentation-range IP addresses and synthetic MACs. User-provided text is deliberately left in its original language.

Local first-run issues included a transient native executable launch denial, an overly strict dictionary-substring test and browser test selectors/expected wording. The assertions/selectors were corrected where appropriate; final results are reported after reruns. Initial build discovery selected an uncached Windows profile; the build was stopped and rerun with the existing pinned PlatformIO core. No firmware behavior was changed to bypass these checks.

Tests do not establish hardware OTA, migration, long-term or mixed-load stability. Existing field resets remain unresolved. See [known issues](KNOWN_ISSUES.md). Private logs, credentials and binary build artifacts are excluded from publication. GitHub Actions reports the Linux build/regression status for the uploaded commit.
