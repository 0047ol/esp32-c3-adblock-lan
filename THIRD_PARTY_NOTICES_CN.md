# 来源、版权与第三方许可

[English](THIRD_PARTY_NOTICES.md)


## 应用代码

本项目衍生自 M-Abozaid/esp32-c3-adblock：

https://github.com/M-Abozaid/esp32-c3-adblock

当前两个工程随附的许可证均为 MIT，版权行为 `Copyright (c) 2026 zed`。公开整理完整保留该声明及许可正文，未将原作者版权改为维护者姓名。新增修改继续按 MIT 提供，不代表拥有上游或依赖的版权。

本次未能联网重新获取上游当前文件；上述依据为本地已有工程和归档中的 LICENSE。发布时若核对上游其他文件存在单独版权或许可，应一并保留，不能只用根 MIT 覆盖。

## 构建与运行依赖

| 组件 | 固定/使用版本 | 来源及许可范围 |
| --- | --- | --- |
| PlatformIO Espressif32 平台 | 6.12.0 | https://github.com/platformio/platform-espressif32 ；平台自身 Apache-2.0，工具包分别遵循各自许可 |
| Arduino core for ESP32 | 2.0.17 | https://github.com/espressif/arduino-esp32/tree/2.0.17 ；核心及部分库 LGPL-2.1-or-later，其他组件以文件声明为准 |
| ESP-IDF | 4.4.7（随 Arduino SDK） | https://github.com/espressif/esp-idf/tree/v4.4.7 ；主要 Apache-2.0，第三方组件独立许可 |
| WebServer Parsing.cpp | 上述 Arduino 包中的固定 SHA | Copyright (c) 2015 Ivan Grokhotkov；原文件声明 LGPL-2.1-or-later，并保留 Hristo Gochkov 修改署名 |

`local-data/tools/build_http_headers.py` 在本机构建目录改写 WebServer 请求头读取调用，保留原版权/许可注释与 multipart/raw 解析。该 LGPL 派生文件不是 MIT 文件，不在源码包里伪装为本项目原创 SDK。适配脚本、辅助头文件和精确 SDK 输入校验均随源码提供，供重建和审查。两版使用的其他 SDK 库也不因链接而改变自身许可证。

本次仅发布应用源码，不提供含私人凭据的旧二进制，也没有把 SDK、编译器或预生成的修改后 Parsing.cpp 打包。若后续分发固件，应同时提供匹配应用源码、SDK/修改来源、构建说明和适用依赖许可，并落实 LGPL 等许可对修改、再链接等适用要求；仅附本项目 MIT 声明不足以代替依赖义务。

通用许可正文附于 [LGPL 2.1](licenses/LGPL-2.1.txt) 与 [Apache 2.0](licenses/Apache-2.0.txt)。实际适用范围以上述组件及各文件声明为准。

## 名单与示例

工具支持用户自选名单，默认下载配置引用 StevenBlack/hosts 和 hagezi/dns-blocklists。这些名单不是本项目原创代码，来源的许可证、归属、再分发条款分别适用。公开包仅含 `example.com` 等合成测试数据，不分发真实订阅名单或用户数据库。

无外部 CDN 字体、图片或在线脚本是设备管理 UI 的运行必需项。SDK 及主机测试依赖不随包重新授权。
