# 发布 Tally

本文供维护者使用。常规打包只在本机生成文件。Windows CI 使用只读仓库权限进行构建和测试，发布由维护者单独操作。

## 准备版本

- 当前资源版本为 `1.10.0`，对应标签 `v1.10.0`。修订号为 0 时附件文件名使用 `1.10`，非零时保留完整版本号。
- 更新 `src/app.rc` 中的文件版本和产品版本，保持 `src/app.manifest` 中的四段版本一致。同步中英文首页下载提示和 `docs/releases` 下的版本说明。
- 预览图在 `make preview` 后从 `build\preview` 中挑选。使用模拟统计，检查图中的进程、设备和地址，不要直接提交个人桌面截图。
- 查看 [MIT 许可证](../LICENSE) 署名和[第三方声明](../THIRD_PARTY_NOTICES.md)。替换工具链或离线数据时，检查随附声明、数据校验值和测试用例是否仍对应。

## 在本地生成附件

使用 Windows x64、PowerShell 7.2 以上、Git 和[构建指南](../CONTRIBUTING.md)中的工具链。在 Git 工作区根目录，先将本次准备发布的文件加入索引。脚本从 Git 跟踪的文件生成源码包，排除未跟踪文件。若跟踪的内容还有未暂存改动，先核对差异。

```powershell
git status --short
git diff --cached --stat
pwsh -NoProfile -File .\tools\package.ps1
Get-Content -LiteralPath .\dist\SHA256SUMS.txt
```

脚本在 `build\package-…` 中解压源码包，重新构建并运行测试，再从这份构建生成便携包。测试库和中间文件保留在 `build` 下。`dist` 中单独存在的 exe 或往期压缩包不参与打包。

| v1.10.0 应上传的文件 | 内容 |
| --- | --- |
| `dist/Tally-1.10-win64.zip` | 可执行文件、中文使用指南、隐私说明、许可和第三方声明 |
| `dist/Tally-1.10-source.zip` | 项目源代码、离线数据、测试、文档和 GitHub 配置 |
| `dist/SHA256SUMS.txt` | 上述两个 ZIP 文件的 SHA-256 |

不要上传整个 `dist` 或 `build` 目录。只要重新打包，两个 ZIP 和校验清单就应成套更新。GitHub 自动生成的源码归档不使用这份校验清单。

## 核对远端和构建结果

1. 执行 `git remote -v`，确认发布目标为 [yuanmu0814/Tally](https://github.com/yuanmu0814/Tally)。核对待发布提交和作者信息。
2. 在 [Windows 构建记录](https://github.com/yuanmu0814/Tally/actions/workflows/windows.yml) 中查看对应提交的测试结果。推送源码不会创建 Release。
3. 在 GitHub 检查两种主题下的首页、文档链接及下载说明。发布便携版后，再把首页下载入口指向已发布的附件。

## 创建 Release 草稿

检查准备打标签的提交是否与已验证的源码包一致。提交之后若修改了任何文件，请重新打包。确认远程地址和要发布的提交后，创建并推送对应的版本标签。下面的示例仅适用于远程已有 `v1.10.0` 标签的情况。

```powershell
gh release create v1.10.0 --draft --verify-tag --title "Tally v1.10.0" --notes-file docs/releases/v1.10.0.md dist/Tally-1.10-win64.zip dist/Tally-1.10-source.zip dist/SHA256SUMS.txt
```

这条命令会上传三个附件并建立[未发布的草稿](https://cli.github.com/manual/gh_release_create)。如果同名草稿已存在，在已有草稿中更新附件。下载便携包核对散列值和解压后的内容，确认升级说明、目标提交和可见性，然后由维护者发布。
