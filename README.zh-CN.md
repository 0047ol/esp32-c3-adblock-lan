# ESP32-C3 AdBlock · 局域网 DNS 与数据接口

[English](README.md) · 简体中文

基于 [M-Abozaid/esp32-c3-adblock](https://github.com/M-Abozaid/esp32-c3-adblock) 的 ESP32-C3 局域网服务项目。保留紧凑的域名哈希名单、Flash 查询和有界缓存，增加中英文管理界面、自定义域名规则、客户端管理及可选的 JSON 数据接口。

本仓库包含两个可独立构建的 Arduino / PlatformIO 工程。主要面向 4 MiB Flash、无 PSRAM 的 ESP32-C3，不是原生 ESP-IDF CMake 工程。

## 选择版本

| 项目 | `local` 本地版 | `local-data` 本地＋数据接口版 |
| --- | --- | --- |
| 当前源码标识 | `2026.11.08-local.1` | `2026.11.13.1`，诊断版 |
| DNS 过滤、中英文 Web 管理、统计 | 支持 | 支持 |
| 自定义域名、`*.example.com` 规则 | 支持 | 支持 |
| 客户端备注、批量禁用 | 支持 | 支持 |
| 逐设备过滤白名单 | 无 | 支持 |
| 公共 BIN 名单、本地 TXT/JSON 导入、定时更新 | 支持 | 支持 |
| JSON 数据服务 | 无 | 32 个接口，每份最多 100 KiB |
| 数据来源 | — | 手动编辑 / 远程拉取 / 密钥鉴权 POST 上报 |
| 网页认证 | 浏览器 HTTP Basic，需用户名和密码 | 密码登录，当前标签页 sessionStorage，支持退出 |
| 默认 DNS 上游 | 单一 Quad9，可在构建时修改 | 阿里、腾讯、114、Cloudflare、Google、Quad9 共 10 个地址，递进重试 |
| 较新的 HTTP 协作调度修复 | 未合入 | 已合入，但高负载稳定性仍未通过 |

两个工程具有不同的维护进度；表中版本不是同一功能集的开关构建。跨版本切换不保证用户数据、认证方式或配置完全兼容，先导出数据并备份设备。

## 本地版已有改进

`local` 已有卡片仪表盘美化、自动明暗主题、移动端布局、CPU/内存/存储状态、醒目的拦截开关、客户端备注与搜索/批量操作、自定义通配规则、名单导入校验及失败保留、批量原子更新和小名单索引重复读取优化。[查看本地版详细改进](local/README_CN.md)。它并非未经修改的上游纯 DNS 原版。

## 界面截图

以下均使用合成演示数据，不含真实设备信息；提供中文/英文和桌面/手机视图。

| 本地版 | 本地＋数据接口版 |
| --- | --- |
| ![本地版中文桌面](docs/images/local-zh-desktop.png) | ![数据版中文桌面](docs/images/local-data-zh-desktop.png) |
| [手机](docs/images/local-zh-mobile.png) · [English](docs/images/local-en-desktop.png) | [手机](docs/images/local-data-zh-mobile.png) · [English](docs/images/local-data-en-desktop.png) |

离线交互演示：[本地版](local/demo.html) / [数据接口版](local-data/demo.html)。GitHub 会显示 HTML 源码，需下载后用浏览器打开。语言默认跟随浏览器，可手动切换；不翻译用户备注、域名或 JSON 正文。2026-11-14 的语言更新不会替换此前已分发的 BIN。

## 快速开始

1. 安装 VS Code 的 PlatformIO IDE 插件，或安装 PlatformIO Core CLI。
2. 选择一个工程。在仓库根目录执行 `python tools/setup_secrets.py local-data`（纯 DNS 改为 `local`）。脚本只创建不存在的 `src/secrets.h`，生成独立的网页和 ArduinoOTA 密码。
3. 在本机打开生成的文件记录密码；Wi-Fi 可不填写，首次启动连接 `C3-AdBlock-XXXX` 热点，在 `http://192.168.4.1` 配网。
4. 执行 `pio run -d local-data -e c3` 编译。先阅读 [编译与刷写教程](docs/BUILD_FLASH_CN.md)，再执行首次 USB 烧录。
5. 将终端设备的 DNS 指向开发板当前的局域网 IP；建议在路由器为开发板保留 DHCP 地址。

完整说明：

- [编译、首次烧录、应用更新与 OTA](docs/BUILD_FLASH_CN.md)
- [DNS 管理、名单与使用边界](docs/USAGE_CN.md)
- [JSON 数据接口与 POST 上报](docs/API_CN.md)
- [安全与部署限制](SECURITY_CN.md)
- [贡献与本地验证](CONTRIBUTING_CN.md)
- [第三方来源和许可](THIRD_PARTY_NOTICES_CN.md)
- [公开版本记录](docs/CHANGELOG_CN.md)

## 工作方式与边界

公共名单保存为严格升序、去重的 5 字节小端 FNV40 哈希，查询不常驻整份明文域名表。自定义规则独立生效。手动上传和自动下载共同维护一份公共名单，成功更新会替换原名单，不自动累计多份来源。

这是 DNS 过滤器。它不能按 HTTPS 的路径拦截 URL，也不能立即终止已建立的连接；浏览器 DNS 缓存、DoH/私人 DNS、IPv6 DNS 或直接访问 IP 均可能影响效果。备用 DNS 不是有序故障转移承诺；填写未过滤的备用 DNS 可能绕过过滤。

数据接口版将正文流式写入 LittleFS，避免整体读入 RAM。32 个接口共用 1,376,256 字节文件系统，名单、配置和更新临时文件也使用这片空间，不能同时保证 32 × 100 KiB。高频 POST 即使内容未变仍会写入一次临时文件，请降低写入频率并做客户端退避。

**稳定性状态：**数据接口版已通过多项宿主和设备功能回归，但混合 DNS、读取与 POST 压力测试仍发生过欠压/上电复位；最小网络固件亦出现异常，根因未锁定。不能宣称已解决长期重启或适合关键业务。纯 DNS 版也没有据此获得长期稳定性认证。详见 [已知限制](docs/KNOWN_ISSUES_CN.md)。

## 目录与许可

```text
local/           纯 DNS 工程
local-data/      DNS＋JSON 数据接口工程
docs/           构建、使用、接口和限制说明
tools/          本机配置及公开源码安全检查工具
```

项目代码沿用现有 **MIT License**，保留 `Copyright (c) 2026 zed`，见 [LICENSE](LICENSE)。上游作者和第三方依赖的版权、许可证分别保留；SDK、构建工具和订阅名单不因本项目采用 MIT 而自动改用 MIT。

源码包不包含真实密码、Wi-Fi、设备完整 Flash、NVS、数据库、用户 JSON、测试原始日志或旧固件。自行编译的固件可能包含你配置的密码，不能直接作为通用公开下载固件。不要把私人开发工作区、设备备份或 `secrets.h` 提交到公开仓库。
