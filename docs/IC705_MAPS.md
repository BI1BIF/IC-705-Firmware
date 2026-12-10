# IC-705 v1.9.1 离线地图

**APRS 地图和 iGate 为试验功能。APRS maps and iGate are experimental features.**

[下载和转换入口](https://bi1bif.github.io/IC-705-Firmware/#offline-maps)

先刷入对应地区的完整安装 ZIP，保留包内四个 BIN。地图数据单独准备。

地图在本机浏览器转换，无需安装桌面工具，也不会把 PBF 上传到服务器。使用支持页面所需 API 的现代浏览器；当前证据覆盖 Chrome／Edge，Safari 的实际运行未在本轮验证。

Map conversion stays in your browser, with no desktop tool or PBF upload. Chrome/Edge are covered by the current replay evidence; this release has not been run in Safari.

1. 在中国省级目录或世界入口下载所需的 `.osm.pbf`。文件按国家／地区提供，并非每座城市都有单独包。
2. 在同页“自行下载并转换”选择一组 PBF，选择当地名称、中文或 English。留空自动选中心，详情最高 Z15；也可填写常用位置的经纬度，附近可生成 Z16。
3. 等待网页实际转换进度完成，下载一个地图 ZIP。各选区的 Z9–Z10 及索引覆盖全区，更细档位按瓦片预算覆盖城市附近；ZIP 包含实际覆盖报告。
4. 备份卡内原 `MAPS`，把新 ZIP 解压到 TF 卡根目录。保持同包索引和全部地图文件名，不要只复制其中一张图或把不同包的索引拼在一起。

```text
TF/
└── IC-705/
    └── MAPS/
        ├── ATLAS.IDX
        ├── OVERVIEW.MAP
        ├── MAP01.MAP
        └── MAP02.MAP …
```

原始 PBF 和下载 ZIP 不直接放入 MAPS。缩放较远时显示概览，进入已安装地区会选择详情图；缺少地区图时回到概览。最大倍率只覆盖中心附近的精细范围，并非全省街道级。需要其他中心时重新转换并保留对应整包。

APRS 中从 QUICK → APRS Map 进入，触屏／旋钮缩放和平移；含位置的台站弹窗可显示小地图及就近街道／地名。基础 RF APRS 和联网 iGate 的准备方式见对应菜单说明。

Firmware and map conversion both run in the webpage. Select up to 32 PBF extracts, choose local/Chinese/English labels and an optional detail center, then wait for real progress and download one atlas ZIP. The whole base area is indexed at Z9–Z10; finer tiles cover the main city within the tile budget. Automatic detail stops at Z15; a supplied center can reach Z16 locally. Keep every MAP and ATLAS.IDX from the same ZIP together and back up the old atlas first.

也可使用同页“交给 AI Agent”的独立转换提示词，只填地区与地图语言。提示词包含文件格式及读回验收规则，不依赖项目桌面工具包。

地图数据 © OpenStreetMap contributors，遵循 [ODbL](https://www.openstreetmap.org/copyright)。源数据入口来自 [Geofabrik](https://download.geofabrik.de/) 和 OSM.Asia；概览使用 Natural Earth 公有领域数据。浏览器按实际覆盖范围生成地名索引；无线电真机读卡速度和异地地图仍可进一步抽测。
