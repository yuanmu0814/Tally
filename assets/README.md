# 离线地址库

Tally 使用 [sapics/ip-location-db](https://github.com/sapics/ip-location-db) 的 server-country 数据，按 [PDDL 1.0](https://opendatacommons.org/licenses/pddl/1-0/) 发布。2026-12-19 获取的两个源文件均已对照 GitHub Release 的 SHA-256 校验。地址分配和服务器所在地可能变化，匹配结果仅供参考。

| 文件 | SHA-256 |
| --- | --- |
| [server-country-ipv4-num.csv](https://github.com/sapics/ip-location-db/releases/download/latest/server-country-ipv4-num.csv) | 5b867ed78bd8408154a5f7aeb084bf8ef314d43abe4da302bca462a0c87b2e29 |
| [server-country-ipv6.csv](https://github.com/sapics/ip-location-db/releases/download/latest/server-country-ipv6.csv) | d86d000455e1d19e42692305ca00d65a978ca3f1ba63b808fca66ffc46c89fee |
| regions.bin | 9ec5f93cb31343e874118f959957ec180794c8b4668dabce405725a528e758e2 |

日常构建直接使用本目录中的 regions.bin。它以大端字节序保存 IPv4、IPv6 两张有序边界表。区间之间的空白有独立标志，避免把未分配的地址误判成上一个国家或地区。相邻边界共享地址前缀，后缀省略连续的零字节。运行时由 Windows 资源加载，使用二分查找。

如要手动更新，重新获取上表两个 CSV 到 build 目录，按新版本的校验值核对。latest 链接会变动。然后在工程根目录执行下列命令。

~~~powershell
g++ -std=c++20 -O2 -D_WIN32_WINNT=0x0A00 tools/regions.cpp -static -lws2_32 -o build/regions.exe
.\build\regions.exe
make
~~~

更新地址库后，应同步检查 tests/check.cpp 中针对当前快照的地址边界和数量断言。客户端不提供在线更新，也不会向外部服务提交任何 IP。

## 离线地图

底图来自 Natural Earth 的 [1:50m Admin 0 Map Units 数据](https://github.com/nvkelso/natural-earth-vector/blob/v5.1.2/geojson/ne_50m_admin_0_map_units.geojson)，原始矢量数据属于[公共领域](https://www.naturalearthdata.com/about/terms-of-use/)。客户端使用 [Equal Earth 投影](https://proj.org/en/stable/operations/projections/eqearth.html)。地图边界仅用于网络数据可视化。

| 文件 | SHA-256 |
| --- | --- |
| ne_50m_admin_0_map_units.geojson | b8d421aca6e9e08e8cdf09cc26af111cc3e0deba4fe915611d58ade71e8a4db0 |
| world.bin | ba93639523ef89c722d3f0c76d93d2e64d144116c0ef191d2b190b1f8d2f0cb3 |

日常构建直接使用 world.bin。tools/world.cpp 按 ISO_A2_EH 合并地图单元，保留多边形、内环、地区标注点及中英文名称。经纬度分别量化为 16 位，文件头为 LPM1。原始 GeoJSON 无需随应用分发。若要重新生成，将上表数据源放入 build 目录，在有 SQLite JSON 支持的 Windows 构建机上执行以下命令。

~~~powershell
make build/libwinsqlite3.a
g++ -std=c++20 -O2 -DUNICODE -D_UNICODE -D_WIN32_WINNT=0x0A00 -DNOMINMAX -DWIN32_LEAN_AND_MEAN -Isrc tools/world.cpp -o build/world.exe -static -Lbuild -lwinsqlite3
.\build\world.exe
make
~~~
