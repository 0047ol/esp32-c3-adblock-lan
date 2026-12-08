# 编译、烧录和更新

[English](BUILD_FLASH.md)


## 1. 准备环境

主目标为 ESP32-C3、4 MiB Flash、无需 PSRAM。设备须支持 2.4 GHz Wi-Fi。不同 USB 直插板的启动按键和串口接线可能不同，以板卡说明为准。

安装 VS Code 和 PlatformIO IDE 插件后，通过 **PlatformIO: Open Project** 打开 `local` 或 `local-data`；工作区根目录本身不是 PlatformIO 工程。也可在系统 Python 虚拟环境安装命令行工具：

```console
python -m venv .venv
.venv\Scripts\python -m pip install platformio==6.2.0
.venv\Scripts\python -m platformio --version
```

Linux/macOS 的虚拟环境入口为 `.venv/bin/python`。以下 `pio` 可替换为 `python -m platformio`；使用哪个 Python 安装，就用哪个 Python 运行。无需为构建单独安装原生 ESP-IDF 插件。

工程固定 `espressif32@6.12.0`，使用 Arduino-ESP32 2.0.17 / ESP-IDF 4.4.7；依赖首次构建时自动下载。数据接口版会校验 SDK WebServer 解析器 SHA，并在构建输出目录生成协作式请求头读取适配。SDK 内容变化将停止构建，不能直接删除校验或升级 SDK 绕过。

## 2. 创建本机配置

从仓库根目录运行：

```console
python tools/setup_secrets.py local-data
```

纯 DNS 版把参数改为 `local`。脚本生成随机的网页管理和 ArduinoOTA 密码，不在终端打印密码，且拒绝覆盖已有配置。用编辑器打开 `对应工程/src/secrets.h` 查看或修改。该文件被 Git 忽略。

- `WIFI_SSID` / `WIFI_PASS`：启动时的备用 Wi-Fi 配置，可留空；已保存的配网信息优先。
- `WEB_USER` / `WEB_PASS`：管理凭据。两版登录页面只输入密码，兼容脚本 Basic 认证仍使用用户名。
- `OTA_PASS`：电脑通过 ArduinoOTA 更新时的密码，与 Wi-Fi 和网页密码分开。USB 烧录不使用该密码，网页 OTA 使用网页管理认证。

也可复制 `src/secrets.example.h` 为 `src/secrets.h` 后手动填写。模板中的占位密码不是安全默认值，必须更换后再使用。凭据编入固件，修改后需要重新编译；源码 ZIP 不带任何已生成配置。

## 3. 编译与预览

在仓库根目录执行：

```console
pio run -d local -e c3
pio run -d local-data -e c3
```

只需要哪个版本就编译哪个。PlatformIO IDE 可在所打开工程的 **Project Tasks → c3 → General → Build** 执行同样操作。若命令找不到，使用 IDE 内的 PlatformIO Terminal。

输出 `对应工程/.pio/build/c3/firmware.bin` 是应用固件；`firmware.elf` 用于调试。两个版本输出路径不同，请勿混用。`esp32dev` 是另一个构建环境，不能把该环境固件刷给 ESP32-C3。

修改 UI 应编辑 `demo/` 下 HTML/CSS/JS；构建脚本自动生成 `src/page.h`。离线预览：

```console
python local-data/tools/build_demo.py
```

打开 `local-data/demo.html`；演示数据只在浏览器模拟，不是设备真实状态。

## 4. 首次 USB 烧录

先确认板卡为 ESP32-C3、Flash 容量至少 4 MiB，并确认真实串口。以下使用 `COM_PORT` 作为需替换的占位符；Linux 常见 `/dev/ttyACM0`。**以下操作会写入设备。**

```console
pio device list
pio run -d local-data -e c3 -t upload --upload-port COM_PORT
pio device monitor --port COM_PORT --baud 115200
```

IDE 对应 **c3 → Upload** 和 **Monitor**。串口被占用时先关闭其他监视器。无法进入下载模式时，根据板卡说明使用 BOOT/RESET，不能靠反复整片擦除处理。

首次迁移自其他工程：先制作并校验完整 Flash 私密备份，检查原分区表。本工程分区如下：

| 分区 | 偏移 | 大小 |
| --- | --- | --- |
| nvs | `0x9000` | `0x5000` |
| otadata | `0xe000` | `0x2000` |
| app0 | `0x10000` | `0x150000` |
| app1 | `0x160000` | `0x150000` |
| LittleFS（标签 spiffs） | `0x2b0000` | `0x150000` |

