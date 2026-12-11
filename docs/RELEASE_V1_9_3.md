# IC-705 v1.9.3

2026-12-11 · 日本 J140 · Icom 1.40 原厂底包 / Original Icom 1.40

新增｜日版支持 PBF 生成的快速矢量地图，保留兼容栅格地图。加强地名、台站标记、比例尺和位置弹窗显示。

优化｜地图首帧、平移和缩放。远景保留主要道路和地名，减少标签与道路重叠。转换页和 Agent 提示词使用同一套远景规则。

修复｜APRS-IS 与地图占用内存时，SSTV 接收可能提示不可用。退出 SSTV 后恢复网络模块的常规加载。

修复｜航空 AM 下启用 ACARS 后打开 QUICK 可能卡死，以及 SSTV 历史字样和数字语音模式标识偶发显示异常。

说明｜日版 J140 更新至 v1.9.3，欧／美版 E140 沿用 v1.9.2。APRS 地图和 APRS-IS 联网为试验功能。升级请复制 DAT 和四个配套 BIN，保留旧槽使用的 BIN。

Added — Fast PBF-derived vector maps for J140 alongside compatible raster maps. Improved place names, station markers, scale and position popups.

Improved — First map frame, panning and zooming. Wide views prioritize major roads and place names to reduce clutter. The web converter and Agent prompt use the same overview rules.

Fixed — SSTV receive could be unavailable when APRS-IS and maps held the necessary memory. Normal network module loading resumes on leaving SSTV.

Fixed — A possible QUICK menu freeze after enabling ACARS in airband AM, and intermittent SSTV history captions and digital voice mode labels.

Note — J140 is updated to v1.9.3. E140 remains on v1.9.2. APRS maps and APRS-IS connectivity are experimental. Copy the DAT and all four matching BIN files and keep files used by the other slot.

## 地图安装 / Map installation

日版选快速矢量，解压后保留 `IC-705/MAPS/BJVEC.MAP`。兼容栅格可同卡保留，需将同包的索引和详情图一起复制。欧／美版选兼容栅格。APRS-IS 联网可接收附近台站，并在配置后报告本机位置。

On J140, the fast vector map installs as `IC-705/MAPS/BJVEC.MAP`. The same card can keep a raster atlas with its matching index and detail files. E140 uses the compatible raster option. APRS-IS connectivity receives nearby stations and can report this radio's position when configured.

[转换页 / Converter](https://bi1bif.github.io/IC-705-Firmware/#converter) · [校验值 / Checksums](converter/verification-v1.9.3.json) · [源码 / Sources](converter/IC-705-v1.9.3-Source.zip)
