# IC-705 v1.10.0

[转换页 / Converter](https://bi1bif.github.io/IC-705-Firmware/) · [GitHub Release](https://github.com/BI1BIF/IC-705-Firmware/releases/tag/v1.10.0)

**2026-12-18 · v1.10.0 · J140 / E140**

新增｜天气预报与短波传播功能，支持中英文显示。

改进｜APRS 全屏地图增加频率、模式和航向显示，支持上次位置恢复、定位跟随和平移后回中。优化 APRS、数字语音、FT 和 SSTV 连续切换时的资源释放。

修复｜地图缩放误调频率、退出地图后 APRS 回频及 FUNCTION 刷新异常；FT8／FT4 返回模式异常及英文设置无法保存；加载 FT 后 APRS 新建消息按 ENT 直接返回；开启 APRS-IS 后 ACARS 无法启用；SSTV 接收时打开 TX 图片可能死机。

安装｜日版和欧／美版均提供完整安装包，包含 DAT、配套 BIN、APP 和 LANG 文件。原有地图可继续使用。

Added | Weather forecasts and HF propagation, with Chinese and English displays.

Improved | The full-screen APRS map displays frequency, mode and course, restores the last position, follows the radio and recenters after panning. Improved resource release when switching between APRS, digital voice, FT and SSTV.

Fixed | Map zoom retuning the radio; APRS frequency recovery and FUNCTION refresh after leaving the map; FT8/FT4 mode restoration and English preferences failing to save; APRS New Message returning immediately after ENT once FT was loaded; ACARS failing to start while APRS-IS was enabled; a possible freeze when opening TX pictures during SSTV reception.

Installation | Complete installers for J140 and E140 include the DAT, matching BIN files, APP and LANG files. Existing maps remain usable.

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
