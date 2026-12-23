**中文** | [English](#english) | [返回首页](../README.md)

# RAW 视频（ZRV v13）

RAW 视频使用 `--raw12-video` 构建，将连续 RAW 帧保存为 ZRV v13 文件。EI 曝光指数见[曝光指数（EI）模式](exposure-index.md)。推荐在相机菜单中选择 12bit，并优先使用已通过 1080p60 真机验证的 MXIC 写窗口构建（见下方步骤）；当前 `release/Z62APP.BIN` 已包含这个 1080p60 验证构建。同时启用录像时长扩展（`--movie`）时，剩余录制时间会按压缩 12bit RAW 码率估算，并按 `Suppress MOV` 决定是否叠加原厂 MOV 码率；若构建未包含 `--movie`，剩余时间不会据此调整。压缩率随画面变化，正式拍摄前仍应短时试录并检查文件。

## 当前验证状态

- **1080p60 12bit：已验证可用。** 在 CFexpress A 卡、启用 MXIC 写窗口的直接写构建下，单 ZRV 长录正常；`Suppress MOV=On` 只写 ZRV，较早约 27 秒长录为 1600/1629 有效帧（约 98.2%，58.9 fps）。
- **同时录制 MOV/MP4：已验证可用。** `Suppress MOV=Off` 下混合录制约 113 秒：`DSC_1086.MOV` 为 1920×1080 60000/1001、6774 帧、113.013 秒，完整解码通过；ZRV 为 6662 条记录、6661 个有效帧，仅 1 个缺帧占位。混合录制必须使用 direct write + MXIC 窗口；ZRV 若走文件服务会占满文件服务队列并导致原生 MOV 写入异常。ZRV 文件序号会持久化到 `Z62MOD.CFG`，后续录制直接从下一个空序号开始，启动约 10–30ms；仅首次升级或配置缺少序号时会扫描一次已有 ZRV 文件（约每个文件 0.3s，已有 8 个文件约 2.6s）。
- **4K RAW：尚未测试，当前不可用。** 4K30 尝试会在启动内存分配阶段失败（生成 `RVSxxx.BIN`，reason `0x3002`），不会生成 4K ZRV；当前 4 槽缓冲与可用内存池无法容纳 4K 源帧。
- 早期 1080p24 / 1080p30 可使用 SD 卡录制的记录仍保留，但不等同于当前 1080p60 CFexpress 验证结论。

## 1080p60 录制步骤

1. 安装[全功能模块](../README.md#第三步安装全功能模块)并使用当前发布包：`release/Z62APP.BIN`（SHA-256 `d079b2785d6d21ac0c39e1d6e9b659b840adaf102a0de1d8fe04688dba0e1ba7`），其中包含 12bit RAW、MXIC 写窗口、OpenGate 等全部功能。
2. 在模块菜单确认 `RAW video = 12-bit`、`ZRV card = A (CFB)`。只录 ZRV 选 `Suppress MOV = On`；同时录制 MOV 选 `Suppress MOV = Off`。
3. 进入 1080p60 视频模式并按录像键录制；停止后 ZRV 和（混合模式下的）MOV 写入 CFexpress 卡。不要使用 4K 模式尝试 RAW 录制。首次升级后的第一次录制会扫描一次已有 ZRV 文件，可能比 MOV 晚约 2 秒开始；之后序号持久化，ZRV 与 MOV 基本同时启动。
4. 使用下方转换器或 `tools/zrv_to_dng.py` 检查 DNG/音频；首次使用先短录并确认文件与丢帧统计。

## ZRV 文件与位深

ZRV v13 是相机写出的连续 RAW 容器，不是 DNG，也不是可直接播放的视频。它保留帧记录、时间/写入诊断信息以及可选的音频和白平衡元数据。相机菜单提供 OFF、12bit、ZRV card 与 Suppress MOV；当前采集固定为 12bit。v13 头部的有效位深字段用于让转码器解释数据范围，并兼容读取旧版本实验文件。

## 使用 Rust 版本 `zrv_converter` 转码

`zrv_converter/` 提供共享转换库、命令行程序 `zrv-converter` 和 egui 图形界面 `zrv-converter-gui`，不依赖 Python。它将 ZRV v13 解码为未压缩 Bayer DNG 序列，支持 12bit、逐帧白平衡元数据、WAV 音频导出和丢帧补偿；不会直接生成 MOV/MP4，也不会对画面做去马赛克或自动白平衡校正。

### 获取与启动

在项目 GitHub Release 提供的转换器附件中，按电脑选择 Windows x86_64、macOS Intel x86_64 或 macOS Apple Silicon arm64 压缩包。解压后包含 CLI、GUI、中文说明及色彩配置文件。Windows 运行 `zrv-converter-gui.exe`；macOS 在解压目录运行 `./zrv-converter-gui`。当前发布包未签名或公证。

也可从源码编译，在仓库根目录运行：

```sh
cd zrv_converter
cargo build --release --features gui --bins
./target/release/zrv-converter-gui
```

两个程序生成在 `zrv_converter/target/release/`；Windows 文件名带 `.exe`。详细编译及发布说明见 [Rust 转换器 README](../zrv_converter/README.md)。

### 图形界面

1. 选择输入的 ZRV 文件。
2. 选择 DNG 输出文件名前缀，例如新建输出目录中的 `frames.dng`，实际生成 `frames-0001.dng` 等文件。
3. 如需音频，在「音频 WAV」中选择输出路径；未选择时不导出音频。
4. 选择「丢帧处理」：默认「复制上一帧」，也可选择「跳过」。按需设置色彩配置、帧数限制及覆盖选项。
5. 点击「开始转换」，完成后查看丢帧数量和比例、补帧、跳过及源数据重复统计，再将 DNG 序列导入支持 RAW 的软件处理。

只需检查文件时，选择输入后点击「仅分析丢帧 / 重复帧」，无需选择输出路径。CLI 对应命令为 `./zrv-converter /path/to/Z62V000.ZRV --probe`。转换报告区分全片与本次转换范围；设置帧数上限后，本次范围截至最后输出的原始帧号。重复数据不直接计为已确认丢帧，详细字段见 [转换器统计说明](../zrv_converter/README.md#丢帧与重复帧分析)。

### 命令行

以下命令在解压目录执行；Windows PowerShell 将 `./zrv-converter` 换为 `.\zrv-converter.exe`。

```sh
# 转换 DNG，并导出音频；默认复制上一帧补偿丢帧
./zrv-converter /path/to/Z62V000.ZRV \
  --output /path/to/output/frames.dng --wav /path/to/output/audio.wav

# 跳过缺帧
./zrv-converter /path/to/Z62V000.ZRV \
  --output /path/to/output/frames.dng --dropped-frames skip

# 小样本转换：最多输出 100 幅 DNG（包含补帧）
./zrv-converter /path/to/Z62V000.ZRV \
  --output /path/to/output/frames.dng --limit 100

# 仅导出音频
./zrv-converter /path/to/Z62V000.ZRV --wav /path/to/output/audio.wav
```

默认色彩配置嵌入程序，无需另行选择。`--color-profile PATH` 可指定配置 JSON，`--black-level N` 可覆盖黑电平，`--force` 允许覆盖同名输出。ZRV 中的白平衡增益会用于各帧 DNG 的 `AsShotNeutral`；没有白平衡记录时使用配置中的默认值。

丢帧补偿依据 ZRV 的缺帧记录：`--dropped-frames duplicate-previous`（默认）复制最近有效帧的像素和白平衡，支持连续缺帧及末尾缺帧，不进行运动插值。开头没有上一帧的缺帧会跳过；全片没有有效帧时不输出 DNG。`skip` 模式不补帧，文件名保留原始帧号间隙。CLI 的 JSON 报告包含输出总帧数、补帧数、开头缺帧数及文件哈希。

WAV 始终按完整录制时间轴导出，不随 `--limit` 或跳过模式缩短。若把跳过模式的 DNG 当成无间隙序列播放，画面时长会缩短；开头缺帧也需要按原始帧号对齐音频。建议先转换少量帧检查颜色和位深，再导出完整序列。

## 使用 `zrv_to_dng.py` 转码

`tools/zrv_to_dng.py` 将 ZRV v13 逐帧拆解、解码并写为未压缩 DNG 序列。每个 DNG 保存一幅 Bayer RAW 图像；工具不会把序列重新编码成 MOV，也不会对 RAW 做降噪、去马赛克、色彩渲染或自动白平衡校正。应在支持 RAW/DNG 的软件中继续处理这些文件。

在仓库根目录运行 Python 参考实现：

```sh
python3 tools/zrv_to_dng.py /path/to/Z62V000.ZRV --output /path/to/frames.dng
```

输出将采用 `frames-0001.dng`、`frames-0002.dng` 这样的序号文件名。输出路径指定的是文件名前缀；建议先创建独立输出目录，确保磁盘空间足够，并避免与已有帧文件重名。加 `--limit N` 可只转换前 N 个有效帧，适合先做小样本检查；加 `--force` 才会覆盖已存在的同名 DNG。

转码器默认读取 `tools/z62_liveview_color_profile.json`，并在报告中记录输入哈希、帧序号、位深、色彩配置和每帧输出哈希。可以通过 `--color-profile PATH` 指定其他兼容的色彩配置；用 `--black-level N` 按 DNG 输出码值覆盖黑电平。12bit 输出使用对应的 12bit 范围；旧版 10bit 实验文件的兼容处理保留在转换器中。没有 ZRV 白平衡记录时使用色彩配置中的默认值；存在开录初始白平衡及逐帧更新记录时，转码器将其映射到对应帧的 DNG `AsShotNeutral`。这只是写入 RAW 元数据，最终颜色仍由 RAW 解码器和色彩配置决定。

可选参数：

```text
--output PATH          DNG 文件名前缀和输出位置
--wav PATH             另行导出容器中的立体声 PCM 音频 WAV
--color-profile PATH   指定 DNG 色彩配置 JSON，默认使用 tools/z62_liveview_color_profile.json
--black-level N        覆盖输出 DNG 黑电平
--limit N              限制转换的有效帧数，0 表示不限制
--force                允许覆盖目标文件
```

只导出 WAV 时可省略 `--output`；若同时转 DNG 和导出音频，则同时提供两项。WAV 通过同一容器解析流程导出，缺失的音频样本以静音补齐。ZRV 中没有完整 PCM 负载时会报错。

脚本拒绝非 v13、损坏的记录、未知位深和超出所声明白电平的帧。若转码中断，检查终端错误和已生成帧，不要将部分输出当成完整序列。若颜色不正确，先确认使用了匹配机型/RAW 路径的色彩配置，并在 RAW 软件中检查 CFA、黑电平、白电平和 `AsShotNeutral`；转码器不会自动保证所有软件的渲染一致。

## WAV 音频示例

```sh
python3 tools/zrv_to_dng.py /path/to/Z62V000.ZRV \
  --output /tmp/zrv-frames.dng \
  --wav /tmp/Z62V000.wav
```

## RST 诊断文件

若录制时另有生成 RST 跟踪文件，可单独分析或与 ZRV 配对：

```sh
python3 tools/analyze_zrv_source.py /path/to/Z62V000.RST
python3 tools/analyze_zrv_source.py /path/to/Z62V000.ZRV /path/to/Z62V000.RST
```

RST 用于诊断采集和写入行为，不是转码输入；普通 ZRV 转 DNG 不需要 RST。启用写速基准或录像期队列跟踪会写入诊断数据，使用前应阅读对应构建说明和模块生成的上机提示。
---

# English

[中文](#raw-视频zrv-v13) | **English** | [Back to home](../README.en.md)

# RAW video (ZRV v13)

RAW video uses a `--raw12-video` build and stores continuous RAW frames in ZRV v13. For Exposure Index (EI), see [Exposure Index (EI) mode](exposure-index.md#english). Select 12-bit in the camera menu and use the MXIC write-window build that has been validated for 1080p60 (see the steps below); the current `release/Z62APP.BIN` includes this 1080p60-validated build. When recording-duration extension (`--movie`) is also enabled, the remaining-time estimate uses the compressed 12-bit RAW rate and adds the native MOV rate according to `Suppress MOV`; without `--movie` the remaining time is not adjusted for RAW. Compression varies with the scene, so make a short test and inspect the files before important use.

## Current verification status

- **1080p60 12-bit: validated and usable.** With a CFexpress A card and the direct-write build with the MXIC write window, ZRV-only recording works; an earlier ~27-second run with `Suppress MOV=On` produced 1600 valid frames out of 1629 (about 98.2%, 58.9 fps).
- **Simultaneous MOV/MP4 recording: validated and usable.** With `Suppress MOV=Off`, a mixed recording of about 113 seconds produced `DSC_1086.MOV` at 1920×1080 60000/1001, 6774 frames, 113.013 s, decoding cleanly; ZRV contains 6662 records with 6661 valid frames and only one missing-frame placeholder. Mixed recording must use direct write + the MXIC window: routing ZRV through the file service saturates that queue and makes the native MOV writer fail. The ZRV file sequence is persisted in `Z62MOD.CFG`, so later recordings start directly from the next free index (~10–30 ms). Only the first run after installation or with a missing saved index scans existing ZRV files once (about 0.3 s per file, ~2.6 s for 8 files).
- **4K RAW: not tested and currently unavailable.** A 4K30 attempt fails during startup memory allocation (writes `RVSxxx.BIN`, reason `0x3002`) and produces no 4K ZRV. The current 4-slot buffers and available memory pools cannot fit 4K source frames.
- Earlier results showing 1080p24 / 1080p30 on SD cards remain recorded, but they do not represent the current 1080p60 CFexpress result.

## 1080p60 recording steps

1. Install the [full-feature module](../README.en.md#step-3-install-the-full-feature-module) and use the current release: `release/Z62APP.BIN` (SHA-256 `d079b2785d6d21ac0c39e1d6e9b659b840adaf102a0de1d8fe04688dba0e1ba7`), which includes 12-bit RAW, the MXIC write window, OpenGate, and all other features.
2. In the module menu confirm `RAW video = 12-bit` and `ZRV card = A (CFB)`. Use `Suppress MOV = On` for ZRV-only recording; use `Suppress MOV = Off` to record MOV simultaneously.
3. Enter 1080p60 movie mode and press record; after stopping, ZRV (and MOV in mixed mode) are written to the CFexpress card. Do not attempt 4K RAW recording. The very first recording after installation scans existing ZRV files once and may start ZRV about 2 seconds after MOV; after the sequence is saved, ZRV and MOV start essentially together.
4. Convert or inspect with the converter below or `tools/zrv_to_dng.py`; start with a short clip and check the file and dropped-frame statistics.

## ZRV files and bit depth

ZRV v13 is a continuous RAW container, not DNG or a directly playable video. It retains frame records, timing/write diagnostics, and optional audio and white-balance metadata. The camera menu offers OFF, 12-bit, ZRV card, and Suppress MOV; capture is fixed at 12-bit. The effective-depth header field tells converters which range to use and keeps old experimental files readable.

## Convert with the Rust `zrv_converter`

`zrv_converter/` provides a shared library, the `zrv-converter` CLI, and the `zrv-converter-gui` egui interface, without a Python dependency. It decodes ZRV v13 to uncompressed Bayer DNG sequences, supports 12-bit data, per-frame white balance, WAV export, and dropped-frame compensation. It does not create MOV/MP4, demosaic images, or apply automatic white-balance correction.

### Get and launch the converter

Choose a converter archive from the project's GitHub Release assets for Windows x86_64, macOS Intel x86_64, or macOS Apple Silicon arm64. Archives include CLI, GUI, documentation, and a color profile. On Windows run `zrv-converter-gui.exe`; on macOS run `./zrv-converter-gui` from the extracted directory. Packages are currently unsigned and not notarized.

Alternatively, build from the repository root:

```sh
cd zrv_converter
cargo build --release --features gui --bins
./target/release/zrv-converter-gui
```

Both programs are placed in `zrv_converter/target/release/`, with `.exe` suffixes on Windows. See the [converter README](../zrv_converter/README.en.md) for build and release details.

### Graphical interface

1. Select the input ZRV.
2. Choose a DNG filename prefix, such as `frames.dng` inside a new output directory. Actual files will be named `frames-0001.dng`, etc.
3. Select an output path under “音频 WAV” to export audio. Leaving it unset disables audio export.
4. Under “丢帧处理”, choose the default “复制上一帧” (duplicate previous) or “跳过” (skip). Set an optional color profile, frame limit, and overwrite permission as needed.
5. Click “开始转换” (start conversion). On completion, review missing-frame counts and percentages, inserted and skipped frames, and repeated source payloads before importing the DNG sequence into RAW-capable software.

To inspect a clip without converting, select the input and click “仅分析丢帧 / 重复帧”; no output path is required. The CLI equivalent is `./zrv-converter /path/to/Z62V000.ZRV --probe`. Reports distinguish the whole clip from the converted timeline prefix, ending at the last output ordinal when the frame limit is reached. Repeated data is reported separately from confirmed missing frames. See [analysis fields](../zrv_converter/README.en.md#missing-and-repeated-frame-analysis).

The current GUI labels are Chinese.

### Command line

Run these commands from the extracted directory. In Windows PowerShell replace `./zrv-converter` with `.\zrv-converter.exe`.

```sh
# DNG and audio; missing frames duplicate the previous frame by default
./zrv-converter /path/to/Z62V000.ZRV \
  --output /path/to/output/frames.dng --wav /path/to/output/audio.wav

# Skip missing frames
./zrv-converter /path/to/Z62V000.ZRV \
  --output /path/to/output/frames.dng --dropped-frames skip

# Output at most 100 DNGs, including duplicates
./zrv-converter /path/to/Z62V000.ZRV \
  --output /path/to/output/frames.dng --limit 100

# Audio only
./zrv-converter /path/to/Z62V000.ZRV --wav /path/to/output/audio.wav
```

The default color profile is embedded. Use `--color-profile PATH` for another JSON profile, `--black-level N` to override black level, and `--force` to overwrite existing output. ZRV white-balance gains set each DNG's `AsShotNeutral`; files without white-balance records use profile defaults.

Compensation uses explicit ZRV missing-frame records. `--dropped-frames duplicate-previous` (default) copies the latest valid frame's pixels and white balance, including consecutive and trailing gaps; it does not interpolate motion. Leading gaps have no previous frame and are skipped. A stream without valid frames produces no DNGs. `skip` omits missing frames and retains gaps in filename ordinals. The CLI JSON report includes output count, duplicate count, leading missing frames, and file hashes.

WAV always uses the complete recording timeline and is not shortened by `--limit` or skip mode. Playing skipped frames as a gapless sequence shortens video duration; leading missing frames also require audio alignment using original ordinals. Convert a small sample to inspect color and depth before exporting everything.

## Convert with `zrv_to_dng.py`

`tools/zrv_to_dng.py` parses and decodes ZRV v13 into uncompressed DNGs, each containing a Bayer RAW image. It does not encode MOV, denoise, demosaic, render colors, or apply automatic white-balance correction. Continue processing in RAW/DNG-capable software.

Run the Python reference implementation from the repository root:

```sh
python3 tools/zrv_to_dng.py /path/to/Z62V000.ZRV --output /path/to/frames.dng
```

Outputs are named `frames-0001.dng`, `frames-0002.dng`, etc. The output argument specifies a filename prefix. Create a separate directory with sufficient space and avoid name conflicts. `--limit N` converts only the first N valid frames for sampling; `--force` allows overwriting existing DNGs.

The converter reads `tools/z62_liveview_color_profile.json` by default and reports the input hash, frame ordinals, depth, profile, and output hashes. `--color-profile PATH` selects another compatible profile, while `--black-level N` overrides black level in output code values. 12-bit output uses the corresponding 12-bit range; compatibility handling for old experimental 10-bit files remains in the converter. With no ZRV white-balance record, profile defaults apply. Initial and per-frame white-balance records map to each DNG's `AsShotNeutral`. These are RAW metadata; final color still depends on the decoder and profile.

Options:

```text
--output PATH          DNG filename prefix and output location
--wav PATH             Export embedded stereo PCM audio to WAV
--color-profile PATH   DNG profile JSON; defaults to tools/z62_liveview_color_profile.json
--black-level N        Override output DNG black level
--limit N              Limit valid frames; 0 means unlimited
--force                Allow overwriting output files
```

For WAV-only export, omit `--output`. For both outputs, supply both options. WAV uses the same container parser and fills missing audio samples with silence. A ZRV without complete PCM payload causes an error.

The script rejects non-v13 files, damaged records, unknown depths, and frames exceeding the declared white level. If conversion stops, inspect the error and generated frames; do not treat partial output as complete. If colors are wrong, verify the profile matches the camera/RAW path and inspect CFA, black level, white level, and `AsShotNeutral` in your RAW software. The converter cannot ensure identical rendering across applications.

## WAV example

```sh
python3 tools/zrv_to_dng.py /path/to/Z62V000.ZRV \
  --output /tmp/zrv-frames.dng \
  --wav /tmp/Z62V000.wav
```

## RST diagnostics

If recording also produced an RST trace, analyze it alone or with its ZRV:

```sh
python3 tools/analyze_zrv_source.py /path/to/Z62V000.RST
python3 tools/analyze_zrv_source.py /path/to/Z62V000.ZRV /path/to/Z62V000.RST
```

RST diagnoses acquisition and writing; it is not conversion input, and normal ZRV-to-DNG conversion does not require it. Write benchmarks and recording queue traces generate diagnostic data. Read the relevant build and on-camera test instructions before enabling them.