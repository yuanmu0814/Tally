# 发布 Tally

[Windows 工作流](../.github/workflows/windows.yml)在 Windows x64 上从源码归档重新编译并运行测试。推送 `main` 和手动构建会保存 14 天的 Actions 产物，拉取请求只做构建与测试。推送匹配的版本标签会额外创建一份 [GitHub Release 草稿](https://cli.github.com/manual/gh_release_create)，由维护者核对后发布。

## 准备版本

1. 更新 `src/app.rc` 的文件和产品版本、`src/app.manifest` 中的四段版本，以及 `docs/releases/v版本号.md`。例如 `1.10.0` 对应 `v1.10.0` 和 [v1.10.0 说明](releases/v1.10.0.md)。修订号为零时压缩包名省略最后的 `.0`。
2. 核对 [MIT 许可证](../LICENSE) 和[第三方声明](../THIRD_PARTY_NOTICES.md)。更新工具链或离线数据时，同时检查运行库声明、数据来源、校验值和测试。
3. 使用[构建指南](../CONTRIBUTING.md)验证改动。发布截图应使用模拟统计，检查是否包含私人应用名、设备名或地址。

## 本地试打包

在 Windows x64 上使用 PowerShell 7.2 以上、Git 和构建指南中的工具链。脚本只收录已由 Git 跟踪且符合文件清单的文件。先核对暂存区，确保工作区没有未暂存的源码改动。

```powershell
git status --short
git diff --cached --stat
pwsh -NoProfile -File .\tools\package.ps1
Get-Content -LiteralPath .\release\v1.10.0\SHA256SUMS.txt
```

脚本会将源码包解压到 `build` 下的新目录，编译并运行测试。通过后将同一份程序写入便携包并单独复制出来。打包不会替换 `dist` 下正在使用的程序。

| `release/v1.10.0/` 中的文件 | 内容 |
| --- | --- |
| `Tally.exe` | 内嵌离线数据与许可声明的独立程序 |
| `Tally-1.10-win64.zip` | 程序、中文使用指南、隐私说明、许可和第三方声明 |
| `Tally-1.10-source.zip` | 源代码、离线数据、测试、文档和 GitHub 配置 |
| `SHA256SUMS.txt` | 上述三个文件的 SHA-256 |

## 从 GitHub 发布

1. 执行 `git remote -v` 确认目标仓库为 [yuanmu0814/Tally](https://github.com/yuanmu0814/Tally)。将待发布提交推送至 `main`，在 [Actions](https://github.com/yuanmu0814/Tally/actions/workflows/windows.yml) 检查该提交的测试结果。
2. 确认 `HEAD` 为已验证的提交，且版本号尚未发布。用 `git tag v1.10.0 HEAD` 创建标签，再用 `git push origin refs/tags/v1.10.0` 推送该标签。请按实际版本替换命令中的标签。
3. 标签触发的工作流会核对 EXE 版本、校验文件散列、逐字节比对独立程序和便携包中的程序，然后从同次构建的源码包中读取说明并建立草稿。只有该发布任务需要写入仓库的权限。
4. 用 `gh release view v1.10.0` 核对草稿、四个附件和版本说明。确认后执行 `gh release edit v1.10.0 --draft=false --latest` 发布正式版，检查首页下载链接。GitHub 自动生成的两份源码归档不在校验清单中。
