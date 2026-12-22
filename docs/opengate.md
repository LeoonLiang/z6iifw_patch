**中文** | [English](#english) | [返回首页](../README.md)

# OpenGate 视频

适用于 Nikon Z 6II C 1.70。OpenGate 档位在视频画面尺寸菜单中增加 24p、25p、30p、50p、60p 选项，使用原厂 3×3 读出扩展为 3:2 全画幅几何：ZRV RAW 输出 2022×1346，MOV 输出 2016×1344。该功能已在真机测试 24p–60p 录制、3:2 预览、画幅辅助线与原厂 16:9 画框隐藏。

## 功能说明

- 在「拍摄菜单 → 画面尺寸/帧频」中新增 `OpenGate 24p`、`OpenGate 25p`、`OpenGate 30p`、`OpenGate 50p`、`OpenGate 60p` 档位，并带有 OpenGate 图标。
- 视频实时取景与录像期间使用 3:2 全画幅预览，并隐藏原厂 16:9 画幅矩形框；画幅辅助线按 3:2 全屏几何绘制。
- ZRV RAW 视频：全幅 2022×1346、12bit 写入 ZRV v13，可配合 EI 使用。
- MOV 视频：2016×1344 H.264 录制，支持机内回放（进入播放后按 3:2 显示）。
- 切回普通视频档位时恢复原厂几何；切换到 4K 等其它档位时会先恢复原厂页，避免残留 OpenGate 页面导致画面定住或异常。

## 使用步骤

1. 安装[全功能模块](../README.md#第三步安装全功能模块)并确认使用 `release/Z62APP.BIN`。
2. 进入视频模式，打开 **MENU → 拍摄菜单 → 画面尺寸/帧频**，在 1080p 常速档位与慢动作档位之间选择所需的 `OpenGate 24p/25p/30p/50p/60p`。
3. 返回实时取景，确认画面为 3:2 全画幅预览且原厂 16:9 矩形框已隐藏。
4. 选择录制内容：
   - **仅 ZRV RAW**：设定菜单 `RAW video recording = 12-bit`，`Suppress MOV = On`。
   - **ZRV + MOV 同时录制**：`RAW video recording = 12-bit`，`Suppress MOV = Off`。
   - **仅 MOV**：`RAW video recording = Off`，使用普通录像写入 OpenGate MOV。
5. 按录像键录制；停止后检查生成文件：
   - OpenGate ZRV 可用 `zrv_converter` 转 DNG，尺寸为 2022×1346；
   - OpenGate MOV 应为 2016×1344，并在支持 H.264 的播放器中可播放。
6. 需要退出 OpenGate 时，重新进入「画面尺寸/帧频」选择普通 1080p/4K 档位，或切换拍摄模式；模块会恢复原厂几何与页面状态。

## 使用范围与排查

- **档位名称显示为 `OpenGate` 或异常**：确认使用包含 `--opengate --opengate-mov` 的全功能发布包，并完整重启相机。
- **预览仍是 16:9**：确认选择的是 OpenGate 档位并处于视频实时取景；切换档位后等待画面刷新。
- **录制提示中断或异常**：确认存储卡速度满足要求，并使用已验证的 1080p OpenGate 档位；不要尝试在 4K 模式使用 OpenGate。
- **画面/菜单残留或模式切换异常**：切回普通视频档位或照片模式，让模块恢复原厂页面；必要时重启相机。
- **已知限制**：机内缩略图/封面仍为 16:9，进入回放后为 3:2；4K RAW 不支持。
- 仅支持 12bit RAW 路径；OpenGate 的 RAW 帧约 4.09MB/帧，需要足够的 CFexpress 写入带宽。

自行构建时启用 `--raw12-video --opengate --opengate-mov`。详见[构建说明](building.md)。

---

# English

[中文](#opengate-视频) | **English** | [Back to home](../README.en.md)

# OpenGate video

For Nikon Z 6II C 1.70. OpenGate adds 24p, 25p, 30p, 50p, and 60p entries to the movie frame-size menu, using the native 3×3 readout extended to 3:2 full-frame geometry: ZRV RAW outputs 2022×1346 and MOV outputs 2016×1344. Recording at 24p–60p, 3:2 preview, framing guides, and hiding the native 16:9 frame have been validated on camera.

## What it does

- Adds `OpenGate 24p`, `OpenGate 25p`, `OpenGate 30p`, `OpenGate 50p`, and `OpenGate 60p` entries with an OpenGate icon to the Movie Shooting Menu → Frame size/frame rate list.
- Uses a 3:2 full-frame preview in movie live view and while recording, hides the native 16:9 guide rectangle, and draws framing guides using the 3:2 full-frame geometry.
- ZRV RAW video: full-frame 2022×1346 12-bit frames written to ZRV v13, compatible with EI.
- MOV video: 2016×1344 H.264 recording with in-camera playback (displayed as 3:2 when entering playback).
- Selecting a normal movie format restores the original geometry; switching to 4K or other modes restores the original pages first, avoiding stale OpenGate pages that could freeze or corrupt the preview.

## Usage

1. Install the [full-feature module](../README.en.md#step-3-install-the-full-feature-module) and confirm you are using `release/Z62APP.BIN`.
2. Enter movie mode, open **MENU → Movie Shooting Menu → Frame size/frame rate**, and choose the required `OpenGate 24p/25p/30p/50p/60p` entry between the normal 1080p rates and slow-motion entries.
3. Return to live view and confirm 3:2 full-frame preview with the native 16:9 rectangle hidden.
4. Choose what to record:
   - **ZRV RAW only**: Setup menu `RAW video recording = 12-bit`, `Suppress MOV = On`.
   - **ZRV + MOV simultaneously**: `RAW video recording = 12-bit`, `Suppress MOV = Off`.
   - **MOV only**: `RAW video recording = Off`, then record OpenGate MOV normally.
5. Press record. After stopping, inspect the files: OpenGate ZRV converts to DNG at 2022×1346 with `zrv_converter`; OpenGate MOV should be 2016×1344 and playable in an H.264-capable player.
6. To leave OpenGate, open **Frame size/frame rate** again and select a normal 1080p/4K entry, or switch shooting mode; the module restores the original geometry and page state.

## Scope and troubleshooting

- **Entry label shows `OpenGate` incorrectly or is missing**: verify the full-feature release built with `--opengate --opengate-mov` and restart the camera completely.
- **Preview is still 16:9**: confirm an OpenGate entry is selected and you are in movie live view; wait for the preview to refresh after switching.
- **Recording interrupts or behaves abnormally**: verify card speed and use a validated 1080p OpenGate rate; do not try OpenGate in 4K mode.
- **Residual preview/menu state or mode-switch problems**: switch back to a normal movie entry or photo mode so the module restores native pages; restart if needed.
- **Known limitations**: in-camera thumbnails/covers remain 16:9 while playback opens as 3:2; 4K RAW is unsupported.
- Only the 12-bit RAW path is supported; an OpenGate RAW frame is about 4.09 MB, so sufficient CFexpress write bandwidth is required.

For custom builds, enable `--raw12-video --opengate --opengate-mov`. See the [build guide](building.md) (Chinese).
