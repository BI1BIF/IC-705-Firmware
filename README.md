# IC-705 固件 · IC-705 Firmware


**v1.10.0 · 日版 J140 / 欧／美版 E140 · 2026-12-18**

**APRS 地图和 APRS-IS 联网为试验功能。APRS maps and APRS-IS connectivity are experimental.**

BI1BIF 的非官方 IC-705 固件补丁。两区均支持天气和短波传播、 FT8／FT4、APRS 离线地图与 APRS-IS 联网、SSTV 收发历史、CW、ACARS 和数字语音接收，保留长按 POWER 的 A/B 切槽。

Unofficial IC-705 firmware patches for Japan J140 and Europe/US E140. Both regions support weather and HF propagation, FT8/FT4, offline APRS maps and APRS-IS connectivity, SSTV RX/TX history, CW, ACARS, digital-voice reception and long-POWER A/B slot switching.

**[打开正式转换页 · Open converter](https://bi1bif.github.io/IC-705-Firmware/)** · [发布与验证 · Release and validation](docs/RELEASE_V1_10_0.md) · [地图使用 · Map guide](docs/IC705_MAPS.md)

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

网页将一个或多个 OSM PBF 合并为一份流畅矢量地图，提供中英文 Agent 提示词。解压后应有 `IC-705/MAPS/BJVEC.MAP`。旧地图仍可用。从 v1.9.5 升级无需重转地图。全屏地图可单指拖动，轻点定位回中，长按约半秒展开方向键。

The converter combines one or more OSM PBF files into a single smooth vector map at `IC-705/MAPS/BJVEC.MAP`. Agent prompts are available in Chinese and English. Existing maps still work. No map reconversion is needed when upgrading from v1.9.5. Drag the full-screen map with one finger, tap the location button to recenter or hold it for about half a second to show the arrow keys.

[历史发行 · Previous releases](https://github.com/BI1BIF/IC-705-Firmware/releases) · [本次源码 · Release source](docs/converter/IC-705-v1.10.0-Source.zip) · [支持项目 · Support](https://ko-fi.com/bi1bif)

## 补丁使用与分发 · Patch use and distribution

本项目的 IC-705 补丁在项目页面免费提供。欢迎大家交流使用，也请尊重本项目和上游作者的署名。未经授权，请勿复制本项目的原创代码、补丁或文档用于销售、付费下载或捆绑销售。改名、换包装，或将这些内容并入其他版本后出售，同样需要取得授权。项目使用的第三方代码、字体、图标和数据，按各自原许可使用。

This project’s IC-705 patches are available free of charge on the project website. We welcome their use and discussion. Please credit this project and its upstream authors. You need permission to copy this project’s original code, patches or documentation for sale, paid downloads or sale as part of a bundle. This also applies if you rename or repackage the material, or include it in another version you sell. Third-party code, fonts, icons and data are subject to their respective licenses.

## 电台功能 · Radio features

| 功能 / Feature | 中文 | English |
| --- | --- | --- |
| WX / PROP | 连接 WLAN，在 FUNCTION 第 2 页查看天气和短波传播。 | Connect to WLAN and open FUNCTION page 2 for weather and HF propagation. |
| ACARS · J140 / E140 | 航空波段 AM 下，从 FUNCTION 第 2 页开启接收，再从 QUICK → ACARS RX List 查看航班和报文。 | In airband AM, enable reception on FUNCTION page 2 and open QUICK → ACARS RX List to browse flights and messages. |
| CW DECODE | 在 CW 模式下查看译文、速度和波形；点 HOLD/CLR 可冻结译文，长按清屏。 | Read decoded Morse text, speed and waveform in CW mode. Tap HOLD/CLR to freeze the text, or hold it to clear. |
| SSTV RX | 在 PICTURE → SSTV 自动识别模式，使用 SAVE/HIST 保存、回看图片。Robot 36 收到帧头后可在短暂衰落中保留行号。 | Open PICTURE → SSTV for automatic mode detection. SAVE/HIST saves and recalls images. After a valid header, Robot 36 retains the scan position through short fades. |
| SSTV TX | 从 SD 卡选图并确认，点 MODE 选模式，返回后点 SEND 发射。 | Select and confirm a photo from the SD card, choose a mode under MODE, then return and tap SEND. |
| FT8 / FT4 | MODE → FT8/4，十行守听和通联状态同屏，手动、半自动、全自动三档，支持多人来叫时点选；日志存入 SD 卡。 | Open MODE → FT8/4 for on-screen status, manual, semi-auto and full-auto operation, and caller selection. Completed QSOs are logged to the SD card. |
| APRS | 普通 FM 下支持 1200 波特收发、台站和接收记录、双向短消息、手动及自动信标。通过 GPS → GPS TX Mode → APRS 选择仅接收或收发。 | In FM, use 1200-baud APRS RX/TX, station and packet lists, two-way messages and manual or automatic beacons. Select RX Only or RX & TX under GPS → GPS TX Mode → APRS. |
| 数字语音接收 / Digital voice RX | 数字语音接收：支持明文 DMR、YSF（C4FM）和常规 P25 Phase 1。通过 MODE 的 DV 键循环切换，需保留安装 ZIP 中对应地区的数字语音 BIN。 | Digital voice reception covers clear DMR, YSF (C4FM) and conventional P25 Phase 1. Cycle through them with the MODE menu’s DV key. Keep the matching digital-voice BIN from the installation ZIP in IC-705/. |

[安装说明 · Installation guide](https://bi1bif.github.io/IC-705-Firmware/#sd-files) · [按地区下载安装 ZIP · Regional installation ZIPs](https://bi1bif.github.io/IC-705-Firmware/#converter) · [数字语音源码与许可 · Digital voice sources and licenses](docs/converter/digital-voice-source.zip)

**23 种收发模式 / 23 RX and TX modes**

Robot 36/72 · Martin M1–M4 · Scottie S1/S2/DX · Wraase SC2-180 · PD50/90/120/160/180/240/290 · BW 8/12/24 · Pasokon P3/P5/P7

TX3 已收到 CW 和 SSTV 的真机使用反馈。TX4 的 23 种发送模式已通过模拟面板点选和整帧音频验证，新增模式的逐项射频互收仍待完成。

Operators have tested CW and SSTV on hardware with TX3. All 23 TX4 modes passed emulated menu selection and full-frame audio tests. Over-the-air checks for the added modes are still pending.

## 更新日志 · Release notes

补丁统一使用 **v主版本.功能版本.修订号**。重大升级递增第一位，新增功能递增第二位，修复递增第三位。日版 J140 和欧／美版 E140 的同一次更新共用一个版本号。

Patch releases use **vMAJOR.MINOR.PATCH**. Major upgrades, new features and fixes increment the first, second and third numbers respectively. Regional builds of the same release share a version.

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

**2026-12-13 · v1.9.5 · J140 / E140**

优化｜APRS 地图平移时复用已绘区域，优先补画边缘。优化连续拖动、反向拖动和旋钮缩放时的读卡与重绘。

新增｜全屏地图和位置弹窗的地名改用灰度细描边。转换页可选中文、英文或当地名称，支持搜索和下拉选择城市。修复部分 PBF 未写入范围信息时误报城市越界的问题。

修复｜WLAN 启动时短暂中断后，已启用的 APRS-IS 可重新连接。手动位置变化后更新附近台站的订阅范围。修复 ACARS 飞机图标缺失和切换时 APRS／BCN 顶栏残影。

安装｜将安装包中的 DAT 和四个 BIN 一起放入 IC-705，保留旧槽所需的 BIN。旧地图仍可用。要显示新版地名，请先升级固件和卡件，再用原 PBF 转图并备份替换 IC-705/MAPS/BJVEC.MAP。APRS 地图和 APRS-IS 联网为试验功能。

Improved | APRS maps reuse the visible area and redraw exposed edges first. This reduces work during continuous panning, direction changes and zooming with the dial.

Added | Full-screen maps and location popups now use outlined grayscale labels. Choose Chinese, English or local names and search or select a city from the dropdown. The converter now checks node coordinates when a PBF lacks bounds, avoiding false out-of-area errors.

Fixed | APRS-IS can reconnect after a brief WLAN interruption at startup when enabled. Changing your manual position refreshes the nearby-station filter. The ACARS aircraft icon now appears correctly and switching modes clears stale APRS/BCN indicators.

Install | Copy the DAT and all four BIN files from the installation ZIP into IC-705. Keep the other slot’s BIN files. Existing maps still work. For clearer labels, upgrade the firmware and BIN files first, reconvert the original PBF, then back up and replace IC-705/MAPS/BJVEC.MAP. APRS maps and APRS-IS connectivity are experimental.

**2026-12-12 · v1.9.4 · J140 / E140**

优化｜APRS 全屏地图支持单指拖动。短按定位回到本机，长按约半秒展开方向键。侧栏更简洁，指北和比例尺常显。

优化｜矢量道路改用灰蓝配色并加入抗锯齿。台站呼号随缩放和密度调整，优先显示选中和近期台站。拖动时预绘边缘，缩放时提前读取地图数据。

修复｜FT8／FT4 自动找台和回复时，减少因报文稍晚到达而错过下一时隙的情况。改善通联查重，修复部分读卡异常导致日志重复写入的问题。

修复｜欧／美版补齐 APRS 同一消息编号的新内容可再次回复、重启后恢复发件历史，以及 SSTV 收发历史和数字模式标识的显示修复。

安装｜将安装 ZIP 内的 DAT 和四个 BIN 一起复制到 IC-705 目录，保留旧槽使用的 BIN。原有地图无需重转。网页统一生成流畅矢量地图。APRS 地图和 APRS-IS 联网为试验功能。

Improved — Drag the full-screen APRS map with one finger. Tap the location button to recenter or hold it for about half a second to show the arrow keys. A simpler sidebar leaves the north arrow and scale visible.

Improved — Vector roads now use anti-aliased blue-gray lines. Callsign placement follows zoom and station density, favoring selected and recent stations. The radio pre-draws map edges when panning and prefetches data when zooming.

Fixed — FT8/FT4 automatic station selection and replies are less likely to miss the next slot when a decode arrives slightly late. Duplicate checks are faster for recent contacts. A partial card read could cause a contact to be logged twice.

Fixed — E140 now lets you reply to new APRS messages that reuse a message ID and restores sent history after restart. Display fixes cover SSTV RX/TX history and digital mode labels.

Installation — Copy the DAT and all four BIN files from the installer ZIP into IC-705. Keep the BIN files used by the other slot. Existing maps work without reconversion. The website now generates smooth vector maps exclusively. APRS maps and APRS-IS connectivity are experimental.

**v1.9.3 · J140 / E140**

日版 J140 · 2026-12-11

新增｜日版支持 PBF 生成的快速矢量地图，保留兼容栅格地图。加强地名、台站标记、比例尺和位置弹窗显示。

优化｜地图首帧、平移和缩放。远景保留主要道路和地名，减少标签与道路重叠。转换页和 Agent 提示词使用同一套远景规则。

修复｜APRS-IS 与地图占用内存时，SSTV 接收可能提示不可用。退出 SSTV 后恢复网络模块的常规加载。

修复｜航空 AM 下启用 ACARS 后打开 QUICK 可能卡死，以及 SSTV 历史字样和数字语音模式标识偶发显示异常。

修复｜回复第一条 APRS 短消息后，同一台站再次发来新消息时可继续使用 Reply。TF 卡保存收发历史，重启后可回看。

欧／美版 E140 · 2026-12-12

新增｜欧／美版 E140 支持流畅矢量 APRS 离线地图，可以直接使用与日版相同的 BJVEC.MAP。保留兼容栅格地图。

优化｜同步日版的远景道路与地名、全屏平移缩放及台站位置小地图。矢量覆盖之外可使用同卡的兼容栅格。

修复｜APRS-IS 与地图占用内存时，SSTV 接收可能提示不可用。接收启动时按需交还内存，退出后恢复联网模块。

说明｜两区正式版本均为 v1.9.3。APRS 地图和 APRS-IS 联网为试验功能。升级请复制 DAT 和四个匹配 BIN，并保留旧槽使用的 BIN。

Japan J140 · 2026-12-11

Added — Fast PBF-derived vector maps for J140 alongside compatible raster maps. Improved place names, station markers, scale and position popups.

Improved — First map frame, panning and zooming. Wide views prioritize major roads and place names to reduce clutter. The web converter and Agent prompt use the same overview rules.

Fixed — SSTV receive could be unavailable when APRS-IS and maps held the necessary memory. Normal network module loading resumes on leaving SSTV.

Fixed — A possible QUICK menu freeze after enabling ACARS in airband AM, and intermittent SSTV history captions and digital voice mode labels.

Fixed — Reply stays available when the same APRS station sends a new message after your first reply. Received and sent message history is saved to the TF card and can be viewed after restarting.

Europe/US E140 · 2026-12-12

Added — E140 now reads smooth offline APRS vector maps and shares the same BJVEC.MAP as J140. Compatible raster maps remain available.

Improved — Overview roads and place names, full-screen panning and zoom, and the station position inset now follow the J140 map behavior. Raster maps on the same card can cover areas outside the vector map.

Fixed — SSTV receive could be unavailable while APRS-IS and maps held the required memory. Memory is released as needed when receive starts, and normal network module loading resumes when SSTV closes.

Note — Both regions are on v1.9.3. APRS maps and APRS-IS connectivity are experimental. Copy the DAT and all four matching BIN files and keep files used by the other slot.

**2026-12-10 · v1.9.2 · J140 / E140**

修复｜航空波段 AM 下，FUNCTION 第 2 页点击 ACARS 可能卡死。SD 卡还在加载时，点一次即可在加载完成后启动。

修复｜普通 FM 守听频率与 APRS 绑定频率不同时，地图和 iGate 文件可能反复读卡。

升级｜请复制安装 ZIP 内的 DAT 和四个配套 BIN。保留旧槽依赖的 BIN。

Fixed — A possible freeze when tapping ACARS on FUNCTION page 2 in airband AM. If the SD module is still loading, one tap now starts ACARS when it is ready.

Fixed — Repeated SD card access by the APRS map and iGate module while monitoring an FM frequency other than the one assigned to APRS.

Upgrade — Copy the DAT and all four matching BIN files from the installation ZIP. Keep the BIN files used by the other slot.

**2026-12-10 · v1.9.1 · J140 / E140**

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

**2026-12-10 · v1.9.0 · J140 / E140**

新增｜APRS 全屏离线地图、位置弹窗小地图及街道／地名。支持触屏和旋钮缩放、平移、台站与 iGate 标记，按位置自动选择区域地图。

新增｜WLAN 上的 APRS-IS／iGate 设置、状态、附近台站和本站位置上传，以及独立 iGate 信标提醒。

新增｜两区 SSTV 收发历史，按频率、时间、模式回看及放大。RE TX 只选图，按 SEND 才发射。

修复｜地图弹窗黑闪、退出后界面缺件、概览与详情图单格缩放不衔接。APRS 收报列表自动刷新，联网等候和掉线恢复跟随 WLAN 状态。

修复｜FT8／FT4 发射稍晚释放后的接收恢复、界面及键盘偶发缺字。改善数字语音的工作区、顶部模式徽标、解码信息刷新及退出释放。

优化｜SSTV 原厂 JPG 保存、TX 选图、Robot 36 对齐、预览与 SAVE 稳定性。ACARS 增加 100–600 km 六档雷达量程，修复 FUNCTION 第 2 页闪现。

调整｜FT8／FT4、ACARS、数字语音、地图／iGate 使用配套 TF 卡模块。网页转换后直接下载含 DAT 和四个地区 BIN 的安装 ZIP；新增同页多选 PBF 浏览器转图、地图源入口、独立 AI Agent 提示词及目录预览。地图文件留在本机浏览器，无需桌面工具。首页优先演示草桥地图／iGate，赞助入口以 Ko-fi 为主、微信赞赏为辅，两处均保留飘散爱心。原厂输入仍为 Icom 1.40，保留 v1.8.1 通联／日志修复和长按 POWER 的 A/B 切槽。

Added — Full-screen offline APRS maps and popup mini-maps with street/place names. Pan and zoom by touch or dial, see station/iGate markers, and select regional maps automatically by location.

Added — WLAN APRS-IS/iGate settings, status, nearby stations, position reporting and independent iGate beacon alerts.

Added — SSTV RX/TX history on both regions, with frequency/time/mode, browsing and zoom. RE TX selects a picture; SEND starts transmission.

Fixed — Popup map flashes, incomplete redraw after leaving the map and single-step overview/detail zoom transitions. APRS lists refresh on new packets; connection startup and recovery follow WLAN status.

Fixed — FT8/FT4 receive recovery after delayed transmit release and intermittent missing text in views/keyboards. Improved digital-voice workspace, mode badge/decoded-information refresh and cleanup on exit.

Improved — Native SSTV JPG saving and TX picture selection, Robot 36 alignment, RX preview and SAVE stability. ACARS has six radar ranges from 100 to 600 km and a fix for the second FUNCTION page flashing.

Changed — FT8/FT4, ACARS, digital voice and map/iGate use matching TF card modules. The webpage downloads one installation ZIP containing the DAT and four regional BIN files. Added same-page multi-PBF browser conversion, map sources, independent AI Agent prompts and folder preview. Maps stay in the browser with no desktop tool required. The homepage opens with Caoqiao map/iGate demos, and separate Ko-fi and WeChat support buttons both show floating hearts, with Ko-fi as the primary entry. Input remains original Icom 1.40; v1.8.1 contact/logging fixes and long-POWER A/B switching are retained.

**2026-12-03 · v1.8.1 · J140 / E140**

修复｜FT8／FT4 重发报告期间收到当前对台的 RR73，会在下一个可用发射时隙发送 73。完整送出 73 后写入一条 ADIF 通联记录，中途取消不记。

调整｜未应答台站在冷却期内重新呼叫 CQ 时显示白字，到期恢复淡黄。

调整｜确定本机发射时隙后，只采样、解码并实时显示对侧时隙。普通守听仍显示 A、B 两侧，历史保留已收报文。

Fixed — When RR73 from the current station arrives during a report retry, FT8/FT4 schedules 73 in the next available transmit slot. One ADIF contact is logged after 73 finishes. Cancelling the transmission leaves the log unchanged.

Changed — CQ from an unanswered station appears in white during its cooldown and returns to pale yellow when the cooldown expires.

Changed — Once the local transmit slot is set, FT8/FT4 samples, decodes and displays live messages from the opposite slot only. Listening mode shows both slots. History retains previously received messages.

**2026-12-01 · v1.8.0 · J140 / E140**

修复｜DMR、YSF 和 P25 接收。原厂录音任务延迟时可能整圈漏掉采样，导致没有来话信息和声音。现已在音频块到达时保存采样。原 v1.7.0 的 DMRRX.BIN 可继续使用。

新增｜FT8／FT4 的「DX标记」默认关闭。在操作模式第 2 页开启后，3,000 公里及以上的距离显示为淡紫色。开机和 Version 页显示当前槽位和整包版本。

调整｜FT8／FT4 的未通联 CQ 整条淡黄显示，已通联台站显示白色小勾。呼号和网格使用原厂键盘。全自动通联完成或达到尝试上限后优先寻找下一台，次数可设为 1–15。修正公里列头、页码和两位数次数的显示。

Fixed — DMR, YSF and P25 reception could lose complete turns of the audio buffer when the recorder task was delayed, leaving the call display and speaker silent. The receiver now saves each incoming audio block. The v1.7.0 DMRRX.BIN remains compatible.

Added — Enable DX MARKER on the second FT8/FT4 operating settings page to show distances of 3,000 km or more in light purple. It is off by default. Startup and Version now show the active slot and package version.

Changed — Unworked CQ messages are pale yellow. Worked stations have a white check mark. Callsign and grid entry use the stock keyboard. Full Auto searches for the next station after a completed contact or the attempt limit, adjustable from 1 to 15. Fixed the KM heading, page numbers and two-digit attempt counts.

**2026-11-29 · v1.7.0 · J140 / E140**

新增｜日版 J140 和欧／美版 E140 均支持 AB17 引导和 A/B 启动。升级写入另一槽，从原厂 1.40 或公开 v1.6.1 直升时会更新共用引导。关机后长按 POWER 开机可切换到另一有效槽，普通开机沿用上次选择。日版从带航司图标的私测版升级后，旧槽仍可启动并进入原厂更新页。该私测版 ACARS 依赖的共享资源已更换，收报请使用 v1.7.0 槽。

新增｜航空波段 AM 下，从 FUNCTION 第 2 页或 QUICK 开启 ACARS 接收。QUICK → ACARS RX List 可看雷达和航班列表，DETAIL 可翻阅近期报文。列表显示航司代码和接收时间。可识别部分标签 11、QQ 和 ADS-C 位置报文，结合本机位置显示距离和方位。退出列表恢复原频谱，音量、MULTI 和 TWIN PBT 浮层仍可操作。ACARS 接收期间暂停共用资源的 APRS／信标，停用后恢复。

调整｜FT8／FT4 设置首行「语言 / LANGUAGE」可切换中英文，两模式共用设置，有可写 SD 卡时跨重启保留。英文 QTH 优先显示全名，超宽时显示三字母缩写。修正标签、报文及呼号字距、中文标题底色和 A/B 倒计时叠字。右下齿轮进入设置，守听时保留十行报文。

修复｜从 NTP 校时返回后恢复 FT 守听，全自动通联需重新启动。全自动找台先观察一个接收时隙，有目标就应答，否则在下一可用发射时隙发 CQ。收到对台应答优先处理。双方报告齐全并互发普通 73 后，通联写入 FTLOG.ADI，重复收报不会重复记账。减少 LDPC 译码末轮的无效计算。

修复｜SSTV 保存后显示实际槽号。空槽、坏图和 SD 读写错误各有提示。保存失败会保留画布，可在原槽重试。新收图时清除旧提示。

调整｜提高 DMR、YSF、P25 接收播放音量，P25 提升最多。数字语音卡文件仍为 IC-705/DMRRX.BIN。转换后的 DAT 和配套 ZIP 下载名称带各自整包版本。欧／美版 E140 于 2026-11-29 补发，支持同版 ACARS 接收及上述更新。

Added — The AB17 bootloader and A/B startup on Japan J140 and Europe/US E140. Updates write to the other slot. A direct upgrade from factory 1.40 or the public v1.6.1 release also updates the shared bootloader. With the radio off, hold POWER at startup to switch to the other valid slot. A normal start uses the last selection. On J140, if upgrading from the private build with airline logos, its slot still boots and can open Firmware Update. Its ACARS module depends on the replaced shared data. Use the v1.7.0 slot for ACARS reception.

Added — Enable ACARS in airband AM from FUNCTION page 2 or QUICK. Open QUICK → ACARS RX List for the radar and flight list, then DETAIL for recent messages. Rows show carrier codes and reception times. Supported label 11, QQ and ADS-C position reports can show range and bearing from your station. Leaving the list restores the scope. Volume, MULTI and TWIN PBT overlays remain accessible. APRS and beacons that share resources pause during ACARS reception and resume when it is disabled.

Changed — Choose Chinese or English under 语言 / LANGUAGE in FT settings. FT8 and FT4 share the selection, which persists on a writable SD card. English QTH shows the full name when it fits and a three-letter abbreviation otherwise. Corrected callsign and message spacing, Chinese title backgrounds and overlapping A/B countdowns. The bottom-right gear opens settings from the ten-row receive screen.

Fixed — Returning from NTP time adjustment restores FT reception. Restart full auto to resume automatic contacts. Station search listens for one receive slot, answers a target if found or calls CQ in the next available transmit slot. Decoded replies take priority over repeat CQ. Exchanging plain 73 after both reports now logs the contact in FTLOG.ADI once. The decoder also skips redundant work in the final LDPC iteration.

Fixed — SSTV shows the saved slot number and distinguishes an empty slot, a bad image and an SD error. A failed save keeps the image on the canvas for a retry in the same slot. Receiving a new image clears old notices.

Changed — Increased DMR, YSF and P25 playback levels, with the largest increase for P25. The card file remains IC-705/DMRRX.BIN. Downloaded firmware and decoder ZIP names include their bundle version. The Europe/US E140 build was released on 2026-11-29, with ACARS reception and the changes listed above.

**2026-11-26 · v1.6.1 · J140 / E140**

修复｜FT8／FT4 从通联界面进入本台设置时偶发点按无响应；无法发射时，顶栏显示具体原因。修正手咪未按下时被误判为占用，按住实体手咪仍会阻止 FT 发射。

调整｜FT8 和 FT4 统一使用电台内置时钟，移除 FT 菜单中的“授时来源”。修正顶栏呼号字距，让待发、发送中和待确认报文更易读。

操作｜菜单各行的值对齐到同一列，子页顶栏显示菜单路径。本台设置中的音频频率可点 − 或 +，每次调整 50 Hz，范围为 200–2800 Hz。

Fixed — FT8/FT4 Station Settings could fail to open from the contact screen. The header now shows why a transmission was refused. A released microphone no longer falsely blocks FT transmission. Holding the microphone PTT still takes priority.

Changed — Both FT modes use the radio’s internal clock. The separate FT time-source selector has been removed. Callsign spacing in the header has been corrected for queued, on-air and confirmation messages.

Controls — Menu values align in one column and subpage headers show the menu path. In Station Settings, tap − or + to adjust the audio frequency in 50 Hz steps from 200 to 2800 Hz.

**2026-11-26 · v1.6.0 · J140 / E140**

新增｜FT8／FT4 的自动通联可启用定时休息，从启动本轮全自动起算，含找台和守听，运行 45 分钟后守听 5 分钟，再按原工作类型继续。本台可输入 4、6 或 8 位网格，日志保留完整网格，标准空口报文发送前 4 位。

新增与调整｜全自动选台可包含或排除呼号字头，并按接收顺序、信号或距离优先。未应答目标可设当天或 10／30／60 分钟冷却。发射时可翻看接收列表和日志，接收倒计时失去有效授时时显示 --.-s。

调整｜FT8／FT4 的 A／B 时隙、进度条和接收列表重新排版，QTH、dB、Hz、km 分列左对齐。待发、发送中和待确认报文与接收行使用同款字形。修正待确认时显示上一条报文和原厂截屏画面异常的问题。按住手咪时，FT 会让出发射。

新增与调整｜APRS 接收列表可按日期回看归档，普通 FM 守听可单独静音 APRS。接收弹窗加宽，使用闭合的呼吸边框和原厂定位罗盘，并适配展开频谱。

修复｜改善 DMR、YSF、常规 P25 Phase 1 的弱信号解调。DMR 的开场提示音按组呼、个呼、全呼区分，通话结束时也有提示音，切换数字制式时保留频谱布局。

修复｜解决 SSTV 选图后点 SEND 偶发 NO MEMORY。图片仍在写入时提示稍后重试，避免发到一半被另一张图替换。

安装｜请同时下载本版数字语音 SD 卡包，将 DMRRX.BIN 放入 SD 卡根目录下的 IC-705 文件夹，覆盖旧文件。

Added — FT8/FT4 automatic operation has an optional 5-minute receive-only rest after 45 minutes of automatic operation, including time spent listening and searching, then resumes the same activity. Enter a 4-, 6- or 8-character station grid. Logs retain the full grid and standard over-the-air messages use the first four characters.

Added and changed — Filter automatic station selection by callsign prefix, then prioritize reception order, signal strength or distance. Unanswered stations can be skipped for the day or for 10, 30 or 60 minutes. Browse the receive list and log during transmission. The receive countdown shows --.-s when time is unavailable.

Changed — The FT8/FT4 A/B slot indicator, progress bar and receive list have a new layout. QTH, dB, Hz and km each align with their column heading. Queued, on-air and confirmation messages use the receive-list font. Fixed stale confirmation text and stock screenshot rendering. FT yields when microphone PTT is held.

Added and changed — Browse APRS receive history by date or mute APRS separately while monitoring FM. The wider pop-up has a pulsing border and uses the stock compass for position reports. It also works with the expanded scope.

Fixed — Improved weak-signal reception of DMR, YSF and conventional P25 Phase 1. DMR distinguishes group, private and all calls with opening tones and signals the end of a call. Cycling through digital modes preserves the spectrum layout.

Fixed — SSTV no longer needs a second picture buffer on SEND, resolving an intermittent NO MEMORY error. When a picture is being written, the radio asks the operator to retry. A queued picture waits until transmission releases the current image.

Installation — Download the matching digital voice SD ZIP and replace IC-705/DMRRX.BIN on the SD card.

**2026-11-24 · v1.5.3 · J140 / E140**

YSF：改善失真信号的均衡与帧头纠错，修复部分 DN 通话断续的问题。

常规 P25 Phase 1：修正链路控制和加密状态字段的纠错，解决部分明文通话无法正常播放的问题。

数字语音：提高 YSF、P25 和 DMR 的语音播放电平，并压缩强峰。两区均通过录波回放，真机接收、扬声器听感和持续运行待复测。升级时请同时更换本版 SD 卡包里的 DMRRX.BIN。

YSF: improved equalization and header error correction for distorted signals, fixing intermittent audio on some DN calls.

Conventional P25 Phase 1: corrected error handling for link control and encryption status fields, restoring audio on some clear calls.

Digital voice: raised speech playback levels for YSF, P25 and DMR and compressed loud peaks. Both regions passed recorded-signal replay. On-radio reception, speaker audio and sustained operation await a hardware retest. Replace DMRRX.BIN with the file in this release’s SD ZIP when upgrading.

**2026-11-24 · v1.5.2 · J140 / E140**

YSF（Yaesu System Fusion）：原 C4FM 模式的面板标签改为 YSF。修正接收信号失真时 DN 来电信息和语音可能无法解码的问题。

常规 P25 Phase 1：改善失真信号的同步与纠错。自动识别来电 NAC、组呼、个呼和全呼，无需预设组号或个呼号码。

两区均通过录波回放。YSF 与 P25 的真机接收和连续运行仍待验证。升级时请同时换用本版 SD 卡包里的 DMRRX.BIN。

YSF (Yaesu System Fusion): the mode label changes from C4FM to YSF. Fixed missing DN caller information and audio when the received signal is distorted.

Conventional P25 Phase 1: improved synchronization and error correction for distorted signals. The receiver automatically detects the incoming NAC and group, individual and all calls without preset destinations.

Both regions passed recorded-signal replay. Reception and sustained operation of YSF and P25 on a physical radio still need testing. Replace DMRRX.BIN with the copy in this release’s SD ZIP when upgrading.

**2026-11-24 · v1.5.1 · J140 / E140**

数字语音接收：修正部分接收滤波条件下 C4FM 和常规 P25 Phase 1 无来电信息、无语音的问题。升级时请同时换用本版 SD 卡包里的 DMRRX.BIN。DMR、C4FM 和常规 P25 Phase 1 的接收效果待真机测试。

APRS：修复收到短消息后点 Reply 打开键盘时卡住的问题。回复输入和实体 EXIT 已通过模拟回放，待真机复测。

Digital voice RX: fixed missing caller information and audio for C4FM and conventional P25 Phase 1 under some receive filter conditions. When upgrading, replace DMRRX.BIN with the file in this release’s SD ZIP. DMR, C4FM and conventional P25 Phase 1 reception await testing on a physical radio.

APRS: fixed a keyboard freeze after tapping Reply on an incoming message. Reply input and the physical EXIT key passed emulation and await a hardware retest.

**2026-11-23 · v1.5.0 · J140 / E140**

### 新增功能

- 数字语音支持接收明文 DMR、C4FM 和常规 P25 Phase 1。
- FT8／FT4 支持指定呼号呼叫。同一时隙有多人应答时，可点选对台。
- APRS 可保存最近 64 条接收记录，重启后可继续查看。
- 转换页新增数字语音卡文件下载、安装说明和可点击播放的功能演示。

### 功能调整

- FT8／FT4 通联时仍可看十行报文，每行最多 22 个字符。QTH、dB、Hz 和 km 的表头与内容左对齐。
- FT8／FT4 可选手动、半自动或全自动。全自动可设发送次数上限，并选择无应答时停止、换台或回到 CQ。
- APRS 列表在有本机位置时显示收包方位，接收弹窗和详情页统一了表头。

### 问题修复

- 修复 FT8／FT4 使用机内时钟时，通联日志可能把本地时间记作 UTC 的问题。

### Added

- Digital voice reception for clear DMR, C4FM and conventional P25 Phase 1.
- FT8/FT4 can call a specific callsign and lets you choose a station when several reply in the same slot.
- APRS can save the last 64 received packets and restore them after a restart.
- The converter page adds a digital voice SD download, installation instructions and click-to-play demos.

### Changed

- The ten-row FT8/FT4 list stays visible during contacts. Each row fits 22 characters, and the QTH, dB, Hz and km headings line up with their values.
- FT8/FT4 offers manual, semi-auto and full-auto operation. In full auto, set an attempt limit and choose whether to stop, try another station or call CQ again after no reply.
- The APRS list shows packet bearings when the radio has a position. Receive popups and detail screens use the same header.

### Fixed

- Corrected the UTC time recorded in FT8/FT4 contact logs when using the radio’s internal clock and a local time-zone offset.

**2026-11-22 · v1.4.0 · J140 / E140**

首次公开机内 1200 波特 FM APRS，支持接收提醒、台站列表、双向短消息、固定周期与 SmartBeaconing 信标。普通单工 FM 的自动信标可在信道空闲时临时切到绑定频点发射，再返回原频点。FT8／FT4 工作期间暂停 APRS。FT 收听页更新了原厂音量窗、归属地与时隙栏，以及灰色 CQ／应答键。SSTV 修复长文件名 JPEG 重发，半屏发射显示扫描线。两区均通过模拟更新和双槽冷启动。移动信标、射频回频及 FT 期间的射频互斥仍待真机确认。

First public release of on-radio 1200-baud FM APRS, with receive alerts, a station list, two-way messages, fixed-interval beacons and SmartBeaconing. In idle simplex FM, automatic beacons can temporarily tune to the configured channel and return after transmission. APRS pauses during FT8/FT4 operation. The FT receive screen updates the native volume popup, station locations, slot indicator and gray CQ/reply buttons. SSTV can resend JPEGs with long filenames and shows a scan line during half-screen transmission. Both regions passed simulated updates and cold boots from both slots. Mobile beacons, on-air retuning and APRS radio silence during FT operation await hardware confirmation.

**2026-11-21 · v1.3.2 · J140 / E140**

修正 SSTV 待机时隐藏的音量峰值反复请求界面重绘。模拟回放中，32 次峰值变化触发的多余重绘从 32 次降到 0；收图状态及进度仍会刷新。实际频谱流畅度待真机复测。

Fixed redundant screen redraw requests from the hidden audio peak meter in SSTV standby. In emulation, 32 peak changes caused zero extra redraws, down from 32. Receive status and image progress still update. Spectrum smoothness awaits hardware confirmation.

**2026-11-21 · v1.3.1 · J140 / E140** — 日版和欧／美版修正了部分 SD 卡状态下本台呼号无法保存或读回的问题。输入呼号后先在键盘确认，再回「本台设置」点「保存」。同一张卡重启后应能恢复呼号。欧／美版同时修正了通联日志停在「待存卡」的问题。两版已通过模拟冷启动读回；实体卡待复测。

Both regions now recognize a second valid SD state when saving or loading the FT station callsign. Confirm the keyboard entry, then tap Save in station settings. The E140 build also fixes QSO logs that could remain pending after a retry. Callsign recovery passed on fresh simulated radios in both regions. Physical card verification is pending.

**2026-11-20 · v1.3.0 · J140 / E140** — 欧版和美版共用原厂 `705E140.dat`。欧版补丁已通过双槽模拟安装与启动、CW 译码、SSTV 23 种模式整帧收发、FT8／FT4 收发与 SD 日志回放。欧／美版实体电台安装和射频收发仍待实测。

The European and US releases use the same original `705E140.dat`. The E140 patch passed emulated installation and boot from both slots, CW decoding, full-frame SSTV tests for 23 modes, FT8/FT4 RX/TX and SD logging. Installation and RF operation on physical E140 radios still await confirmation.

首次公开机内 FT8（15 秒）和 FT4（7.5 秒）收发。支持 GPS／机内时钟、中文软键、十行历史分页、CQ 筛选、自动选台及自动通联。FT8 和 FT4 共用 SD 卡上的 `IC-705/FTLOG.ADI`。本版校正顶栏对齐，并减少收听页的重复绘字。

First public release of on-radio FT8 (15 s) and FT4 (7.5 s) RX/TX. Select GPS or the internal clock, browse and filter decodes, and reply manually or use automatic caller selection and sequencing. Both modes share an ADIF log. TX2j aligns the header and reduces repeated text drawing.

| 日期 / Date | 版本 / Version | 地区 / Region | 更新内容 / Changes |
| --- | --- | --- | --- |
| 2026-11-19 | v1.2.0 | J140 | SSTV 发射扩展到 23 种模式。 / Expanded SSTV transmission to 23 modes. |
| 2026-11-19 | v1.1.1 | J140 | 改善 Robot 36 弱信号续画，减少发射忙误报，并将 SEND 移到下方。 / Improved Robot 36 reception during fades, reduced false TX busy indications and moved SEND to the lower button. |
| 2026-11-19 | v1.1.0 | J140 | 新增触屏一键发图。 / Added one-tap picture transmission. |
| 2026-11-19 | v1.0.0 | J140 | 接入原厂选图，支持发送 Robot 36 和 Martin M1。 / Added the native picture picker and transmission in Robot 36 and Martin M1. |

<a id="previous-versions"></a>
<details><summary>旧编号对照 · Previous build identifiers</summary>

| 补丁版本 / Patch | 旧整包功能编号 / Previous component identifiers |
| --- | --- |
| v1.3.2 | CW D6 · SSTV RX4-TX4.1 · FT8/FT4 TX2j.1 |
| v1.3.1 | CW D6 · SSTV RX4-TX4 · FT8/FT4 TX2j.1 |
| v1.3.0 | CW D6 · SSTV RX4-TX4 · FT8/FT4 TX2j |
| v1.2.0 | CW D6 · SSTV RX4-TX4 |
| v1.1.1 | CW D6 · SSTV RX4-TX3 |
| v1.1.0 | CW D6 · SSTV RX4-TX2 |
| v1.0.0 | CW D6 · SSTV RX4-TX1 |

</details>

[FT8／FT4 v1.8.1 两区源码 · FT module source](docs/converter/ft-v181-source.zip) · [操作与验证记录 · Operation and test notes](docs/FTX-TX2j.md) · [v1.8.1 · FT8／FT4 GIF](docs/images/ftx-v181.gif) · [v1.7.0 · ACARS GIF](docs/images/acars-v170.gif) · [v1.7.0 · SSTV GIF](docs/images/sstv-v170.gif) · [v1.6.1 · FT8／FT4 GIF](docs/images/ftx-v161.gif) · [数字语音 / Digital voice GIF](docs/images/digital-voice-v160.gif) · [APRS 操作 GIF](docs/images/aprs-v160.gif) · [CW／SSTV 操作 GIF](docs/images/radio-v160.gif) · [FT8/FT4 notices](docs/converter/ftx-notices.txt) · [J140 / E140 AB17 bootloader · SQ6EMM · MIT](docs/converter/SQ6EMM-LICENSE.txt)

## 微信交流群 · WeChat test group

用微信扫描下方二维码加入 **IC-705 魔改固件内测群**。进群后请将群昵称改为自己的呼号。

Scan in WeChat to join the **IC-705 firmware test group**. Please use your call sign as your group nickname.

<img src="docs/images/wechat-group.png" alt="IC-705 内测微信群二维码 / WeChat invitation QR code for the IC-705 firmware test group" width="320">

二维码有效至 **11 月 26 日前**，过期后请向群管理员索取新码。

The invitation is valid **before November 26, 2026**. After it expires, ask a group administrator for a new code.

## 源码与文档 · Source and documentation

| 路径 / Path | 内容 / Contents |
| --- | --- |
| [samples](samples) | 机内 C 和汇编代码 / On-device C and assembly |
| [tools](tools) · [tests](tests) | 构建、仿真和回放测试 / Build tools, emulation and replay tests |
| [CW](docs/IC705_CW_RELEASE.md) · [SSTV](docs/IC705_SSTV_PICTURE.md) · [APRS](docs/IC705_APRS.md) | 功能说明和各版本实测记录（中文） / Feature guides and version-specific test notes (Chinese) |
| [RESEARCH](RESEARCH.md) · [PROJECT_HANDOFF](docs/PROJECT_HANDOFF.md) | 早期原型、环境准备和项目进度（中文） / Early prototypes, environment setup and project status (Chinese) |

## 引用与致谢 · Acknowledgements

感谢下列作者与贡献者公开代码、协议研究和验证方法。按阶段整理的完整来源见[引用与致谢](docs/ACKNOWLEDGEMENTS.md)。

We thank the authors and contributors who shared their code, protocol research and verification methods. The [credits by development stage](docs/ACKNOWLEDGEMENTS.md) list the full references.

| 阶段 / Stage | 作者与项目 / Authors and projects |
| --- | --- |
| 固件格式与跨机型仿真 / Firmware format and cross-model emulation | [SQ6EMM](https://github.com/sq6emm/ic705-ic9700-ic905-bring-your-own-firmware) · [jeskko](https://github.com/jeskko/ic7300-homebrew) · [zarthur](https://github.com/zarthur/ic-7300_firmware) |
| CW 独立验证 / CW decoder references | [EliasOenal et al. · multimon-ng](https://github.com/EliasOenal/multimon-ng) · [TigreGotico · OpenTone](https://github.com/TigreGotico/OpenTone) |
| SSTV 模式与收发验证 / SSTV mode and signal verification | [xdsopl · Robot36](https://github.com/xdsopl/robot36) · [F4JTV](https://github.com/F4JTV/sstv_decoder) · [dnet · pySSTV](https://github.com/dnet/pySSTV) · [colaclanth · sstv](https://github.com/colaclanth/sstv) · [ON4QZ · QSSTV](https://github.com/ON4QZ/QSSTV) · [jbdubbs · QSSTV-Experimental](https://github.com/jbdubbs/QSSTV-Experimental) |

## 创作说明 · AI disclosure

**以上内容均为 AI 完成。**

The project content presented above was produced by AI. Upstream work is credited to its original authors, and on-device test feedback was provided by radio operators.
