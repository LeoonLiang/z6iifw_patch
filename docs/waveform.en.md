[中文](waveform.md) | **English** | [Home](../README.en.md)

# Live luminance waveform

On a Nikon Z 6II running C 1.70, the waveform replaces the histogram on the existing DISP page. It works on the rear LCD in landscape orientation for photos, movie standby, and recording.

## Enable or restore

1. Install the [full module](../README.en.md#step-3-install-the-full-module). If the same loader is already installed, only update `Z62APP.BIN` in the card root.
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
