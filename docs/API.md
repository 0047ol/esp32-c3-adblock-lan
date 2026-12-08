# JSON data endpoints (`local-data` / `data-only`)

[简体中文](API_CN.md) · [Project](../README.md)

The ESP32 provides HTTP endpoints on port 80 without a separate server or database. Sign in to create an endpoint and select its data source. No production datasets are preinstalled.

## Create and read

Public URL: `/data/{name}`. The path name is 1–32 lowercase letters, digits, hyphens or underscores and starts with a letter or digit. Display names allow up to 24 characters / 96 UTF-8 bytes. Duplicate names or paths are rejected. Changing the path invalidates its old URL. Each endpoint is enabled independently; disabling returns 404 but retains its saved data.

```console
curl -i http://DEVICE_IP/data/config
```

Public GET and read OPTIONS need no login. Management, catalog access and editing require authentication. The old `/data.json` and `/api/data` return 404.

Keep the complete response ETag, including quotes, and send it in `If-None-Match` on later reads. An unchanged document returns 304. Start with 5–30 second read intervals, cache locally, stagger clients and use timeouts/backoff. Repeated 100 KiB downloads are expensive for this hardware.

## Three sources

| Source | Writes | Management behavior |
| --- | --- | --- |
| Manual | Explicit administrator save | Edit, format, minify and reload |
| Remote fetch | Scheduled HTTP(S) GET | Configure URL/interval and fetch now |
| POST reports | External programs with endpoint-specific API key | Merge computer records by ID |

Clicking a source tab asks for confirmation and immediately persists the mode. Opening an endpoint selects its actual device mode. Only the active mode runs; inactive URLs/keys are retained for reuse. Switching does not clear the document. A successful source update may replace it; failed fetches retain previous data.

Manual writes require the device mode to be `manual`. ETags / `If-Match` protect concurrent edits. A 409/412 conflict retains the browser draft; check the latest mode/data instead of disabling concurrency checks. Formatting and minifying change only the draft until Save data is clicked. Minification preserves original number text, large integers and string escapes.

## POST reports

1. Create an endpoint, for example `computers`.
2. In manual mode, save `[]`. New endpoints start as `{}`, which also needs this initialization. Export and convert any existing non-report document first.
3. Switch to POST reports and configure a unique random key of 16–128 printable ASCII characters, codes 33–126, with no whitespace. Do not reuse the Wi-Fi or management password.
4. Send `POST /data/computers/report` with `Content-Type: application/json`, `X-API-Key` and an accurate `Content-Length`. Chunked request bodies are unsupported.

```json
{"id":18,"path":"E:/data/","doctors":["Alice","Bob"]}
```

From `local-data/`, using the supplied example file and replacing the placeholders:

```console
curl -i --connect-timeout 5 --max-time 20 -X POST "http://DEVICE_IP/data/computers/report" -H "Content-Type: application/json" -H "X-API-Key: YOUR_PRIVATE_API_KEY" --data-binary @examples/report.json
```

curl calculates Content-Length for the file. Real applications should read secrets from private configuration, not public scripts or logs. Plain HTTP does not encrypt the key or prevent eavesdropping/replay.

| Field | Requirement |
| --- | --- |
| `id` | Integer 1–4,294,967,295. Not a string, zero or fraction. Assign stable, unique IDs; new computers are allowed, not limited to 1–17. Maximum 256 records per endpoint. |
| `path` | Drive-letter absolute path such as `E:/data/` or JSON-escaped `E:\\data\\`, maximum 1,024 UTF-8 bytes. Arbitrary URLs and Linux paths are not accepted by this report schema. |
| `doctors` | This computer's **complete current list**, up to 1,024 nonempty names, each at most 1,024 UTF-8 bytes. `[]` clears its list while retaining the computer record. |

The top-level object contains exactly these three fields. Arrays of reports, duplicate fields and unknown fields are rejected. The same ID replaces its entire record; a new ID appends a record. Other computers are retained. Multiple writers to one ID must coordinate externally: the last successful report wins, without business-level version merging. Reads return the complete record array.

| Status | Meaning / action |
| --- | --- |
| 204 | Accepted, including unchanged content; retain the returned ETag |
| 400 | Invalid/incomplete body or fields; fix the request |
| 401 | Wrong endpoint API key |
| 404 | Missing/disabled endpoint or not in POST mode |
| 409 | Existing report array invalid, duplicate IDs or 256-record limit; export and repair |
| 413 | Request/merged document exceeds the endpoint `maxBytes`, or invalid length |
| 415 | Use `application/json` |
| 507 | Insufficient storage or write failure; previous document retained |

## Capacity and write cost

`local-data`: 32 endpoints, 102,400 bytes (100 KiB) each. `data-only`: 64 endpoints, 262,144 bytes (256 KiB) each. The limit includes merged reports. All documents share 1,376,256 bytes of LittleFS with configuration, staging files and any retained blocklist. Updates need room for the complete new body plus reserve space. The slot count times the per-document limit is **not guaranteed total capacity**.

Parsing and merging use bounded buffers; the complete catalog is not retained in RAM. Released older builds stage every report in Flash, even when unchanged.

**Unreleased optimization candidate, 2026-12-08:** reports up to 2,048 bytes use one fixed 2 KiB workspace. Semantically unchanged small reports write no Flash bytes; changed reports still atomically save the merged document. Larger reports retain the streaming incoming-file path. The existing 3,072-byte span workspace remembers only the most recently validated catalog, plus small ID/ETag/length metadata; restart, another endpoint or changed content forces a rescan. No complete catalog or API key cache is added. Authentication, HTTP 204 semantics, field and capacity limits remain unchanged. This source candidate is not a delivered stable firmware. Treat the device as a small embedded service, not a high-frequency database or queue.

Report changes rather than repeatedly writing identical data. Stagger clients, use retry backoff with jitter, and avoid immediate multithreaded retries after timeouts. Fixed throughput or long-term stability under 17-client mixed DNS/read/POST load is not guaranteed; see [known issues](KNOWN_ISSUES.md).
# Standalone data edition

The same protocol is available in `data-only`, with 64 endpoints and a maximum request/stored/merged document of 262,144 bytes (256 KiB). The DNS + data edition retains 32 / 102,400 bytes. Both share a 1,376,256-byte filesystem per device; replacement space and an 8 KiB reserve are required. Released older POST handlers, and candidate reports over 2 KiB, also need an incoming temporary file. Per-report field and 256-computer limits do not change. Query `/api/datasets` with management authentication for the actual `limit` and `maxBytes`. Default access is `http://c3data.local/data/{name}`; saved hostnames take precedence. See [setup and downgrade limits](../data-only/README.md).

The unreleased candidate packs merged POST output into bounded 512-byte writes, retaining live space checks, stored-file validation and atomic commits. Capacity and durable-204 semantics are unchanged; hardware stability acceptance has not passed.

Unreleased candidate: if all body streams are busy, public GET returns HTTP 503, `{"error":"read_capacity_busy"}` and `Retry-After: 1`. Keep the last valid data. Clients that retry should stagger their next request. Acceptance uses no retries and counts 503 as a failure.
