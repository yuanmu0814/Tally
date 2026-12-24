<p align="center"><img src="docs/images/tally.svg" alt="" width="76" height="76"></p>

<h1 align="center">Tally</h1>

<p align="center">在自己的电脑上看懂一天的键鼠活动、应用使用时间和网络流量。</p>
<p align="center"><strong>Windows x64</strong> · 简体中文 · C++20 · <a href="LICENSE">MIT</a></p>
<p align="center"><a href="#快速开始">快速开始</a> · <a href="docs/GUIDE.md">使用指南</a> · <a href="docs/PRIVACY.md">数据与隐私</a> · <a href="CONTRIBUTING.md">编译与贡献</a> · <a href="README.en.md">English</a></p>

<p align="center"><strong><a href="https://github.com/yuanmu0814/Tally/releases/latest/download/Tally.exe">下载 Tally.exe</a></strong> · <a href="https://github.com/yuanmu0814/Tally/releases/latest">所有版本</a> · <a href="https://github.com/yuanmu0814/Tally/releases/latest/download/SHA256SUMS.txt">SHA-256</a></p>

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/images/dashboard-dark.png">
  <img src="docs/images/dashboard.png" alt="Tally 总览，显示按键、点击、流量、在线时长、实时曲线和应用活跃排行" width="100%">
</picture>

Tally 是一个免安装的 Windows 桌面应用。你可以从总览中的一次流量高峰开始，切到网卡和 TCP 连接看详情，也可以按应用筛选键盘和鼠标热图。**无需账号，统计保存在本机。** 当前版本没有云同步或遥测。

## 快速开始

1. 在 Windows 10 22H2 或 Windows 11 x64 上[下载 Tally.exe](https://github.com/yuanmu0814/Tally/releases/latest/download/Tally.exe)，保存到固定目录。也可从[发布页](https://github.com/yuanmu0814/Tally/releases/latest)获取含文档的便携包或[自行编译](#从源码构建)。
2. 当前版本未做 Windows 代码签名。可在下载目录运行 `Get-FileHash .\Tally.exe -Algorithm SHA256`，对照[校验清单](https://github.com/yuanmu0814/Tally/releases/latest/download/SHA256SUMS.txt)后双击运行。常规统计可使用普通用户权限。
3. 首次使用先点「选择统计项目」。可以关闭键位、组合键或点击热图，也可以排除特定的进程。返回总览，点击「开始统计」并确认。
4. 要暂停，点击侧栏底部的暂停按钮。关闭窗口后默认在托盘继续统计。要完全退出，请右键托盘图标选择「退出」。

在「设置 → 常规」可选普通自启或[管理员自启](docs/GUIDE.md#开机自启与自动快照)。后者使用 Program Files 中的程序和当前用户的登录任务，适用于 TCP 扩展流量统计。

## 从总览到细节

| 哪些键最常用 | 鼠标常点在哪里 |
| --- | --- |
| [![键盘分布与功能键](docs/images/keyboard.png)](docs/images/keyboard.png) | [![鼠标点击热图与五键分布](docs/images/mouse-clusters.png)](docs/images/mouse-clusters.png) |
| 切换 87 键和 104 键布局，按应用查看次数与组合键。 | 256 × 144 个分区覆盖整个虚拟桌面，悬停查看实际次数。 |

| 连接分布在哪些地区 | 什么时候在用电脑 |
| --- | --- |
| [![离线 TCP 地区地图](docs/images/world-map.png)](docs/images/world-map.png) | [![在线、活跃和空闲时长](docs/images/uptime.png)](docs/images/uptime.png) |
| 切换地图和列表，查看观测连接、当前连接和可测的 TCP 流量。 | 对比前台活跃时间与窗口运行时间，查看每日时长和重启日历。 |

以上画面使用模拟统计。界面跟随 Windows 明暗主题，图表支持按日期筛选，统计页可导出 PNG 和 CSV。

## 数据留在哪里

- 新安装默认使用 `%LOCALAPPDATA%\Tally\stats.sqlite`。在「本地快照 → 打开目录」查看实际位置。
- 热图和快捷键保存汇总次数。程序不保存输入文本、按键顺序、窗口标题、屏幕截图或远端 IP 地址。应用名、热区与组合键仍可能透露使用习惯。
- 自动快照和原统计共用数据库。换机或升级前请用「本地快照 → 创建备份」生成独立的 `.sqlite` 文件。数据库、备份和导出文件均未额外加密。
- 地区用内置地址表离线估算。按应用的 TCP 字节统计默认关闭，未测量时显示「—」。网卡流量和 TCP 分类的统计范围不同。

请只在有权管理且使用者知情的设备上启用统计。[提交问题](https://github.com/yuanmu0814/Tally/issues)时请勿附上真实数据库、原始导出或未脱敏的截图。[查看保存范围、清理方式与统计限制](docs/PRIVACY.md)

## 从源码构建

在 Windows x64 上将 [w64devkit 2.5.0](https://github.com/skeeto/w64devkit/releases/tag/v2.5.0) 的 `bin` 目录加入 PATH。在 PowerShell 中执行以下命令。已下载源码 ZIP 的用户直接在含 `Makefile` 的目录执行最后两行即可。离线数据已随源码提供。

```powershell
git clone https://github.com/yuanmu0814/Tally.git
Set-Location Tally
make -j2
make test
```

产物为 `dist\Tally.exe`。运行它会打开当前用户的实际数据库，仅查看模拟界面可使用 `make preview`。详见[构建与测试](CONTRIBUTING.md)、[界面设计](DESIGN.md)和[自动构建记录](https://github.com/yuanmu0814/Tally/actions/workflows/windows.yml)。

## 许可与致谢

Tally 源码采用 [MIT 许可证](LICENSE)。[第三方声明](THIRD_PARTY_NOTICES.md)列出了运行库、IP 地区表和地图数据的各自条款。

功能灵感来自 WhatPulse，图表和应用信息展示参考 [Argus](https://github.com/Ray-lea/Argus)，界面设计参考 [Apple Design Skill](https://github.com/dickwu/apple-design-skill)。Tally 独立运行，不读取 WhatPulse 数据库。
