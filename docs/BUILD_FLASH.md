# Build, flash and update

[简体中文](BUILD_FLASH_CN.md) · [Project](../README.md)

## Requirements

Use an ESP32-C3 with at least 4 MiB Flash and 2.4 GHz Wi-Fi. PSRAM is not required. These are Arduino / PlatformIO projects, not native ESP-IDF CMake projects.

Install VS Code with PlatformIO IDE and open either `local/` or `local-data/` as the project. Alternatively, install the CLI in a Python virtual environment:

```console
python -m venv .venv
```

Activate the environment, then run `python -m pip install platformio==6.2.0`. Alternatively use `.venv\Scripts\python -m pip install platformio==6.2.0` on Windows or `.venv/bin/python -m pip install platformio==6.2.0` on Linux/macOS. Use the same environment for `pio`, or invoke its Python with `-m platformio`.

The platform is pinned to `espressif32@6.12.0`, Arduino-ESP32 2.0.17 and ESP-IDF 4.4.7. The data edition verifies the SDK HTTP parser hash before generating its cooperative header-reader adaptation in the build directory. If the SDK hash changes, review the adaptation instead of disabling the check.

## Configure and build

From the repository root:

```console
python tools/setup_secrets.py local-data
pio run -d local-data -e c3
```

Replace `local-data` with `local` for the DNS-only edition. The configuration script creates a missing `src/secrets.h` with separate random web and ArduinoOTA passwords. It refuses to overwrite an existing file and never prints passwords. Open that file locally to record or change them. Wi-Fi may be left empty and configured through the first-boot hotspot.

Build output: `<edition>/.pio/build/c3/firmware.bin`. It contains your build configuration and passwords; do not publish it as a generic firmware download.

The dashboard, login and setup translations are generated during the build. Open `<edition>/demo.html` for the standalone simulated preview; regenerate it with `python <edition>/tools/build_demo.py` after editing the UI. Demo simulation is excluded from production firmware.

## First USB installation

Back up the board before migrating from another project. Identify the actual serial port; replace `COM_PORT` below. Linux commonly uses `/dev/ttyACM0`.

```console
pio device list
pio run -d local-data -e c3 -t upload --upload-port COM_PORT
pio device monitor --port COM_PORT --baud 115200
```

These commands write to the board. Close serial monitors before uploading. Use BOOT/RESET according to your board documentation if download mode is needed. Do not use erase-all as a routine fix.

| Partition | Offset | Size |
| --- | --- | --- |
| NVS | `0x9000` | `0x5000` |
| OTA metadata | `0xe000` | `0x2000` |
| app0 | `0x10000` | `0x150000` |
| app1 | `0x160000` | `0x150000` |
| LittleFS, label `spiffs` | `0x2b0000` | `0x150000` |

A normal PlatformIO Upload may write bootloader, partition table and application. This is suitable for initial installation, but is not a guarantee of preserving an existing OTA installation. Different old partition layouts can overlap the new layout. An application OTA does not migrate the partition table.

LittleFS is initialized automatically only when its partition is entirely erased (`0xff`). A nonempty partition that fails to mount is not automatically formatted. Routine use needs neither `uploadfs` nor a supplied filesystem image.

## Wi-Fi and first checks

When unconfigured, connect to `C3-AdBlock-XXXX` and open `http://192.168.4.1`. Choose your router network and save. Setup supports Chinese and English. After reconnecting, find the device IP in your router's DHCP list or serial output.

Open `http://DEVICE_IP/`. Both editions use password-only login with tab-scoped session storage and logout; scripts can still use Basic authentication. Login, dashboard and setup automatically follow the first preferred browser language at page load; Chinese variants use Simplified Chinese and other languages use English. No language preference is stored, and device configuration and JSON documents are not rewritten.

Reserve a DHCP address for the ESP32 and first test DNS on one client:

```console
nslookup example.com DEVICE_IP
```

Both editions retry ten regional/international upstream addresses. No provider is reachable on every network. An unfiltered secondary DNS on clients can bypass blocking.

## Application updates and OTA

For an installation with the same partition layout, use the authenticated web OTA card to upload the application `firmware.bin`. Do not upload an entire Flash backup, filesystem image, ZIP or bootloader. Wait for validation and restart, then verify the version and retained data.

ArduinoOTA is a separate wireless upload method using `OTA_PASS`; it does not use the web management password. Configure PlatformIO's OTA upload settings for the device IP if using that method. USB remains available independently of ArduinoOTA.

For a manual application-only USB update, determine the board identity, current OTA slot and correct offset first. Do not reuse historical offsets blindly. Preserve NVS, filesystem, user data and private restore backups.

Cross-edition downgrades and configuration migrations require additional review and backup. Functional tests and successful compilation do not establish long-term hardware stability. See [known issues](KNOWN_ISSUES.md).

## Public prebuilt assets

GitHub prerelease `local.bin` / `local-data.bin` are application images built from `secrets.example.h`: blank Wi-Fi, public web password `CHANGE_ME_WEB_PASSWORD` and ArduinoOTA password `CHANGE_ME_OTA_PASSWORD`. These are evaluation defaults for a trusted LAN. Generate unique credentials and compile for normal use. Installing them replaces compiled web/ArduinoOTA credentials, while compatible NVS Wi-Fi and filesystem data remain. Application OTA requires a compatible existing partition table. High-load resets remain unresolved; these are prereleases.

For DHCP/static IP settings and the two-minute confirmation/rollback flow, see [network setup](USAGE.md).
# Third project: standalone data

`data-only/` follows the same Arduino/PlatformIO, application OTA and partition-preservation steps below. Replace `local-data` in commands with `data-only`; use `data-only.bin`. Provision via `C3-Data-XXXX` and manually open `http://192.168.4.1/`; new devices default to `http://c3data.local/`. No client/router DNS changes are required. See [edition setup and compatibility](../data-only/README.md). Public binaries use the documented example passwords, separately from private local builds.

