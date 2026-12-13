# IC-705 v1.9.5 · J140 / E140

2026-12-13 · Icom 1.40

[转换页 / Converter](https://bi1bif.github.io/IC-705-Firmware/) · [地图 / Maps](IC705_MAPS.md) · [SHA-256](converter/verification-v1.9.5.json) · [源码 / Sources](converter/IC-705-v1.9.5-Source.zip)

优化｜APRS 地图平移时复用已绘区域，优先补画边缘。优化连续拖动、反向拖动和旋钮缩放时的读卡与重绘。

新增｜全屏地图和位置弹窗的地名改用灰度细描边。转换页可选中文、英文或当地名称，支持搜索和下拉选择城市。修复部分 PBF 未写入范围信息时误报城市越界的问题。

修复｜WLAN 启动时短暂中断后，已启用的 APRS-IS 可重新连接。手动位置变化后更新附近台站的订阅范围。修复 ACARS 飞机图标缺失和切换时 APRS／BCN 顶栏残影。

安装｜将安装包中的 DAT 和四个 BIN 一起放入 IC-705，保留旧槽所需的 BIN。旧地图仍可用。要显示新版地名，请先升级固件和卡件，再用原 PBF 转图并备份替换 IC-705/MAPS/BJVEC.MAP。APRS 地图和 APRS-IS 联网为试验功能。

Improved | APRS maps reuse the visible area and redraw exposed edges first. This reduces work during continuous panning, direction changes and zooming with the dial.

Added | Full-screen maps and location popups now use outlined grayscale labels. Choose Chinese, English or local names and search or select a city from the dropdown. The converter now checks node coordinates when a PBF lacks bounds, avoiding false out-of-area errors.

Fixed | APRS-IS can reconnect after a brief WLAN interruption at startup when enabled. Changing your manual position refreshes the nearby-station filter. The ACARS aircraft icon now appears correctly and switching modes clears stale APRS/BCN indicators.

Install | Copy the DAT and all four BIN files from the installation ZIP into IC-705. Keep the other slot’s BIN files. Existing maps still work. For clearer labels, upgrade the firmware and BIN files first, reconvert the original PBF, then back up and replace IC-705/MAPS/BJVEC.MAP. APRS maps and APRS-IS connectivity are experimental.

## 验收 / Verification

日版和欧／美版分别用原厂 1.40 在浏览器生成安装 ZIP，核对 DAT 与四个 BIN。两区最终固件通过 A/B 升级、双向切槽、旧槽原厂更新入口及原生界面回放。地图操作、FT8／FT4 自动通联和日志、APRS 消息、SSTV、CW、ACARS 和数字语音在电脑台架验证。两组 PBF 经网页实转，校验了全屏灰度地名与 MPN2 弹窗索引、地图分层和 ZIP 完整性。

Both regional installers were generated in the browser from original Icom 1.40 files. The DAT and all four matching BIN files were verified. Bench tests covered A/B upgrades, switching both ways, access to the original updater after switching back, native displays, map gestures, FT8/FT4 sequencing and logs, APRS messages, SSTV, CW, ACARS and digital voice. Two PBF sets were converted in the browser and checked for grayscale labels, MPN2 popup captions, zoom levels and ZIP integrity.

不同 TF 卡的读写延迟、休眠唤醒和无线电现场表现仍需实机确认。

TF-card latency, wake from sleep and live RF behavior need further on-device checks.
