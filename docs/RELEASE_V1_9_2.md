# IC-705 v1.9.2

2026-12-10 · J140 / E140 · 原厂底包 / Original base firmware Icom 1.40

- 修复航空波段 AM 下点 FUNCTION → ACARS 时可能卡死，以及读卡期间第一次点按无效。
- 修复普通 FM 守听频率与 APRS 绑定频率不同时，地图和 iGate 文件可能反复读卡。
- 升级时将安装 ZIP 内的 DAT 和四个 BIN 一并复制，保留旧槽依赖的 BIN。APRS 地图和 iGate 为试验功能。

- Fixed a possible freeze when opening ACARS via FUNCTION in airband AM. A tap during SD loading now starts ACARS when the module is ready.
- Fixed repeated map and iGate file access when monitoring an FM frequency other than the APRS frequency.
- Copy the DAT and all four matching BIN files together. Keep the BIN files used by the other slot. APRS maps and iGate are experimental.

两区台架验证了升级、双槽冷启动及回切、ACARS、数字语音、FT8/FT4 和 APRS 地图等入口。两区网页生成的 ZIP 与最终验收文件逐字节核对。真机读卡及频谱刷新仍以现场复测为准。

Both regions passed emulated upgrade, A/B boot and rollback, ACARS, digital voice, FT8/FT4 and APRS map checks. The two browser-generated packages were checked against the approved final files. Physical SD access and spectrum refresh remain field checks.

[转换页 / Converter](https://bi1bif.github.io/IC-705-Firmware/#converter) · [校验值 / Checksums](converter/verification-v1.9.2.json) · [源码 / Sources](converter/IC-705-v1.9.2-Source.zip)
