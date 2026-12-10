# IC-705 v1.9.1

2026-12-10 · 日版 J140 / 欧／美版 E140 · 原厂底包 Icom 1.40。

**APRS 地图和 iGate 为试验功能。APRS maps and iGate are experimental features.**

[转换与安装](https://bi1bif.github.io/IC-705-Firmware/) · [完整摘要与验证范围](converter/verification-v1.9.1.json) · [地图说明](IC705_MAPS.md)

## 修复内容 / Changes

修复｜FUNCTION 菜单切换 APRS 时可能卡死，AUTO BCN 设置与顶栏 BCN 显示不同步。

修复｜从 APRS 全屏地图返回后，台站弹窗小地图丢失、接收列表或主界面控件显示异常。

修复｜反复进出地图时图片对象未正确释放、图形资源逐步耗尽；恢复进入地图和 LCD 复制时的裁切状态。

调整｜弹窗方位箭头间距；地图不可用时恢复原厂罗盘。

修复｜网页转换广东等高密度地图数据时触发处理上限的问题。恢复固件和地图转换，保留地图格式和语言选择。

说明｜APRS 地图和 iGate 为试验功能，仍在持续优化。此次修复已完成两区台架回归，真机长时间运行及偶发冻结仍需继续验证。升级时请同时拷贝安装 ZIP 中的四个配套 BIN，保留旧 BIN 供另一槽使用。

Fixed — A possible freeze when changing APRS in FUNCTION, and AUTO BCN settings falling out of sync with the header indicator.

Fixed — The station popup mini-map disappearing after leaving the full-screen map, and incomplete RX List or radio-screen controls on return.

Fixed — Image objects leaking across repeated map entry/exit. Restored clipping state during map entry and LCD copies.

Changed — Bearing-arrow spacing, with the factory compass restored when a map is unavailable.

Fixed — Processing limits encountered with dense map extracts such as Guangdong. Firmware and map conversion are available again, with the existing format and language options retained.

Note — APRS maps and iGate are experimental features and remain under active refinement. Both regions passed emulated regression checks; long hardware sessions and intermittent freezes still require further verification. Copy all four matching BIN files from the installation ZIP when upgrading, and retain older BIN files for the other slot.

## 安装 / Installation

网页输入必须是对应地区的原厂 Icom 1.40 DAT，已经安装 v1.9.0 或原厂 1.41 的电台也使用该底包转换。下载的安装 ZIP 内有正式 DAT 和四个配套 BIN；把整个 IC-705 文件夹合并到卡根目录，保留地图、日志、图片和旧槽所需的旧 BIN。地图单独转换；同一个地图 ZIP 的 ATLAS.IDX、OVERVIEW.MAP 与所有详情 MAP 均放在 IC-705/MAPS/，不要混用不同地图包的索引。

Use the matching original Icom 1.40 DAT as webpage input, even when upgrading a radio running v1.9.0 or factory 1.41. Extract the complete installation ZIP to the card root and merge IC-705/. Copy its DAT and all four BIN files, retaining maps, logs, pictures and older BIN files needed by the other slot. Map conversion is separate; keep all MAP files and ATLAS.IDX from the same atlas together in IC-705/MAPS/.

| 地区 / Region | 可刷文件 / DAT | SHA-256 |
|---|---|---|
| J140 | `705J140V1-9-1.dat` | `6f9caf7e9a06543cdb14270b36b5ac079a9c030eb3bc30cc096ca913e7441382` |
| E140 | `705E140V1-9-1.dat` | `93f9c6814456c086559e536a1491ab11652f6fbf925b54179341ecfafea44890` |

地图组件保留唯一的 ISNJ194.BIN / ISNE194.BIN 名称和已验收字节，整包、开机及 Version 使用 v1.9.1。这样不会覆盖旧槽曾使用的同名组件。

The map components retain their unique ISNJ194.BIN / ISNE194.BIN names and qualified bytes, while the installation package, startup and Version screens use v1.9.1. Older slot resources remain distinct.

## 验证边界 / Verification scope

最终两区 DAT 从 v1.9.0 和上一份 A/B 包升级、双槽冷启、POWER 双向切换、看门狗、旧槽冷启动后进入原厂更新页均通过。59 个字库扇区保持不变；FT8/FT4 首次列头、完整原厂键盘和 DMR/YSF/P25 信息行已核对原生截图。每区 120 次原厂图形资源循环及 20 次列表→弹窗→全屏→返回→HOME 操作，60 个地图／预览对象全部释放，两个 LCD 缓冲的控件和频率像素保持一致。加载中返回、无图、读取失败、无卡、无定位和图形释放重试亦有回放。

The final regional DATs passed upgrades from v1.9.0 and the previous A/B package, both cold slots, short/long POWER, watchdog, and native update-menu access after booting the previous slot. Native screenshots cover formal version labels, FT/keyboards and decoded digital-voice text. Each region passed 120 native graphics-resource cycles and 20 full map UI cycles, releasing all 60 map/preview objects. Loading, missing-map/card/fix, read-error and failed-cleanup retry cases were replayed.

电脑台架模拟 SD、GPS、音频、WLAN、GPU 完成和 LCD 扫描。真机长时间运行、TF 卡时延、偶发冻结及各模式空口条件仍需持续确认，不能据台架结果声称全部现场问题已消失。广东 176,773,790 B PBF 在浏览器约 60 秒转换，输出 23,805,820 B ZIP；北京、摩纳哥及 ZIP CRC／地图格式回归通过。

Physical-radio timing, long sessions, intermittent field freezes and over-the-air behavior remain subject to further confirmation. Browser conversion was exercised with Guangdong, Beijing and Monaco, including real progress, ZIP CRC and map-format readback.

[相关源代码快照](converter/IC-705-v1.9.1-Source.zip)不包含原厂固件；完整构建仍依赖原厂底包与项目已记录的先前补丁布局。
