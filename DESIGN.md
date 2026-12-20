# Tally 1.10 界面设计

用户打开总览，首先要知道所选时间内用电脑做了多少事，其次才是活动集中在哪段时间、哪些应用。1.1 按这个顺序布置内容，首次使用则让用户选择是否启用统计。图标里的五条竖线和欢迎页上的波形共享一组蓝紫色，进入统计页后，波形的位置交给真实趋势图。

## 布局和导航

[Apple Design Skill 的改版流程](https://github.com/dickwu/apple-design-skill/blob/main/SKILL.md#design-improvement-mode)和 [Layout · Visual hierarchy](https://github.com/dickwu/apple-design-skill/blob/main/references/hig/layout.md#visual-hierarchy) 用于梳理阅读顺序。原来的双层导航和整排日期会占满图表上方的横向空间。现在主导航在左，日期、保存快照和导出在当前页右上角，暂停和恢复始终放在侧栏底部。

常规窗口示意

~~~text
Tally         │ 总览                       日期  快照  导出
统计          │ 按键       点击       流量       在线时长
  总览        │ ────────────────────────────────────────
  输入        │ 实时趋势   时间粒度              指标切换
  网络        │
  在线时长    │               趋势图
管理          │ ────────────────────────────────────────
  本地快照    │ 应用活跃排行          │ 这台电脑
  设置        │                     │
统计状态 暂停 │                     │
~~~

窗口默认小于 1040 DIP 时，侧栏收成图标，子页移到标题下方。用户也可以手动切换。参考 [Sidebars · Best practices](https://github.com/dickwu/apple-design-skill/blob/main/references/hig/sidebars.md#best-practices) 和 [Toolbars · Best practices](https://github.com/dickwu/apple-design-skill/blob/main/references/hig/toolbars.md#best-practices)。

~~~text
图标 │ 键盘热力图                    日期  快照  导出
     │ 键盘    鼠标    应用    输入历史    组合键
     │ 按键次数      今天        昨天       累计
     │ 布局            应用筛选       热力图 / 次数
     │                   键盘
暂停 │ 汇总                                图例
~~~

## 图表和文字

- 参照 [Charting data · Best practices](https://github.com/dickwu/apple-design-skill/blob/main/references/hig/charting-data.md#best-practices) 简化图表，保留横向参考线、单位、图例和最新值圆点。实时曲线沿用 [Argus 图表](https://github.com/Ray-lea/Argus/tree/8054ec802422b843eb89b421389185f8aeec311f/src-gpui/src/frontend/charts) 的交互思路，平滑时保留局部极值。历史分段数据显示成阶梯，缺失区间使用斜纹。按左右键可逐点读取聚焦的趋势图。
- 鼠标点击热图和图例在明暗主题下共用蓝紫、青、绿、黄、橙、红色阶。将 256 × 144 个分区的点击次数按格心映射到 768 × 432 的画布上，做标准差为 1.75 格的高斯平滑。密度先除以当前图的峰值，再做对数映射。悬停读数和 CSV 都使用分区的原始计数。
- 键盘热图允许切换到逐键次数，热区颜色之外也有数字依据。表格名称靠左、数量靠右。参见 [Lists and tables · Content](https://github.com/dickwu/apple-design-skill/blob/main/references/hig/lists-and-tables.md#content)。
- 参考 [Typography · Conveying hierarchy](https://github.com/dickwu/apple-design-skill/blob/main/references/hig/typography.md#conveying-hierarchy)。主要指标约 28–36 DIP，页标题 25 DIP，分区标题 17–18 DIP，常用标签 13–15 DIP。单位字重和字号低于数值。英文和数字使用系统可用的 Segoe UI Variable 或 Segoe UI，中文优先 Noto Sans SC，缺失时使用 Microsoft YaHei UI。

## 明暗和交互

按 [Dark Mode · Best practices](https://github.com/dickwu/apple-design-skill/blob/main/references/hig/dark-mode.md#best-practices) 及 [Accessibility · Vision](https://github.com/dickwu/apple-design-skill/blob/main/references/hig/accessibility.md#vision) 分开选择明暗颜色。下表列出 src/draw.hpp 中默认主题的纯色对比度，以 sRGB 相对亮度计算。浅色底为 #FFFFFF，深色底为 #1C1C1E。

| 用途 | 浅色前景 | 对比度 | 深色前景 | 对比度 |
| --- | --- | ---: | --- | ---: |
| 正文 | #1D1D1F | 16.83∶1 | #F5F5F7 | 15.63∶1 |
| 辅助说明 | #62626A | 6.04∶1 | #B0B0B9 | 7.91∶1 |
| 链接 | #0062C7 | 5.88∶1 | #65AFFF | 7.40∶1 |
| 主曲线 | #1574E9 | 4.46∶1 | #55AEFF | 7.20∶1 |
| 对照曲线 | #8A50DC | 4.93∶1 | #C097FF | 7.38∶1 |

侧栏选中项的文字与底色在浅色下为 4.84∶1，深色下为 4.70∶1。窗口根据 Windows 的应用外观、对比度主题和动画偏好调整显示。Tab 和 Shift + Tab 切换焦点，Enter 或空格操作控件。

下拉菜单和自定义日历沿用主界面的字体、圆角和强调色。菜单对齐触发按钮的右边缘，在下方空间不足时向上展开。浅色底和勾号标记当前值，实色底指示鼠标或键盘将要选择的项目。清除全部数据的操作单独分组，以红色标出。托盘菜单在任务栏所在屏幕独立绘制，主窗口隐藏时也能使用。文件选择、文本输入和确认对话框沿用 Windows 控件。

## 应用名称和图标

参考 Argus 的[后台提取与元数据缓存](https://github.com/Ray-lea/Argus/blob/8054ec802422b843eb89b421389185f8aeec311f/crates/argus-core/src/meta.rs)、[应用包身份匹配](https://github.com/Ray-lea/Argus/blob/8054ec802422b843eb89b421389185f8aeec311f/crates/argus-core/src/package.rs)和[前端图像缓存](https://github.com/Ray-lea/Argus/blob/8054ec802422b843eb89b421389185f8aeec311f/src-gpui/src/frontend/process_icons.rs)。Tally 在 C++ 工作线程上使用 [SHDefExtractIconW](https://learn.microsoft.com/en-us/windows/win32/api/shlobj_core/nf-shlobj_core-shdefextracticonw) 和 [IShellItemImageFactory](https://learn.microsoft.com/en-us/windows/win32/api/shobjidl_core/nf-shobjidl_core-ishellitemimagefactory-getimage) 获取本机图标，优先使用 Windows 应用包标识来定位商店应用。Direct2D 只在主线程创建绘制资源，窗口和 PNG 导出共享本地像素，各自创建位图。

应用名与图标在同一个后台线程解析。商店应用读取 [Windows 应用文件夹显示名](https://learn.microsoft.com/en-us/windows/win32/api/shobjidl_core/nf-shobjidl_core-ishellitem-getdisplayname)。桌面程序查找直接指向该文件的开始菜单项和[版本资源里的本地化名称](https://learn.microsoft.com/en-us/windows/win32/api/winver/nf-winver-verqueryvaluew)。指向不同文档的快捷方式可能共用一个可执行程序，所以带启动参数的快捷方式不参与命名。

界面使用显示名，统计记录和 CSV 保留原始进程文件名。鼠标进入应用行时，文件名在显示名右侧出现，空间不足时改用浮动提示。图例、活动图和应用筛选也提供进程名提示。

总览、表格和下拉列表的图标分别为 28、26 和 20 DIP。绘制位置对齐到设备像素，保留图标原色和透明度。单色透明图标与页面底色太接近时，在图标后面加一层对比底色。备用首字母的颜色由文件名决定，排序和翻页不改变它。

## 验证边界

make preview 用模拟数据生成 19 个页面的浅色和深色图，以及欢迎、窄窗、菜单和历史等额外状态。build/window.exe 测试原生窗口、键盘操作和托盘。上表只覆盖列出的颜色组合。Direct2D 自绘内容尚未完整接入 UI Automation，读屏器支持和极大文字缩放仍需专项验证。
