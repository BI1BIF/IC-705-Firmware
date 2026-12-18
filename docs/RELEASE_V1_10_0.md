# IC-705 v1.10.0

[转换页 / Converter](https://bi1bif.github.io/IC-705-Firmware/) · [GitHub Release](https://github.com/BI1BIF/IC-705-Firmware/releases/tag/v1.10.0)

**2026-12-18 · v1.10.0 · J140 / E140**

新增｜FUNCTION 第 2 页增加天气与短波传播入口。连接 WLAN 后可查看天气预报、昼夜分布和波段传播信息，支持中英文。

改进｜APRS 全屏地图显示频率、模式和航向。无定位时也能打开地图，有上次有效位置时优先使用。恢复定位后可跟随本机，手动平移后点定位键回中。

修复｜地图缩放时主旋钮误调频率、退出地图后 APRS 回频及 FUNCTION 刷新异常。修复 FT8／FT4 返回模式、偏好保存和 APRS 回复键盘问题。

修复｜隔离 SSTV 接收队列与功能切换代码，修复接收时打开 TX 图片可能导致的死机。改善 APRS、数字语音、FT 和 SSTV 连续切换时的内存释放与等待处理。

安装｜用对应地区原厂 1.40 DAT 转换，将 ZIP 内整个 IC-705 文件夹合并到卡根目录，包括 BIN、APP 和 LANG。保留旧槽文件及原有地图，无需重转。APRS 地图和 APRS-IS 联网为试验功能。

GitHub 反馈｜#59 修复加载 FT 后，APRS 新建消息按 ENT 直接返回的问题，恢复编辑、确认和 Send 流程。#15 修复 FT8／FT4 英文设置无法保存的问题，重启后保留语言及已有偏好。#62 修复 APRS-IS 开启后 ACARS 无法启用的资源切换问题，两区双槽的连续开关、延迟读卡、退出和返回 FM 已通过台架。

仍待核实｜#38 SSTV 在 SSB 下无法接收，合成音频的 USB 双槽接收回放通过，实际射频及音频门控仍待故障录音和真机确认。#53 欧／美版 DMR 接收无声尚未定位，本次不标记为已修复。

Added | Open weather and HF propagation from FUNCTION page 2. Connect to WLAN for forecasts, day and night coverage and band conditions. Chinese and English are available.

Improved | The full-screen APRS map shows frequency, mode and course. Open it without a GPS fix and use the last valid position when available. Tap the location button after panning to resume tracking.

Fixed | Using the dial to zoom no longer retunes the radio. Fixed APRS frequency recovery and FUNCTION refresh after leaving the map, FT8/FT4 mode restoration and preference saving, and the APRS reply keyboard.

Fixed | Separated the SSTV receive queue from the switching code to address a freeze when opening TX pictures during reception. Improved memory release and waiting when switching between APRS, digital voice, FT and SSTV.

Install | Convert the original regional Icom 1.40 DAT. Merge the entire IC-705 folder into the card root, including BIN files and the APP and LANG folders. Keep old slot files and maps. No map conversion is needed for this update. APRS maps and APRS-IS connectivity are experimental.

GitHub feedback | #59 fixes APRS New Message returning immediately after ENT once FT has been loaded, restoring editing, review and Send. #15 fixes FT8/FT4 English preferences failing to save, retaining language and existing preferences after restart. #62 fixes resource switching that prevented ACARS from starting while APRS-IS was enabled. Both regional slots passed repeated on/off, delayed card reads, cancellation and return-to-FM bench replays.

Still under investigation | #38 SSTV reception in SSB passed synthetic-audio USB replays in both slots. RF and hardware audio gating still need a failure recording and on-radio confirmation. #53 DMR reception with no sound on E140 remains unresolved and is not listed as fixed.

## 安装 / Installation

请选择本机地区的 Icom **1.40 原厂 DAT**。即使电台已安装 1.41 或旧补丁，转换也要使用原厂 1.40。解压安装 ZIP，将整个 `IC-705` 文件夹合并到 TF 卡根目录。保留原有文件，特别是旧槽的 BIN、应用、地图和日志。然后在电台上打开 **MENU → SET → SD Card → Firmware Update**，选择下表中的 DAT。

Select the original Icom **1.40 DAT** for your region, even if the radio runs 1.41 or an earlier patch. Extract the installation ZIP and merge the whole `IC-705` folder into the card root. Keep the old slot’s files, maps and logs. Open **MENU → SET → SD Card → Firmware Update** on the radio and select the DAT below.

| 地区 / Region | IC-705/ | IC-705/APP/ |
|---|---|---|
| J140 | `705J140V1-10-0.dat`, `DVRX123.BIN`, `ISNJG45.BIN`, `FTJK01.BIN`, `ACJ219.BIN` | `WXJ10.APP`, `HFJ04.APP` |
| E140 | `705E140V1-10-0.dat`, `DV123.BIN`, `ISNEG45.BIN`, `FTEK02.BIN`, `ACE219.BIN` | `WXE10.APP`, `HFE04.APP` |

两区还需保留以下文件，安装 ZIP 已包含全部 12 个文件。
Both regional installers include all 12 files. Keep these shared files in their original folders.

- `IC-705/APP/` → `WXSCN1.BIN`, `HFROOT1.DER`, `BEARSSL.TXT`
- `IC-705/LANG/` → `SC16V1.FNT`, `SC16OFL.TXT`

## 验证 / Validation

两区均以 Icom 1.40 为底包。台架验证了从 v1.9.5 升级、A/B 两槽冷启动、长按 POWER 切槽、回到原厂更新页，以及 FT、APRS、数字语音、SSTV、ACARS 和天气／传播回放。以下 SHA-256 对应解压后的 DAT。

Both regions use Icom 1.40. Bench coverage includes upgrades from v1.9.5, both cold boots, long-POWER slot switching, return to the original update menu and replays for FT, APRS, digital voice, SSTV, ACARS and weather/HF propagation. SHA-256 values below refer to the extracted DAT files.

- `705J140V1-10-0.dat` · `d3852e9a8b9fcb6a2aa4ba682e54f8af5f14ee4d2392cf2d2f55684902b0ef96`
- `705E140V1-10-0.dat` · `c6713921af5f5f54be1f90463fab8a0fe7e715e9fb9f7f3086eb595cc56f2a9c`

台架模拟了外设和信号。实际射频收发、音频、不同 TF 卡和 WLAN 的时序以及长时间稳定性仍需真机验证。

The bench simulates peripherals and signals. Live RF, audio, timing with different cards and WLAN environments, and extended operation still need on-radio checks.