常规 PlatformIO Upload 会写引导程序、分区表和应用，适用于首次安装；对已有 OTA 设备不要把它当作保证保留全部状态的更新方式。若原分区布局不同，写新分区表可能让旧数据不可访问，也可能与旧分区重叠。确认备份后再决定迁移，不能直接 OTA 改变分区表。

启动时，固件只在文件系统分区全为 `0xff` 的情况下初始化 LittleFS。非空但无法挂载的分区不会自动格式化，需核对布局并人工迁移。正常使用无需 `uploadfs`，也不提供预置用户文件系统镜像。

## 5. 配网与验证

没有可用凭据时连接 `C3-AdBlock-XXXX`，打开 `http://192.168.4.1` 配网；此为设备配网热点固定地址。联网后通过串口或路由器 DHCP 列表找到实际 IP。

打开 `http://设备IP/` 登录。建议为开发板保留 DHCP 地址，再在测试终端中单独设置它为 DNS。验证示例：

```console
nslookup example.com DEVICE_IP
```

把 `DEVICE_IP` 换成设备真实地址。添加 `ads.example.com` 规则后用该域名查询，检查管理页计数；示例域名本身不代表真实广告服务。再验证未拦截域名的 A / AAAA 查询和上游可达性。

两版均使用多个公共 DNS 上游自动重试；仍需实测所在网络的 UDP 53 可达性。联网后可在 Wi-Fi 设置配置固定 IP，详情见 [网络设置](USAGE_CN.md)。

## 6. 后续更新与 OTA

优先使用管理页的固件更新功能上传所选工程生成的 `firmware.bin`。保持供电和网络，等待完成并重启，重新登录确认版本、DNS、规则和 JSON 数据。网页更新认证使用 `WEB_PASS`；不要上传 ZIP、ELF、完整 Flash、bootloader、分区表或 LittleFS 镜像。

需要 ArduinoOTA 时，可在对应工程新建被 Git 忽略的 `platformio.override.ini`，并将主配置的 `[platformio]` 加上 `extra_configs = platformio.override.ini`；此为本机配置：

```ini
[env:c3-ota]
extends = env:c3
upload_protocol = espota
upload_port = DEVICE_IP
upload_flags =
    --auth=YOUR_PRIVATE_OTA_PASSWORD
```

运行 `pio run -d local-data -e c3-ota -t upload`。只在可信局域网使用，不提交 override 文件；不要在分享日志时泄露密码。默认 USB 构建环境保持不变。

已有设备如果必须使用 USB 更新，只写应用，并先确认当前 OTA 槽及对应偏移。**不要把上表的 app0 地址固定用于所有后续更新**；不能确认时使用网页 OTA。日常更新禁止整片擦除、格式化或 `uploadfs`。跨版本或降级前导出原配置和正文；旧版本可能不识别新的来源设置文件。

编译通过只代表生成了目标文件。本次公开准备不连接板卡，实际刷写、长期运行、网络和供电仍须按硬件条件验证。

## 公开预编译附件

GitHub 预发布附件的 `local.bin` / `local-data.bin` 是应用镜像，使用 `secrets.example.h`，Wi-Fi 留空，网页密码为 `CHANGE_ME_WEB_PASSWORD`，ArduinoOTA 密码为 `CHANGE_ME_OTA_PASSWORD`。密码是公开示例，仅供可信局域网试用；正式使用请自行生成独立密码并编译。刷入该公共包会替换编译期网页/ArduinoOTA 密码，NVS Wi-Fi 与兼容文件系统数据不随应用包清除。应用 OTA 要求现有分区兼容。高负载复位问题未通过验收，附件标记为预发布。
# 第三个工程：纯数据接口版

`data-only/` 沿用本教程的 Arduino/PlatformIO、应用 OTA 与分区保护流程；命令中的 `local-data` 改为 `data-only`，固件为 `data-only.bin`。首次配网热点为 `C3-Data-XXXX`，手动访问 `http://192.168.4.1/`，新设备默认 `http://c3data.local/`。无需将电脑或路由器 DNS 指向它。完整参数及跨版数据兼容说明见 [data-only/README_CN.md](../data-only/README_CN.md)。公开预编译附件仍使用公开示例密码，与本机私密固件不同。

