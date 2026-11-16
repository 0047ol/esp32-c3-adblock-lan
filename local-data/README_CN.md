# ESP32-C3 AdBlock · 本地＋数据接口版

[English](README.md) · [项目介绍](../README.zh-CN.md)

源码版本：**2026.11.16.1（诊断版，高负载稳定性未通过）**。

DNS 过滤与逐设备白名单、中英文管理、多上游重试；32 个独立 JSON 接口，支持手动编辑、远程拉取、密钥 POST 上报、ETag 并发保护与标签页登录。

基于 [M-Abozaid/esp32-c3-adblock](https://github.com/M-Abozaid/esp32-c3-adblock)，保留紧凑 FNV40 BIN 与 Flash 查询方式。4 MiB Flash、无需 PSRAM，使用 Arduino / PlatformIO；不是原生 ESP-IDF 工程。

## 截图与预览

合成演示数据，不是现场设备截图。

![数据接口版中文桌面](../docs/images/local-data-zh-desktop.png)

[手机](../docs/images/local-data-zh-mobile.png) · [English](../docs/images/local-data-en-desktop.png) · 下载并打开 [demo.html](demo.html) 进行离线预览。

## 构建

从仓库根目录执行：

```console
python tools/setup_secrets.py local-data
pio run -d local-data -e c3
```

先查看 [编译、配网、USB 与 OTA 教程](../docs/BUILD_FLASH_CN.md) 再烧录。输出 `.pio/build/c3/firmware.bin` 是本版应用镜像，含本机配置，勿直接公开。私密配置 `src/secrets.h` 由脚本创建，默认不在源码包中。Wi-Fi 可通过首次启动热点配网。

## 使用与限制

- [项目介绍和两版对照](../README.md)
- [DNS 管理与名单](../docs/USAGE_CN.md)
- [数据接口说明](../docs/API_CN.md)（仅 local-data）
- [已知问题](../docs/KNOWN_ISSUES_CN.md)、[安全说明](../SECURITY_CN.md)、[测试与贡献](../CONTRIBUTING_CN.md)

DNS 过滤不提供网关级断网，也不能按 HTTPS 路径过滤或撤销客户端缓存。数据接口版容量上限共用文件系统，不能保证 32 × 100 KiB。纯 DNS 旧分支未合入数据接口版所有修复；两者都不承诺任意负载下长期稳定。

MIT License，保留原版权声明；第三方依赖和订阅名单许可见 [归属与许可说明](../THIRD_PARTY_NOTICES_CN.md)。
