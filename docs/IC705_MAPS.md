# IC-705 离线地图 · Offline maps

**APRS 地图和 APRS-IS 联网为试验功能。APRS maps and APRS-IS connectivity are experimental.**

[打开地图转换 / Open map converter](https://bi1bif.github.io/IC-705-Firmware/#map-convert)

1. 下载所需地区的 OpenStreetMap `.osm.pbf`，在转换页选择一个或多个文件。地图数据在当前浏览器处理。
2. 日版 J140 v1.9.3 和欧／美版 E140 v1.9.3 可选流畅矢量或兼容栅格。欧／美版旧固件请选择兼容栅格。
3. 选择地图语言。需要城市附近的精细地图时，在转换步骤选择国家或地区、省州和城市。网页会按覆盖报告说明实际缩放范围。
4. 备份旧 `MAPS`，把下载的地图 ZIP 解压到 TF 卡根目录。栅格包的索引、概览和各张详情图应一起存放。矢量图固定为 `IC-705/MAPS/BJVEC.MAP`，同卡可保留一套栅格地图。

1. Download the OpenStreetMap `.osm.pbf` extracts for the required area and select them in the converter. They stay in the browser.
2. J140 v1.9.3 and E140 v1.9.3 support smooth vector and compatible raster maps. Choose compatible raster on earlier E140 builds.
3. Set the map-label language. To focus fine detail around a city, choose its country or region, province or state, and city in the conversion step. The ZIP describes its actual coverage.
4. Back up the old `MAPS` folder, then extract the map ZIP at the card root. Keep the raster atlas index, overview and detail maps together. The vector file is `IC-705/MAPS/BJVEC.MAP` and can share the card with a raster atlas.

在电台打开 QUICK → APRS Map。触屏和旋钮可平移、缩放，台站位置弹窗可显示小地图。远景优先绘制主要道路以及城市和区县，近景保留更详细的道路和地名。使用“交给 AI Agent”时，网页会按所选格式和语言生成同一套规则的提示词。

Open QUICK → APRS Map on the radio. Use the touchscreen or dials to pan and zoom. Station position popups can show a mini-map. Wide views prioritize major roads and places, with finer detail available closer in. The Agent prompt follows the chosen format and language and uses the same overview rules.

地图 © OpenStreetMap contributors（ODbL）。源数据由 Geofabrik 和 OSM.Asia 提供，兼容栅格的概览使用 Natural Earth 公有领域数据。 [OpenStreetMap 数据许可](https://www.openstreetmap.org/copyright) · [Geofabrik](https://download.geofabrik.de/) · [OSM.Asia](https://osm.asia/)。
