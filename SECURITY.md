# Security

[简体中文](SECURITY_CN.md)

Use only on a trusted LAN. Do not expose UDP 53, HTTP management or OTA directly to the Internet. Use a controlled VPN for access across networks.

- Generate unique management, ArduinoOTA and endpoint POST keys. Run `tools/setup_secrets.py`; the template has no safe shared deployment password.
- Never commit `secrets.h`, local overrides, `.env`, private keys, Flash/NVS dumps, BIN/ELF images, filesystem images, user JSON, databases or raw diagnostics. Secrets may survive in old firmware, Git history, caches and backups. Rotate leaked credentials; deleting a working file is insufficient.
- GET `/data/{name}` is public. POST keys protect reports, not reads. Do not store patient data, account credentials or other sensitive documents here.
- HTTP Basic, sessions and API keys are unencrypted over HTTP. POST keys provide no signature, timestamp or replay protection. Remote HTTPS JSON fetch currently does not validate certificates.
- Provision Wi-Fi in a controlled environment. Do not publish private server addresses, token-bearing URLs, Wi-Fi names or real device screenshots.
- Run `python tools/check_public_tree.py .` on a clean publication tree, then review staged/ignored files. Automated scanning cannot recognize every secret. Screenshots must be reviewed separately; the scanner checks file placement/format, not pixels.

No dedicated private vulnerability mailbox is currently specified. Do not post exploitable sensitive details in public issues. Contact the maintainer through a published private channel, or GitHub private vulnerability reporting if enabled.
