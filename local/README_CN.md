# ESP32-C3 AdBlock · 本地版 · 纯 DNS

[English](README.md) · [项目介绍](../README.zh-CN.md)

源码版本：**2026.11.16-local.1**。

DNS 过滤、域名通配规则、客户端备注/禁用、公共名单导入和自动更新；不含 JSON 数据接口。中英文界面；默认十个地区/国际 DNS 上游，支持递进重试和冷却。管理页只需密码、标签页会话与退出，保留脚本 Basic 兼容。

基于 [M-Abozaid/esp32-c3-adblock](https://github.com/M-Abozaid/esp32-c3-adblock)，保留紧凑 FNV40 BIN 与 Flash 查询方式。4 MiB Flash、无需 PSRAM，使用 Arduino / PlatformIO；不是原生 ESP-IDF 工程。

## 相比上游的改进

`local` 已包含以下界面和功能改造：

- **管理界面重做**：保留原有深色卡片风格，增加自动亮暗主题、手机/平板/桌面布局、固定高度列表、搜索和图标操作；现在支持中文和英文，跟随浏览器语言，自动识别，无手动切换按钮。
- **硬件与服务状态**：CPU 采样估算、可用堆百分比、文件系统占用、DNS 请求速率与待处理数、Wi-Fi 信号、芯片温度和运行时间；过滤开关状态更醒目。
- **客户端管理**：设备备注，按 IP、MAC 或备注搜索，多选禁用和解除禁用。这里的禁用指 DNS 侧拒绝解析，不提供网关级断网。
- **自定义规则**：普通域名与 `*.example.com` 通配规则，搜索、批量添加和删除；规则独立持久化，不与公共名单混存。
- **公共名单管理**：合并上传和自动更新的配置入口，支持 BIN、TXT/hosts、JSON、JSON 字段路径、时分秒更新间隔及哈希命中检测；成功更新替换唯一公共名单。
- **逻辑优化与修复**：导入格式/顺序校验、失败保留原名单、批量更新原子提交、备注持久化及存储失败反馈；Flash 查询索引构建复用重复采样点，减少小名单的重复读取。

公共名单仍为紧凑的 5 字节 FNV40 哈希，沿用 Flash 查询和有界缓存，没有额外保存明文域名浏览索引。上述改进不代表长期稳定性问题全部解决。已对齐逐设备白名单、标签页登录、多上游、慢 HTTP 请求头/正文/发送与 OTA 协作调度，纯 DNS 版不包含数据接口代码。

## 截图与离线预览

以下是合成演示数据，不是现场设备截图。

![本地版中文桌面](../docs/images/local-zh-desktop.png)

[手机截图](../docs/images/local-zh-mobile.png) · [英文截图](../docs/images/local-en-desktop.png) · [下载并打开 demo.html](demo.html)（离线模拟，无需设备）

## 构建

从仓库根目录执行：

```console
python tools/setup_secrets.py local
pio run -d local -e c3
```

先查看 [编译、配网、USB 与 OTA 教程](../docs/BUILD_FLASH_CN.md) 再烧录。输出 `.pio/build/c3/firmware.bin` 是本版应用镜像，含本机配置，勿直接公开。私密配置 `src/secrets.h` 由脚本创建，默认不在源码包中。Wi-Fi 可通过首次启动热点配网。

## 使用与限制

- [项目介绍和两版对照](../README.md)
- [DNS 管理与名单](../docs/USAGE_CN.md)
- [数据接口说明](../docs/API_CN.md)（仅 local-data）
- [已知问题](../docs/KNOWN_ISSUES_CN.md)、[安全说明](../SECURITY_CN.md)、[测试与贡献](../CONTRIBUTING_CN.md)

DNS 过滤不提供网关级断网，也不能按 HTTPS 路径过滤或撤销客户端缓存。数据接口版容量上限共用文件系统，不能保证 32 × 100 KiB。公共逻辑已对齐；两者仍需各自实测，不承诺任意负载下长期稳定。

MIT License，保留原版权声明；第三方依赖和订阅名单许可见 [归属与许可说明](../THIRD_PARTY_NOTICES_CN.md)。
