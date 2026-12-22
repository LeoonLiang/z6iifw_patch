**中文** | [English](#english) | [返回首页](../README.md)

# 曝光指数（EI）模式

适用于 Nikon Z 6II C 1.70，仅在 **RAW 视频**（ZRV）模式下生效。EI 是拍摄评级偏移：相机传感器按所选基准 ISO 正常曝光，模块让预览随 EI 变亮，并把这档偏移记录到 ZRV 头元数据，后期转 DNG 时自动写入 `BaselineExposure`。它不是提高传感器灵敏度，也不是新增动态范围。

## 档位与映射

EI 档位按相对基准 ISO 的 0 到 +2 档、1/3 档步进选择；菜单标签随当前视频 ISO 自动切换。

| 当前视频 ISO | 可选 EI | RAW 欠曝 / 后期提亮 | 预览增益 |
| --- | --- | --- | --- |
| 100 | 100 / 125 / 160 / 200 / 250 / 320 / 400 | 0 / 1/3 / 2/3 / 1 / 4/3 / 5/3 / 2 EV | 1× / 1.26× / 1.59× / 2× / 2.52× / 3.17× / 4× |
| 800 | 800 / 1000 / 1250 / 1600 / 2000 / 2500 / 3200 | 0 / 1/3 / 2/3 / 1 / 4/3 / 5/3 / 2 EV | 1× / 1.26× / 1.59× / 2× / 2.52× / 3.17× / 4× |

例如：ISO 100 下选择 `EI 200`，RAW 实际欠曝 1 档、预览按 +1 档提亮，后期按 +1 EV 显影；ISO 800 下选择 `EI 1600` 同理。ISO 100 与 ISO 800 是相机的两个原生 ISO 档位，两组菜单共用同一份相对档位配置。

## 开启和使用

1. 安装全功能模块并确认卡根 `Z62APP.BIN` 为当前发布包。
2. 在设定菜单中确认 `RAW video recording = 12-bit`。
3. 把相机的视频 ISO 设为 **100** 或 **800**，进入视频模式（待机或录像均可）。
4. 打开 **MENU → 设定菜单 → Exposure index**，选择 `Off` 或对应的 EI 档位；选择后返回拍摄画面。
5. 视频拍摄界面左上角会常驻显示 `EI xxx` 指示（如 `EI 200`、`EI 1600`）。
   - 当前视频 ISO 不是 100 或 800 时，EI 预览增益不会应用，指示右下角出现黄色圆形感叹号警告徽标；切回 ISO 100/800 后自动恢复。
   - 仅在 RAW 视频录制功能开启且处于视频拍摄界面时显示；照片模式、菜单、回放页面自动隐藏。
6. 正常录像，模块会在 ZRV v13 文件头写入 `ZEI1` 元数据（EI 数值、基础 ISO、1/3 档偏移、预览增益 Q12）。
7. 转码 DNG 时，`zrv_converter` 的 CLI 和 GUI 会解析 `ZEI1`，并在每张 DNG 写入 `BaselineExposure`（例如 EI 200 对应 +1 EV）；GUI 选择 ZRV 后会显示 EI 指数。若手动显影，请按对应 EV 提亮。

## 行为与注意事项

- **只影响 RAW 视频录制**：照片模式、非 RAW 录制、RAW 视频关闭或视频 ISO 非 100/800 时，不应用 EI 预览增益。
- **不改 RAW 像素**：预览增益写入 MIPU 输出增益寄存器，位置在 RAW 抽头之后，ZRV 中的 RAW 数据保持基准 ISO 曝光；波形图随预览一起变亮。
- **保留高光**：选择高于基准 ISO 的 EI 会让 RAW 有意识地欠曝，从而为高光留出余量；代价是暗部信噪比下降，后期需要提亮，噪点会更明显。
- **元数据按录制开始时的 EI 写入**：需要改变 EI 时请在开录前调整；录制中调整不会逐帧更新 ZRV 文件头。
- **4K RAW 不支持**：当前仅 12bit 1080p RAW 路径可用。

## 排查

- **菜单里没有 `Exposure index`**：确认使用包含 `--raw12-video` 的全功能发布包，且设定菜单已正常加载。
- **选了 EI 但预览不变亮**：确认处于视频模式、`RAW video recording` 为 `12-bit`、当前视频 ISO 为 100 或 800，并注意非视频实时取景状态不会应用增益。
- **左上角没有 EI 指示**：确认在视频实时取景界面（不是菜单/回放），且 EI 不为 `Off`。
- **DNG 没有 EI 调整**：确认 ZRV 是在 EI 生效时录制（ZRV 头含 `ZEI1`），并使用当前 `zrv_converter` 转换；旧 ZRV 文件没有该记录时按无 EI 处理。
- **看到黄色感叹号**：当前 ISO 不属于 EI 支持的两个原生 ISO（100/800），切回 100 或 800。

自行构建时需启用 `--raw12-video`（EI 菜单随 RAW 视频构建编入，预览指示随 `--waveform` 构建编入）；详见[构建说明](building.md)。

---

# English

[中文](#曝光指数ei模式) | **English** | [Back to home](../README.en.md)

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
