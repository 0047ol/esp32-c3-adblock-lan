# 本地版 · 纯 DNS · 局域网使用说明

本版：2026.11.14-local.2，不包含 JSON 数据接口。

- [编译、配网与更新](../docs/BUILD_FLASH_CN.md)
- [DNS 接入、自定义规则、名单和缓存](../docs/USAGE_CN.md)
- [版本对照](../README.md)
- [已知问题](../docs/KNOWN_ISSUES_CN.md)

本版默认十个上游，支持故障切换；网页密码登录、标签页会话和退出，脚本可使用 Basic。支持每类最多 32 个 IP 的白名单/禁用，二者互斥；白名单仍走开发板 DNS，但跳过域名规则。HTTP 与 OTA 期间协作处理 DNS，不编译 JSON 数据服务。白名单依赖 IP，建议路由器固定 DHCP 地址。
