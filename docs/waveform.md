**中文** | [English](#english) | [返回首页](../README.md)

# 实时亮度波形图

适用于 Nikon Z 6II C 1.70 的后屏横向取景。照片模式、视频待机和录像中都可以查看波形。波形占用原厂直方图的位置，切换显示方式不会增加 DISP 页面。

## 开启和恢复

1. 安装[全功能模块](../README.md#第三步安装全功能模块)。已安装相同加载器的相机只需更新卡根目录的 `Z62APP.BIN`。
2. 打开 **MENU → 设定菜单 → Histogram display**，进入二级菜单，选择 **WAVE** 并按 **OK**（设定菜单一级行会显示当前值 `WAVE` / `HIST`）。
3. 返回拍摄画面，按 **DISP** 切到原厂直方图所在的页面。照片和视频共用这一设置。

要恢复原厂直方图，在同一菜单选择 **HIST**。如果只想暂时隐藏波形，按 **DISP** 切到其他页面即可。

## 怎么读波形

- **左右位置**对应取景画面的左右位置。画面右侧的亮窗会在波形右侧留下亮度较高的轨迹。
- **上下高度**表示亮度。暗部靠下，高光靠上。水平参考线将亮度范围大致分成四段。
- **轨迹的明暗**表示采样密度。同一列中，落在相近亮度的采样点越多，轨迹越亮。

例如，拍摄一面左暗右亮的墙，波形会左低右高。把亮区移到画面中央，较高的轨迹也会跟着移到中央。若同一列里既有天空又有阴影，波形会在该列上下同时出现。

## 使用范围与排查

波形取自实时取景的亮度信号。模块每次采样 64 × 64 个点，将 Y 值 16–235 映射到 32 个亮度级，范围外的值归到两端。采样目标约为每秒 10 次。轨迹贴顶时可尝试降低曝光，观察高光细节是否恢复。仅凭贴顶无法判断 RAW 文件是否已经过曝，也无法判断单个颜色通道是否溢出。

如果选择 **WAVE** 后仍看到原厂直方图，请先确认使用后屏横向取景，并已切到直方图页。切换拍摄模式后，模块会等待新样本。超过约 400 毫秒没有有效样本时，显示会回退到原厂直方图，取得新样本后自动恢复。当前版本未适配 EVF 波形显示。

自行构建时请启用 `--waveform` 并保留默认配置菜单，详见[构建说明](building.md)。

---

# English

[中文](#实时亮度波形图) | **English** | [Back to home](../README.en.md)

# Live luminance waveform

On a Nikon Z 6II running C 1.70, the waveform replaces the histogram on the existing DISP page. It works on the rear LCD in landscape orientation for photos, movie standby, and recording.

## Enable or restore

1. Install the [full module](../README.en.md#step-3-install-the-full-feature-module). If the same loader is already installed, only update `Z62APP.BIN` in the card root.
2. Open **MENU → Setup menu → Histogram display**, select **WAVE** in the submenu, and press **OK** (the Setup root row shows the current value as `WAVE` / `HIST`).
3. Return to live view and press **DISP** until you reach the histogram page. Photo and movie modes share this setting.

Select **HIST** in the same menu to restore the Nikon histogram. To hide the waveform temporarily, press **DISP** to switch pages.

## Read the display

- **Horizontal position** follows the image from left to right. A bright window on the right produces a high trace on the right.
- **Height** represents luminance. Shadows sit near the bottom and highlights near the top. Horizontal guides divide the range into roughly four equal parts.
- **Trace intensity** indicates sample density. A brighter trace means more samples in that column share a similar luminance.

Aim at a wall with a dark left side and a bright right side. The trace should be low on the left and high on the right. Pan until the bright area reaches the center and the high trace should follow. A column containing both sky and shadow can produce two separate traces.

## Scope and troubleshooting

The monitor samples a 64 × 64 grid from live view and maps Y values 16–235 to 32 levels. Values outside that range appear at the nearest endpoint. The target sampling rate is about 10 Hz. If the trace touches the top, try reducing exposure and check whether highlight detail returns. The waveform alone cannot establish whether the RAW file or an individual color channel has clipped.

If **WAVE** still shows the Nikon histogram, check that you are using the rear LCD in landscape orientation on the histogram page. The module waits for a fresh sample after a mode change. If no valid sample arrives for about 400 ms, it falls back to the histogram until sampling resumes. EVF waveform display is currently unsupported.

For custom builds, enable `--waveform` and keep the default configuration menu. See the [build guide](building.md) in Chinese.
