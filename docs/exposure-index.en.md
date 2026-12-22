[中文](exposure-index.md) | **English** | [Back to home](../README.en.md)

# Exposure Index (EI) mode

For Nikon Z 6II C 1.70, active only in **RAW video** (ZRV) mode. EI is a rating offset: the sensor exposes at the selected base ISO, the module brightens the live preview by the EI offset, and records that offset in the ZRV header metadata so DNG conversion writes `BaselineExposure` automatically. It does not change sensor sensitivity or add dynamic range.

## Values and mapping

EI is selected in 1/3-stop steps from 0 to +2 stops above the base ISO; menu labels follow the current video ISO group.

| Current video ISO | EI choices | RAW underexposure / post offset | Preview gain |
| --- | --- | --- | --- |
| 100 | 100 / 125 / 160 / 200 / 250 / 320 / 400 | 0 / 1/3 / 2/3 / 1 / 4/3 / 5/3 / 2 EV | 1× / 1.26× / 1.59× / 2× / 2.52× / 3.17× / 4× |
| 800 | 800 / 1000 / 1250 / 1600 / 2000 / 2500 / 3200 | 0 / 1/3 / 2/3 / 1 / 4/3 / 5/3 / 2 EV | 1× / 1.26× / 1.59× / 2× / 2.52× / 3.17× / 4× |

For example, `EI 200` at ISO 100 underexposes the RAW by 1 stop and brightens the preview by +1 stop; develop it +1 EV later. At ISO 800, `EI 1600` works the same way. ISO 100 and ISO 800 are the camera's two native ISO groups; both share the same relative EI setting.

## Use

1. Install the full-feature module with the current release `Z62APP.BIN`.
2. Confirm `RAW video recording = 12-bit` in the Setup menu.
3. Set the camera movie ISO to **100** or **800** and enter movie mode.
4. Open **MENU → Setup menu → Exposure index** and select an EI value (or `Off`).
5. The video shooting screen shows a persistent `EI xxx` indicator at the top left (for example `EI 200` or `EI 1600`).
   - If the current video ISO is not 100 or 800, preview gain is not applied and a yellow circular exclamation badge appears next to the EI indicator; it disappears when returning to ISO 100/800.
   - The indicator is shown only in movie live view while RAW video recording is enabled; it hides in photo mode, menus, and playback.
6. Record normally. The module writes a `ZEI1` record in the ZRV v13 header (EI value, base ISO, 1/3-stop offset, Q12 preview gain).
7. During DNG conversion, the `zrv_converter` CLI and GUI parse `ZEI1` and write `BaselineExposure` in each DNG (for example EI 200 gives +1 EV); the GUI also shows the EI value after selecting a ZRV file. For manual development, apply the corresponding EV offset.

## Notes and limitations

- **RAW video only**: no EI preview gain in photo mode, non-RAW recording, when RAW video is off, or at video ISOs other than 100/800.
- **RAW pixels are unchanged**: preview gain is applied at the MIPU output stage after the RAW tap; ZRV RAW data keeps base-ISO exposure. The waveform brightens together with the preview.
- **Highlight headroom**: selecting EI above the base ISO intentionally underexposes the RAW to protect highlights; shadow signal-to-noise ratio drops and noise becomes more visible after lifting.
- **Metadata reflects the EI at recording start**: change EI before recording; mid-recording changes are not updated per frame in the ZRV header.
- **4K RAW is not supported**; only the 12-bit 1080p RAW path is available.

## Troubleshooting

- **No `Exposure index` menu**: make sure you use the full-feature release built with `--raw12-video`.
- **EI selected but preview does not brighten**: verify movie mode, `RAW video recording = 12-bit`, and movie ISO 100 or 800; gain is not applied outside movie live view.
- **No EI indicator**: verify the video live-view screen (not menu/playback) and that EI is not `Off`.
- **DNG has no EI adjustment**: verify the ZRV was recorded with EI active (contains `ZEI1`) and convert with the current `zrv_converter`; older ZRV files without the record are treated as no EI.
- **Yellow exclamation badge**: the current ISO is not one of the supported native ISO groups (100/800).

For custom builds, enable `--raw12-video` (EI menu is included with the RAW video build and the preview indicator with `--waveform`); see the [build guide](building.md).
