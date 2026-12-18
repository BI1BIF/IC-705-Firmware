# IC-705 离线地图 · Offline maps

**APRS 地图和 APRS-IS 联网为试验功能。APRS maps and APRS-IS connectivity are experimental.**

[打开地图转换 / Open map converter](https://bi1bif.github.io/IC-705-Firmware/#map-convert)

1. 在浏览器中选择一个或多个所需地区的 OpenStreetMap `.osm.pbf` 文件。网页会在本机生成一份流畅矢量地图。
2. 全屏和位置弹窗共用地名语言，可选中文、英文或当地名称。搜索后再从列表选择城市。留空时自动选中心，最高 Z15。选中源图范围内的城市可在附近生成 Z16。
3. 备份当前地图，将 ZIP 解压到 TF 卡根目录，确认文件位于 `IC-705/MAPS/BJVEC.MAP`。日版 J140 和欧／美版 E140 升级到 v1.10.0 后，原有地图可继续使用。请合并本区安装包内的全部配套文件。建议先备份旧图，便于切回旧槽。
4. 在电台打开 QUICK → APRS MAP。用一根手指拖动地图，点加减号缩放。轻点定位回到本机，长按约半秒展开方向键。点击空白处收起方向键。

1. Choose one or more OpenStreetMap `.osm.pbf` files. The browser creates one smooth vector map locally.
2. Choose Chinese, English or local labels for both views. Search and select a city from the list if needed. Automatic centering provides up to Z15. A city inside the selected area adds Z16 nearby.
3. Back up the existing map and extract the ZIP to the TF card root. Check for `IC-705/MAPS/BJVEC.MAP`. Existing maps continue to work after upgrading J140 or E140 to v1.10.0. Merge all companion files from the installer for your region. Save a copy of the original map for use with an earlier slot.
4. Open QUICK → APRS MAP on the radio. Drag with one finger and use + or − to zoom. Tap the location button to recenter or hold it for about half a second to show the arrow keys. Tap the map to hide the arrows.

地图数据 © OpenStreetMap contributors (ODbL). [OpenStreetMap](https://www.openstreetmap.org/copyright) · [Geofabrik](https://download.geofabrik.de/) · [OSM.Asia](https://osm.asia/)
