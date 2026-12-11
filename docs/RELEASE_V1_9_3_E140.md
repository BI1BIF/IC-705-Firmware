# IC-705 v1.9.3

2026-12-12 · 欧／美版 E140 / Europe/US E140 · Icom 1.40 原厂底包 / Original Icom 1.40

新增｜欧／美版 E140 支持流畅矢量 APRS 离线地图，可以直接使用与日版相同的 BJVEC.MAP。保留兼容栅格地图。

优化｜同步日版的远景道路与地名、全屏平移缩放及台站位置小地图。矢量覆盖之外可使用同卡的兼容栅格。

修复｜APRS-IS 与地图占用内存时，SSTV 接收可能提示不可用。接收启动时按需交还内存，退出后恢复联网模块。

说明｜两区正式版本均为 v1.9.3。APRS 地图和 APRS-IS 联网为试验功能。升级请复制 DAT 和四个匹配 BIN，并保留旧槽使用的 BIN。

Added — E140 now reads smooth offline APRS vector maps and shares the same BJVEC.MAP as J140. Compatible raster maps remain available.

Improved — Overview roads and place names, full-screen panning and zoom, and the station position inset now follow the J140 map behavior. Raster maps on the same card can cover areas outside the vector map.

Fixed — SSTV receive could be unavailable while APRS-IS and maps held the required memory. Memory is released as needed when receive starts, and normal network module loading resumes when SSTV closes.

Note — Both regions are on v1.9.3. APRS maps and APRS-IS connectivity are experimental. Copy the DAT and all four matching BIN files and keep files used by the other slot.

已完成最终 DAT 的台架验收。实体 TF 卡读写时延和旋钮手感待现场复测。

The final DAT passed bench verification. Physical TF-card timing and dial response await on-device confirmation.

[转换页 / Converter](https://bi1bif.github.io/IC-705-Firmware/#converter) · [校验值 / Checksums](converter/verification-E140-v1.9.3.json) · [源码 / Sources](converter/IC-705-E140-v1.9.3-Source.zip)
