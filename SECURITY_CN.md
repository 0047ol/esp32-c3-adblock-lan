# 安全说明

[English](SECURITY.md)


本项目用于可信局域网。请勿将 UDP 53、HTTP 管理或 OTA 端口直接开放到公网；需要跨网访问时自行使用受控 VPN。

- 每台设备使用独立的网页密码、ArduinoOTA 密码和逐接口 POST key。配置模板没有可直接部署的安全默认密码，运行 `tools/setup_secrets.py` 生成本机配置。
- `src/secrets.h`、本机 override、`.env`、私钥、完整 Flash、NVS、编译 BIN/ELF、文件系统镜像、用户 JSON、数据库和原始诊断日志不应提交。密码可能同时存在于固件、旧 Git 历史、构建缓存和备份中；仅删除工作树文件不能撤销泄露，泄露后应轮换。
- GET `/data/{name}` 是公开读取入口，不要求管理会话或 POST key。POST key 只保护上报，不保护读取。不要发布患者、账号、密码或其他敏感数据。
- HTTP Basic、会话和 API key 在本机 HTTP 链路不加密。API key 不具备签名、时间戳或防重放能力。远程 HTTPS JSON 拉取当前不校验证书。
- 配网热点仅用于初始化，在自己控制的环境配网。不要把内部服务器地址、带 token 的 URL 或 Wi-Fi 名称放入演示数据和问题单。
- 准备公开任何源码/构建产物前运行 `python tools/check_public_tree.py .`，再检查 `git status --ignored` 和暂存内容。扫描只能辅助，不能保证识别任意业务秘密。

此公开源码尚无指定的私密漏洞接收邮箱。请不要在公开 Issue 发布可利用的敏感信息；先使用仓库维护者公布的私密渠道或 GitHub 的私密漏洞报告功能（若已启用）取得联系。
