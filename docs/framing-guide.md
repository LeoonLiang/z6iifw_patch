**中文** | [English](#english) | [返回首页](../README.md)

# 画幅辅助线

适用于 Nikon Z 6II C 1.70 的后屏实时取景，在照片模式和视频模式下显示构图画幅辅助线。该功能已在真机测试正常。

## 开启与切换

1. 安装[全功能模块](../README.md#第三步安装全功能模块)。已安装相同加载器的相机只需更新卡根目录的 `Z62APP.BIN`。
2. 打开 **MENU → 设定菜单 → Framing guide**。
3. 在二级菜单选择 `Off`、`1:1`、`4:3`、`2:1`、`2.35:1` 或 `3:1`，按 **OK** 保存。
4. 返回实时取景即可看到辅助线。

所选画幅会自动保存，重新开机后保持。选择 `Off` 可关闭辅助线。

## 辅助线含义

- **2.35:1、2:1、3:1**：显示上下两条水平线，标记宽幅裁切的上、下边界。
- **4:3、1:1**：显示左右两条竖线，标记较窄画幅的左、右边界。
- 线条为浅灰色，宽 2 像素；切换画幅时旧线会清除并立即按新画幅重画。
- 照片模式实时取景占满 720×480 的 3:2 后屏；普通视频模式为居中的 16:9 画面，上下有黑边；OpenGate 视频模式为 3:2 全屏画面。辅助线分别以照片/OpenGate 的 3:2 全屏和普通视频的 16:9 画面区域为基准计算，不会把普通视频上下黑边算进取景范围。
- 辅助线只绘制在后屏实时预览上，**不会裁切照片、MOV/MP4 或 ZRV RAW 文件，也不改变文件的画幅或元数据**。

## 使用范围与排查

- 适用于照片和视频模式的后屏实时取景；菜单、回放和 EVF 中不显示辅助线。
- 进入其他页面、切换离开实时取景或把 `Framing guide` 设为 `Off` 时，已绘制的辅助线会被清除。
- 视频待机和录像中都可以看到辅助线；RAW 视频录制时也只在预览叠加，不写入 ZRV 文件。
- 辅助线可以和[实时亮度波形图](waveform.md)同时使用；波形仍显示在原厂直方图页面的位置。
- 如果看不到辅助线，请先确认处于后屏实时取景、已退出菜单、`Framing guide` 不是 `Off`，且当前不是 EVF 显示。

自行构建时使用 `--waveform` 并保留默认配置菜单即可包含此功能，无需额外构建参数，详见[构建说明](building.md)。

---

# English

[中文](#画幅辅助线) | **English** | [Back to home](../README.en.md)

# Framing guides

This feature draws composition guide lines on the Nikon Z 6II C 1.70 rear LCD live view in both photo and movie modes. It has been tested on camera.

## Enable and switch

1. Install the [full module](../README.en.md#step-3-install-the-full-feature-module). If the same loader is already installed, only update `Z62APP.BIN` in the card root.
2. Open **MENU → Setup menu → Framing guide**.
3. Select `Off`, `1:1`, `4:3`, `2:1`, `2.35:1`, or `3:1` in the submenu and press **OK**.
4. Return to live view to see the guides.

The selected aspect ratio is saved and restored after restart. Select `Off` to hide the guides.

## Guide layout

- **2.35:1, 2:1, 3:1**: two horizontal lines mark the top and bottom crop boundaries.
- **4:3, 1:1**: two vertical lines mark the left and right crop boundaries.
- The lines are light gray and 2 pixels thick. Changing the aspect ratio clears the old lines and redraws the new ones immediately.
- Photo mode fills the 720×480 (3:2) rear LCD. Normal movie mode shows a centered 16:9 image with black bars above and below, while OpenGate movie mode uses the full 3:2 display. The guides are based on the active image area for each mode and do not treat normal-movie letterbox bars as part of the frame.
- The guides are drawn only on the rear LCD preview. They **do not crop photos, MOV/MP4, or ZRV RAW files and do not change recorded dimensions or metadata**.

## Scope and troubleshooting

- Works on the rear LCD live view in photo and movie modes. The guides are hidden in menus, playback, and the EVF.
- Leaving live view or setting `Framing guide` to `Off` clears the drawn lines.
- The guides are visible in movie standby and while recording. During RAW video recording they remain a preview-only overlay and are not written into the ZRV file.
- The guides can be used together with the [live luminance waveform](waveform.md#english); the waveform still occupies the native histogram page.
- If no guides appear, confirm that you are in rear LCD live view, have closed the menu, `Framing guide` is not `Off`, and the display is not routed to the EVF.

For custom builds, enable `--waveform` and keep the default configuration menu; no extra build option is required. See the [build guide](building.md) (Chinese).
