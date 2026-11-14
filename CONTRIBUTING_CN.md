# 参与开发

[English](CONTRIBUTING.md)


先选择修改的工程。两个版本独立，不自动同步功能；PR 说明目标版本、具体行为、验证结果和已知限制。

1. 创建被忽略的 `src/secrets.h`，不要提交真实设备或服务器配置。
2. UI 编辑 `demo/`，先生成 `demo.html` 预览；生产页 `src/page.h` 由构建生成。保持自动主题、手机布局、状态反馈和自定义弹窗。
3. 保留公共名单紧凑 FNV40 格式、Flash 查询和有界缓存，不引入全量明文索引。JSON 保持有界流式处理、ETag 并发保护、失败保留旧数据和让出调度。
4. 修复问题时补充能覆盖行为的宿主测试，运行构建；真实板卡写入需由持有者授权，先备份并核对板型、分区及 OTA 槽。
5. 提交前检查暂存内容；不要上传构建缓存、BIN/ELF、用户内容或原始现场日志。

## 本地验证

基础工具为 Python 3.10+、Node.js 18+ 和可执行的主机 `g++`（例如 MinGW 或 Linux GCC）。从工程目录执行：

```console
python tools/build_dashboard.py
python -m unittest discover -s tools -p "test_*.py"
node --test tools/test_dashboard.mjs
```

原生 C++ 测试需要 g++，部分测试在缺失时跳过，部分会明确失败；不要把跳过写成通过。可运行 `python tools/build_demo.py` 生成离线 Demo，人工检查手机与桌面布局；公开包保留无需真实设备的宿主测试，省略私密现场脚本。

数据接口版请求头适配测试需要 PlatformIO 已安装固定版本 SDK，可先执行一次 `pio run -e c3`。完整回归不触碰串口、真实接口或公网订阅；公开包有意省略含私密设备信息的现场测试脚本。

仓库根目录可验证配置工具：

```console
python -m unittest discover -s tools -p "test_*.py"
python tools/check_public_tree.py .
```

公开扫描应在源码交付目录执行；本机生成秘密/构建产物后，扫描会拒绝把它当作干净发布树，属于预期行为。
