# Known issues and verification limits

[简体中文](KNOWN_ISSUES_CN.md)

- High-load resets remain unresolved. Mixed DNS, JSON reads and POST reports produced brownout/power-on resets during earlier device tests. A minimal networking firmware also had failures. Hardware, USB supply, Wi-Fi conditions and lower-level software have not been conclusively separated. Do not interpret a UI improvement or successful build as a stability fix.
- Neither edition has a blanket long-term stability guarantee. The data edition includes newer cooperative HTTP scheduling and validation fixes. The older DNS-only branch has not received every one of those changes and is not established as more stable by comparison.
- DNS filtering does not provide immediate URL/connection blocking. Caches, encrypted DNS, alternate IPv4/IPv6 DNS and direct IP access may bypass it. A banned device can still use network services that do not require this DNS server.
- The DNS-only edition defaults to one Quad9 upstream, which may be unreachable in some regions. Its upstream can be changed at build time. The data edition retries multiple regional/international resolvers, but no provider is globally reachable on every network.
- HTTP management and API keys are unencrypted. Use a trusted LAN; do not expose port 80 directly to the Internet. Browser-restored tabs may restore sessionStorage. Closing a tab does not guarantee immediate revocation of the server-side token.
- JSON, blocklists, configuration and staging files share limited Flash. The per-document limit does not promise space for every endpoint at that limit. POST requests incur Flash writes even when data is unchanged.
- Cross-edition changes, downgrades and partition migrations can affect configuration/data compatibility. Keep a verified private Flash backup and export important data first. Application-only OTA cannot change partition layouts.
- UI translations run in the browser. User-controlled endpoint names, client names and JSON values keep their original language. Diagnostic API text or an unexpected device error may retain its original wording; status codes remain the authoritative result. The browser's Basic Auth and file-picker dialogs use the browser/OS language.

The language update is verified with local browser previews, host tests and ESP32-C3 compilation. It does not itself verify hardware OTA, power-loss recovery, provisioning on a physical board, or days of sustained traffic. Detailed published validation is in [VALIDATION_CN.md](VALIDATION_CN.md).
