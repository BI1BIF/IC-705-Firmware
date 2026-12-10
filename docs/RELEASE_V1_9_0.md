# IC-705 v1.9.0

2026-12-10 · 日版 J140 / 欧／美版 E140 · 原厂底包 Icom 1.40。

[固件转换与安装](https://bi1bif.github.io/IC-705-Firmware/) · [地图说明](IC705_MAPS.md) · [更新日志](converter/release-notes.json)

转换前选择对应地区的原厂 1.40 DAT。已有 v1.8.1 也使用原厂 DAT 作网页输入。下载的安装 ZIP 包含同版固件及四个配套 BIN；完整解压至 TF 卡根目录，合并 `IC-705/`，保留旧槽文件。地图 ZIP 另行转换、安装。

| 地区 | 可刷文件名 | 最终 DAT SHA-256 |
|---|---|---|
| J140 | `705J140V1-9-0.dat` | `9c125e7fd6764e1b86294f9f3051ab82a0d59abdadd698894559bfd150641311` |
| E140 | `705E140V1-9-0.dat` | `70e56ffd4568acd1ee817f313d151f500964adf0ed60a6b8ad978246ff64b8b3` |

| 地区 | 配套 BIN（均放在 `IC-705/`） |
|---|---|
| J140 | `FTJ130.BIN`, `ACJ130.BIN`, `ISNJ162.BIN`, `DVRX123.BIN` |
| E140 | `FTE130.BIN`, `ACE130.BIN`, `ISNE162.BIN`, `DV123.BIN` |

两区 SSTV 均有收发历史、JPG 保存、回看与放大；RE TX 只选择待发图片，点 SEND 才发射。

最终 DAT 的电脑台架覆盖从公开 v1.8.1 及先前 A/B 包更新、两槽冷启动、长按 POWER 双向切槽、旧槽原厂更新入口、短名文件列表、开机／Version、59 个原厂字库扇区、FT8／FT4 与键盘、数字语音信息行、APRS 地图缩放和退出。两区同样的 SSTV 历史操作在两个槽位分别回放，包含无卡恢复及任务退出。网页生成的安装 ZIP 另按 DAT 与每个 BIN 的摘要校验。

台架包含模拟 SD、GPS、音频和 WLAN 状态。真实 TF 卡速度、LCD／GPU 时序、现场 WLAN 条件、长时间运行以及各模式的逐项空口互通仍受现场条件影响，不能把模拟回放当作全部 RF 验证。

The final regional DATs passed native updater, A/B cold-start and rollback, stock update-entry, short-filename, version display, font-preservation, FT/keyboards, decoded digital-voice information, APRS zoom and exit, and matched SSTV history-operation replays. Browser-generated installers are checked file by file against the qualified DATs and BINs. SD/GPS/audio/WLAN peripherals are modeled on the bench; this does not establish every physical-card timing or over-the-air case.

[本次相关源代码快照](converter/IC-705-v1.9.0-Source.zip)保留地区布局及摘要；完整固件重建仍依赖对应原厂底包和已记录的先前补丁布局。原厂固件不包含在源码或补丁发行包中。
