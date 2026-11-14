# DNS filtering and dashboard

[简体中文](USAGE_CN.md) · [Build and flash](BUILD_FLASH.md)

Point a test client's DNS at the ESP32's reserved LAN IP, then configure your router's DHCP DNS if the test succeeds. This is a DNS server, not a router, proxy or firewall. Avoid an upstream loop: a router that already forwards DNS to the ESP32 must not also be used as the ESP32's upstream.

## Dashboard and languages

Both editions include the redesigned dashboard, automatic light/dark theme, mobile layouts, hardware status cards and persistent operation feedback. Chinese is selected for a Chinese browser; other browser languages default to English. Login, dashboard and Wi-Fi setup automatically detect the first preferred browser language on page load: Chinese language variants use Simplified Chinese, other languages use English. There is no language button or saved preference. This does not extend authentication lifetime or write to ESP32 Flash.

The logout icon is immediately to the right of connection status on desktop and phones; its tooltip and accessible name describe the action. Endpoint names, client names, paths and JSON values are user data and are not translated. Both password-only login and Wi-Fi setup support English.

## Rules and compact blocklists

- A custom rule such as `example.com` covers the base domain and its subdomains. `*.example.com` covers subdomains only. Up to 200 custom rules are stored separately from the public blocklist.
- Search, select all matching rows and delete selected rules, or add multiple domains at once. Invalid batches fail without partially applying the change.
- The public blocklist stores sorted, deduplicated 5-byte little-endian FNV40 hashes. Flash lookup and a bounded cache avoid keeping a plain-text domain list in RAM.
- Import BIN, TXT/hosts or supported JSON. Text sources are converted to BIN; the original text is not retained. Conversion needs temporary filesystem space.
- Upload and automatic download maintain **one public blocklist**. The last successful import replaces it; sources are not merged. Selecting a source opens its form; saving applies it. Uploading disables automatic updates. Failed imports retain the previous list.
- Automatic HTTP(S) downloads accept a domain array or common `domains`, `rules`, `list`, `data` fields. Specify a field path for nested structures. Use BIN explicitly for binary URLs without a `.bin` suffix. Responses must not be gzip-compressed.

The public blocklist checker tests hash membership, not the final filtering decision. Client allowlisting, the filtering switch and custom rules can change that decision. There is no plain-text public-domain browser.

## Clients, filtering and hardware

Clients support names, search and batch bans. A ban blocks DNS queries handled by this server, not all network traffic. Client bans are inactive when filtering is disabled. Both editions support per-device allowlisting: queries still traverse the ESP32 but bypass domain filtering. Ban and allowlist states are mutually exclusive; adding either removes the other. Each list supports up to 32 IPs. Reserve DHCP addresses to keep IP-based access rules attached to the intended device.

The filtering switch persists across restarts. Disabling it continues normal DNS forwarding. CPU usage is a sampled estimate; memory percentage refers to allocatable heap, not all physical SRAM. Storage is shared with blocklists, configuration and data. Signal and temperature colors are approximate operational indicators.

Client statistics cover the current startup. A missing MAC is displayed as Unknown; a displayed client does not prove it is currently connected.

## Why a blocked site can still open

DNS filtering cannot inspect HTTPS URL paths, terminate an established connection, or remove a browser's DNS cache. Clients can also bypass it using DoH, private DNS, another IPv4/IPv6 DNS server or a literal IP address. A secondary DNS is not guaranteed to be used only after the primary fails.

Check the exact hostname with `nslookup HOSTNAME DEVICE_IP`. Then verify the client's actual DNS configuration, browser secure-DNS settings and cached connections. Rule changes apply to subsequent DNS queries through the ESP32; there is no guaranteed fixed delay for cached applications.

These limits apply to both editions. See [known issues](KNOWN_ISSUES.md), [security](../SECURITY.md) and the [data API](API.md).
