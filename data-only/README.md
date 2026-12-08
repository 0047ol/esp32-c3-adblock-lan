# C3 Data · LAN JSON endpoints

Standalone ESP32-C3 data service extracted from `local-data`. No LAN DNS listener, DNS proxy, domain filtering, blocklists, client bans or allowlists. The original `local` and `local-data` projects remain available.

- Up to 64 independently named, enabled or disabled JSON endpoints, 256 KiB per document.
- Per-endpoint manual editing, remote HTTP/HTTPS downloads or API-key authenticated POST reports. Switching modes requires confirmation and preserves the current document.
- Public `GET /data/{name}`, conditional reads with ETag, and read-only CORS/OPTIONS. Management and writes require authentication; reports use their endpoint's API key.
- Password-only login, per-tab sessionStorage, logout, ETag conflict protection, draft protection, JSON format/minify without rewriting numbers, and failure recovery.
- Automatic Chinese/English and light/dark theme, responsive dashboard, CPU/heap/storage status, Wi-Fi provisioning, optional static IPv4, custom mDNS hostname and OTA.

## Build and access

From the repository root:

```sh
python tools/setup_secrets.py data-only
pio run -d data-only -e c3
```

Keep `data-only/src/secrets.h` private. The setup tool generates unique management/ArduinoOTA passwords and never overwrites existing credentials. Empty Wi-Fi settings enable the open provisioning hotspot `C3-Data-XXXX`. Connect and **manually open `http://192.168.4.1/`**; this edition deliberately has no captive-portal DNS server. After provisioning, use the assigned IP or `http://c3data.local/`. Existing saved hostnames/IP settings survive an application update and take precedence over defaults. `.local` depends on client and multicast support; a reserved/static address is preferable for automated clients.

Static IP changes must be confirmed in the new dashboard within 120 seconds or settings roll back. Outbound DNS settings resolve the device's own download URLs; they do not turn this edition into a DNS server. mDNS advertises the management/data hostname only.

See [build/USB/OTA](../docs/BUILD_FLASH.md) and [API reference](../docs/API.md). Replace `local-data` with `data-only` in build commands. Flash **only the application** when partitions match; never upload a filesystem or erase real data for a routine update. A matching `data-only.bin` is an application/OTA image, not a full-flash image. Back up before changing editions.

## API

Create an endpoint in the dashboard, e.g. path `config`, then read:

```sh
curl http://c3data.local/data/config
curl -H 'If-None-Match: "your-etag"' http://c3data.local/data/config
```

For a report endpoint, first save a computer directory array such as `[]` in manual mode, switch to POST, set a unique key of 16–128 bytes and save settings. Then:

```sh
curl -X POST http://c3data.local/data/doctors/report \
  -H 'Content-Type: application/json' \
  -H 'X-API-Key: REPLACE_WITH_YOUR_ENDPOINT_KEY' \
  --data '{"id":1,"path":"E:\\","doctors":["Example"]}'
```

`id` is a stable positive uint32 (1–4294967295); each report replaces that computer's complete `doctors` list and preserves other computers. At most 256 computers per endpoint, also subject to the document size limit. For remote mode, provide a JSON URL and interval; a successful fetch replaces the whole document, while a failed fetch keeps the previous version. Disabled endpoints return 404 and suspend remote updates/reports. The old `/data.json` and `/api/data` paths remain unavailable.

## Storage and operational limits

All documents/settings share **1,376,256 bytes of LittleFS**. Updates need temporary space for a complete replacement plus reserve; 64 × 256 KiB is not guaranteed. Documents stream through bounded buffers, rather than residing entirely in RAM. Identical POSTs still write a temporary report file. Cache reads, use `If-None-Match`, reduce write frequency and retry errors with backoff. HTTP work is cooperative but served by one MCU, not 64 parallel workers. The existing HTTPS downloader does not verify certificates; use a trusted network/source. HTTP management, public JSON and API keys are not encrypted in transit; do not expose the board directly to the Internet.

Switching from `local-data` with matching partitions preserves existing JSON/source/NVS files. Old DNS configuration files remain untouched on Flash for a possible return to the previous edition; this firmware neither loads nor updates them. It does not automatically migrate or clear data. Changing edition does **not** establish that historical board resets or long-term load issues are fixed. This release has host/browser/build validation only unless a separate device report says otherwise.

Open [demo.html](demo.html) locally for an offline preview. All demo data is synthetic; the preview never contacts the board or remote URL. MIT; existing upstream copyright and dependency licenses remain in force.

Capacity is an upper bound, not guaranteed throughput. Application partitions and LittleFS remain unchanged. Keep room for the complete new body plus at least 8 KiB; POST also temporarily holds the incoming report and merged document. A 256 KiB single-document update can require roughly 512 KiB plus reserve alongside the old data. Avoid filling Flash; small 3–4 KiB documents remain preferable.

**Returning to DNS + data:** first export data, reduce the catalog to at most 32 endpoints and every document to at most 100 KiB. Otherwise the older firmware may reject the catalog or disable oversized documents. A full backup is required before migration; switching firmware does not automatically resize or delete user data.
