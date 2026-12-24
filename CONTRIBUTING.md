# 参与 Tally 开发

欢迎提交可以复现的问题、文档修订和小范围改动。用户操作见[使用指南](docs/GUIDE.md)，数据范围见[数据与隐私](docs/PRIVACY.md)。涉及敏感信息时，先阅读[安全反馈说明](SECURITY.md)。

## 构建可执行文件

在 Windows x64 上准备 x64 MinGW-w64 的 `g++`、`windres`、`dlltool` 和 GNU Make。项目使用 C++20，已用 [w64devkit 2.5.0 x64](https://github.com/skeeto/w64devkit/releases/tag/v2.5.0) 中的 GCC 15.2 构建。普通编译不需要管理员权限、额外包管理器或下载地址库。

将工具包的 `bin` 目录放在 PATH 最前面，避免混用多个 MinGW 安装。以下示例假设解压到了 `C:\w64devkit`。在含有 `Makefile` 的源码根目录打开 PowerShell。

```powershell
$env:Path = "C:\w64devkit\bin;$env:Path"
Get-Command g++, make, windres, dlltool
g++ -dumpmachine
make -j2
make test
```

- 目标平台应为 `x86_64-w64-mingw32`。产物是 `dist\Tally.exe`。项目静态链接 C++ 运行库，通过 Windows 系统库访问 SQLite。
- 应用使用单实例限制。已有 Tally 或 LocalPulse 在运行时，再打开程序只会唤起它。需要运行另一版时，先从托盘退出。
- **运行普通构建会使用当前 Windows 用户的真实数据库。** 单纯验证修改优先使用以下测试入口。只想编译又不想覆盖已运行的程序，可执行 `make -j2 PROGRAM=build/Tally.exe all`。
- 若编译器报缺少 `assets/regions.bin` 或 `assets/world.bin`，请检查是否完整解压源码。更新这两个文件的方法见[离线数据说明](assets/README.md)。

## 按改动选择测试

| 命令 | 验证范围 |
| --- | --- |
| `make test` | 用内存库和 `build` 中的测试库检查统计、筛选、快照、升级、清除、导出、应用元数据与地图 |
| `build\check.exe --startup-check` | 只读核对当前用户的登录启动状态，在内存中构造计划任务并验证触发器、账户和路径，不注册任务 |
| `make preview` | 先执行同一套测试，再用模拟数据把浅色、深色、窄窗和弹出菜单渲染到 `build\preview` |
| `make build/window.exe`，再运行 `.\build\window.exe` | 在可交互的 Windows 桌面以隐藏窗口检查消息、托盘、Direct2D、会话状态和快照 |

预览会从本机匹配部分应用图标。隐藏窗口测试创建独立目录，读取本机网卡计数器，不注册全局键鼠设备、不枚举 TCP 连接、不修改登录启动项。截图对外分享前仍需检查应用名、设备信息和地址。只提交经过检查的示例图到 `docs/images`。

## 代码从哪里读起

| 想改的部分 | 入口 |
| --- | --- |
| 窗口生命周期、托盘、菜单与登录启动 | `src/main.cpp`、`src/app.hpp`、`src/platform.hpp`、`src/startup.hpp`、`src/tray_popup.hpp` |
| 键鼠聚合与时长 | `src/collector.hpp`、`src/model.hpp` |
| SQLite、快照、旧版升级与备份 | `src/store.hpp` |
| 流量、IP 地区和世界地图 | `src/network.hpp`、`src/regions.hpp`、`src/world.hpp`、`src/world_page.hpp` |
| 绘制、图表和热图 | `src/draw.hpp`、`src/ui.hpp`、`src/charts.hpp`、`src/mouse_heat.hpp` |
| 应用显示名与图标 | `src/app_names.hpp`、`src/app_icons.hpp`、`src/icon_source.hpp` |
| CSV 与 PNG 导出 | `src/export.hpp`、`src/app.hpp` |

应用按进程文件名区分记录。修改显示名时请保留原始键。修改统计表或分区编号时，请在测试库验证同日升级前后的计数、快照与分类清除。修改计数范围、排除行为或保留周期时同步更新隐私说明。

## 提交修改

1. 在分支上完成一个明确的改动，说明原有行为、预期结果和实际验证步骤。
2. 界面改动请附模拟数据下的前后对比。不要提交个人数据库、CSV 导出、安装包、构建目录、令牌或证书。
3. 提交 PR 前查看 `git diff --cached --stat`，确认只包含打算公开的文件。项目代码使用 [MIT 许可证](LICENSE)，外部素材请注明来源与许可。

Windows CI 会在干净的源码包里构建并执行 `make test`。真实桌面的窗口交互由开发者按需验证。维护者可参阅[发布流程](docs/RELEASING.md)。
