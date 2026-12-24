<p align="center"><img src="docs/images/tally.svg" alt="" width="76" height="76"></p>

<h1 align="center">Tally</h1>

<p align="center">Keyboard, mouse, app time and network statistics on your Windows desktop.</p>
<p align="center"><a href="README.md">简体中文</a> · Windows x64 · C++20 · <a href="LICENSE">MIT</a></p>

<p align="center"><strong><a href="https://github.com/yuanmu0814/Tally/releases/latest/download/Tally.exe">Download Tally.exe</a></strong> · <a href="https://github.com/yuanmu0814/Tally/releases/latest">Releases</a> · <a href="https://github.com/yuanmu0814/Tally/releases/latest/download/SHA256SUMS.txt">SHA-256</a></p>

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/images/dashboard-dark.png">
  <img src="docs/images/dashboard.png" alt="Dashboard with key and click counts, network usage, activity trends and top apps. Sample data." width="100%">
</picture>

Tally is a portable desktop app with a **Simplified Chinese interface**. It keeps statistics in a local SQLite database. There is no account, cloud sync or telemetry.

## Get started

1. [Download Tally.exe](https://github.com/yuanmu0814/Tally/releases/latest/download/Tally.exe) for Windows 10 22H2 or Windows 11 x64. Save it in a permanent folder. You can also get the portable ZIP from [Releases](https://github.com/yuanmu0814/Tally/releases/latest) or [build from source](#build).
2. This version is unsigned. Compare the output of `Get-FileHash .\Tally.exe -Algorithm SHA256` with [SHA256SUMS.txt](https://github.com/yuanmu0814/Tally/releases/latest/download/SHA256SUMS.txt) and run Tally as a regular user.
3. Choose **选择统计项目** to review what to count. You can disable heatmaps and shortcuts or exclude apps by executable name. Return to **总览**, select **开始统计** and confirm to start.
4. Use the pause button at the bottom of the sidebar to stop collection without losing history. Closing the window normally leaves Tally running and counting in the tray. Right-click the tray icon and choose **退出** to quit.

In **设置 → 常规**, choose regular startup or **以管理员身份自启** for TCP extended statistics. Elevated startup uses a per-user logon task and a copy of Tally under Program Files.

## Explore your activity

- [Keyboard](docs/images/keyboard.png) and [mouse](docs/images/mouse-clusters.png) heatmaps show counts by app and date. Hover to see a count for a key or a desktop cell.
- [App time](docs/images/uptime.png) distinguishes foreground activity, idle time and time with an open window.
- The [offline map](docs/images/world-map.png) estimates TCP regions using bundled data. Short connections and UDP can be missing from TCP totals. Optional TCP byte counters may require elevation. A dash means the value was unavailable.
- Export charts as PNG and tables as CSV. Automatic snapshots archive increments in the same database. Use **创建备份** for an independent copy.

## Privacy

Use Tally only with the device user’s knowledge and permission. It counts keys and combinations without storing typed text, input order, window titles, screenshots or remote IP addresses. App names, shortcut counts and heatmaps can still reveal habits. Data files and exports are not separately encrypted.

Open **本地快照 → 打开目录** to locate your data. New installations use `%LOCALAPPDATA%\Tally\stats.sqlite`. Upgrades can continue using `%LOCALAPPDATA%\LocalPulse`. Do not attach personal databases, raw exports or identifying screenshots to an issue.

## Build

Add the `bin` directory from [w64devkit 2.5.0 x64](https://github.com/skeeto/w64devkit/releases/tag/v2.5.0) to PATH. Run the commands below in PowerShell. If you downloaded the ZIP, run only the last two commands in the extracted directory containing `Makefile`. Both offline datasets are included.

```powershell
git clone https://github.com/yuanmu0814/Tally.git
Set-Location Tally
make -j2
make test
```

Running `dist\Tally.exe` opens the current user's actual database. Use `make preview` to render sample screens with synthetic statistics. [Report an issue](https://github.com/yuanmu0814/Tally/issues) using only non-sensitive examples.

[User guide in Chinese](docs/GUIDE.md) · [Data and privacy](docs/PRIVACY.md) · [Contributing](CONTRIBUTING.md) · [Third-party notices](THIRD_PARTY_NOTICES.md)
