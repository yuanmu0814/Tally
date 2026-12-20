# Third-party notices

The [MIT license](LICENSE) covers Tally's own source code. The data, runtime components and references below have separate terms.

## Offline datasets

| Component | Origin | Terms |
| --- | --- | --- |
| IP country ranges | [ip-location-db, server-country](https://github.com/sapics/ip-location-db#license) | [Open Data Commons PDDL 1.0](https://opendatacommons.org/licenses/pddl/1-0/) |
| Map geometry and labels | [Natural Earth, 1:50m Admin 0 Map Units, v5.1.2](https://github.com/nvkelso/natural-earth-vector/blob/v5.1.2/geojson/ne_50m_admin_0_map_units.geojson) | [Public domain](https://www.naturalearthdata.com/about/terms-of-use/) |

Tally embeds processed versions of both datasets for offline lookup and display. See [data sources and checksums](assets/README.md) for the specific inputs, output formats and rebuild instructions. The map uses the [Equal Earth projection](https://proj.org/en/stable/operations/projections/eqearth.html).

## Windows build

The Windows x64 build uses [w64devkit 2.5.0](https://github.com/skeeto/w64devkit/tree/v2.5.0). The distribution includes its [MinGW-w64 runtime and winpthreads notices](licenses/COPYING.MinGW-w64-runtime.txt). For the GCC runtime, see the [GCC Runtime Library Exception](https://www.gnu.org/licenses/gcc-exception-3.1.en.html).

Tally calls Windows system libraries, including the system SQLite library. No Windows DLLs are bundled. App names and icons shown in screenshots belong to their respective owners. They are resolved from locally installed applications.
