**中文** | [English](#english) | [返回首页](../README.md)

# 解除录像时长限制

适用于 Nikon Z 6II C 1.70。普通录像开始时，模块将录像任务和界面使用的时长状态更新为按所选存储卡容量计算的值，解除原厂普通录像 29 分 59 秒的固定上限。

## 功能说明

- 普通内录 MOV/MP4 不再受原厂 29 分 59 秒配置上限限制；界面最多显示 `999分59秒`，录像任务后台仍保留真实容量计算值。
- 当模块包含 `--raw12-video` 且相机菜单中 `RAW video recording` 开启时，时长估算改用压缩 12bit RAW 码率：
  - `Suppress MOV=On`：只按 ZRV 数据（含帧对齐和 PCM 音频）计算；
  - `Suppress MOV=Off`：在 ZRV 基础上叠加原厂 MOV/MP4 码率。
  - 压缩率按目标分辨率未压缩 12bit 数据的约 58% 估算，实际会随画面内容变化。
- 存储空间、文件数量、电池和过热保护仍然有效；显示的可录时长是容量估算，不保证实际写入速度、连续录制时长或温度条件。

## 使用步骤

1. 安装[全功能模块](../README.md#第三步安装全功能模块)并确认设定菜单中相关功能正常。
2. 选择普通录像模式和录像规格，确认存储卡剩余空间充足。
3. 按录像键开始录制，观察界面显示的剩余可录时长；达到原厂 29 分 59 秒附近时录像应继续。
4. 停止录制并在电脑上检查生成的分段文件和可播放性。

## 使用范围与排查

- 该功能针对普通 MOV/MP4 录像时长状态；100/120p 等特殊录像路径不在功能范围内。
- RAW 视频的时长估算仅在 `RAW video recording` 开启时生效；关闭后按普通录像时长计算。
- 如果录像在约 30 分钟停止，确认使用的是包含该功能的发布包，并且相机存储卡/文件数量/电池/温度没有触发其他原厂保护。
- 首次使用建议先做短片测试，确认正常开始、停止、分段及回放，再逐步增加录制时长。

自行构建时启用 `--movie`（RAW 估算同时需要 `--raw12-video`）。详见[构建说明](building.md)。

---

# English

[中文](#解除录像时长限制) | **English** | [Back to home](../README.en.md)

# Recording duration limit removal

For Nikon Z 6II C 1.70. When normal movie recording starts, the module updates the recording task and display duration state to a value calculated from the selected memory card capacity, removing the native 29 min 59 s limit for normal movies.

## What it does

- Normal internal MOV/MP4 recording is no longer constrained by the native 29 min 59 s configuration limit. The display is capped at `999 min 59 sec`, while the recording task keeps the actual capacity-based value.
- When the module includes `--raw12-video` and `RAW video recording` is enabled in the camera menu, the duration estimate uses the compressed 12-bit RAW rate:
  - `Suppress MOV=On`: counts ZRV data only (including frame alignment and PCM audio);
  - `Suppress MOV=Off`: adds the native MOV/MP4 rate on top of ZRV.
  - The compressed rate is estimated at about 58% of uncompressed 12-bit data for the target resolution; actual size varies with scene content.
- Storage space, file count, battery, and thermal protection still apply. The displayed time is a capacity estimate, not a guarantee of write speed, continuous duration, or thermal conditions.

## Usage

1. Install the [full-feature module](../README.en.md#step-3-install-the-full-feature-module) and confirm the relevant Setup menu entries work.
2. Select normal movie mode and a movie format, and check that the memory card has enough free space.
3. Press record and observe the remaining-time display. Recording should continue past the native 29 min 59 s point.
4. Stop recording and inspect the generated split files and playback on a computer.

## Scope and troubleshooting

- This feature applies to the normal MOV/MP4 recording duration state. Special paths such as 100/120p are outside its scope.
- The RAW video estimate applies only when `RAW video recording` is enabled; otherwise normal-movie duration is used.
- If recording still stops at about 30 minutes, verify that the release package includes this feature and that card space, file count, battery, and temperature limits are not triggering other native protections.
- For first use, record a short clip to confirm start, stop, file splitting, and playback before increasing duration.

For custom builds, enable `--movie` (RAW estimation also requires `--raw12-video`). See the [build guide](building.md) (Chinese).
