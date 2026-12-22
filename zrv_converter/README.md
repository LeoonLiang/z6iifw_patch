**中文** | [English](README.en.md)

# ZRV 转换器

这是 ZRV v13 转 DNG 的 Rust 实现，包含可复用的 `zrv_converter` 库和两个可执行程序：

- `zrv-converter`：命令行转换器。
- `zrv-converter-gui`：基于 egui/eframe 的桌面图形界面，支持原生文件选择器和转换进度。GUI 需要启用 `gui` feature。

核心库负责解析 Nikon Z 6II C 1.70 的 ZRV v13 容器、解码 Nikon F0 无损 RAW 帧、写入未压缩 16-bit Bayer DNG、将录制的白平衡增益写入 `AsShotNeutral`，解析可选的 `ZEI1` 曝光指数元数据并写入 DNG `BaselineExposure`，并导出容器内的立体声 PCM WAV。10-bit DNG 使用 `WhiteLevel=1023`；12-bit DNG 使用色彩配置中的白电平。默认色彩配置随项目保存在 `README.profile.json`，与仓库中的 `tools/z62_liveview_color_profile.json` 内容相同。

转换器按需分段读取 ZRV，不会把整个源文件载入内存：解析阶段只记录帧载荷的偏移和长度；丢帧/重复分析以固定大小的缓冲区流式计算每帧载荷的 SHA-256；转换时仅读取当前解码帧的载荷；导出 WAV 时按音频块读取 PCM；输入文件哈希也采用流式读取。

## 编译

建议使用 Rust 1.85 或更新版本；启用 GUI 时 Cargo 需要解析 edition 2024 的间接依赖。

在 `zrv_converter` 目录运行：

```sh
# 编译命令行版本
cargo build --release --bin zrv-converter

# 编译 egui 图形界面版本
cargo build --release --features gui --bin zrv-converter-gui
```

编译完成后，可执行文件位于：

```text
target/release/zrv-converter
target/release/zrv-converter-gui
```

macOS 上 GUI 可直接启动：

```sh
./target/release/zrv-converter-gui
```

GUI 可选择 ZRV 输入文件、DNG 输出文件名前缀和可选色彩配置；也可限制转换帧数并选择是否覆盖已有文件。选择文件后会立即解析并显示分辨率、帧率和「EI 指数」，并在小窗中解码显示第一帧预览图；转换在后台执行，窗口显示进度，完成后显示输出帧数、丢帧数及比例、补帧数、跳过数和源数据重复数。只选择输入文件时，也可点击「仅分析丢帧 / 重复帧」分析全片。

## GitHub 自动构建与发布

`.github/workflows/zrv-converter.yml` 仅支持手动触发。在 GitHub Actions 中选择「Build and release ZRV Converter」→「Run workflow」，填写已推送的版本标签 `release_tag`（例如 `v0.4.3`）。流程会检出该标签的源码，在 Windows x86_64、macOS Intel x86_64 和 macOS Apple Silicon arm64 原生 runner 上分别测试和构建 CLI、GUI；三个平台全部成功后，创建或更新该标签的 GitHub Release。推送代码、标签和 PR 均不会自动触发。

Windows 包为 `zrv-converter-windows-x86_64.zip`；macOS 包为 `zrv-converter-macos-x86_64.tar.gz` 和 `zrv-converter-macos-arm64.tar.gz`。每包包含两个可执行文件、中文 README、色彩配置和许可证，并附带 SHA-256 校验文件。默认色彩配置嵌入程序，不依赖编译机器上的源码目录。GUI 优先使用系统中文字体，Windows 尝试微软雅黑和黑体，macOS 使用系统中文字体。

Release 同时提供带平台后缀的 CLI 和 GUI 独立可执行文件及各自 SHA-256，例如 `zrv-converter-gui-windows-x86_64.exe`、`zrv-converter-gui-macos-arm64`。macOS 独立下载后可能需要 `chmod +x`，推荐使用保留执行权限的 tar.gz 包。重跑同一标签会替换同名附件，不更改标签指向。

产物未进行代码签名或 Apple 公证，也未封装为 macOS `.app`。请先把 workflow 推送到默认分支，使手动入口可用；所填标签必须存在且包含要发布的转换器源码。

## 命令行用法

将全部有效帧转换为编号 DNG：

```sh
cargo run --release --bin zrv-converter -- Z62V000.ZRV --output frames.dng
```

只转换前 100 帧，并允许覆盖同名文件：

```sh
cargo run --release --bin zrv-converter -- Z62V000.ZRV \
  --output frames.dng --limit 100 --force
```

指定色彩配置、覆盖黑电平或不使用色彩配置：

```sh
cargo run --release --bin zrv-converter -- input.ZRV \
  --output frame.dng --color-profile profile.json --black-level 252
cargo run --release --bin zrv-converter -- input.ZRV --output frame.dng --no-profile
```

仅导出嵌入的 WAV，或同时输出 DNG 和 WAV：

```sh
cargo run --release --bin zrv-converter -- input.ZRV --wav audio.wav
cargo run --release --bin zrv-converter -- input.ZRV \
  --output frame.dng --wav audio.wav
```

`--output` 指定文件名前缀，不是单帧固定文件名。输出会追加帧序号，例如 `frame-0001.dng`。CLI 在标准输出中打印 JSON 报告，包括输入/输出哈希、画面尺寸、有效位深、帧序号、色彩设置、流计时摘要和可选 WAV 信息。

## 丢帧补偿

CLI 和 GUI 默认选择「复制上一帧」。根据 ZRV 中明确记录的缺帧位置，复制最近有效帧的像素、白平衡和其他 DNG 元数据，中间及末尾连续缺帧均会补齐；不会插值生成新画面。首个有效帧之前没有上一帧，因此跳过这些缺帧，并在报告的 `leading_missing_frames` 中记录；全片无有效帧时不输出 DNG。

```sh
# 默认补帧
./target/release/zrv-converter input.ZRV --output frame.dng --dropped-frames duplicate-previous
# 跳过缺帧，文件编号保留原始帧号间隙
./target/release/zrv-converter input.ZRV --output frame.dng --dropped-frames skip
```

`--limit` 限制实际输出的 DNG 数量，包含复制帧。报告的 `duplicated_frames` 是补帧数，`frames` 是输出总数，`stream.missing_frames` 仍为源文件缺帧数。GUI 的「丢帧处理」选项使用同样规则。

WAV 始终按原录制时间轴完整导出，不因跳过缺帧或 `--limit` 缩短。跳过模式若将输出作为连续序列播放，会缩短画面时长；开头缺帧被跳过时，也需按原始帧号对齐音频。

## 丢帧与重复帧分析

转换结束后，CLI 在标准错误输出和 GUI 窗口中显示统计摘要；CLI 的标准输出仍为 JSON，可重定向保存。分析沿用 `tools/analyze_zrv_source.py` 的源 NEF 载荷 SHA-256 判重方式，不需要 Python 或 RST 文件。仅分析全片、不输出 DNG/WAV：

```sh
./target/release/zrv-converter input.ZRV --probe
```

`--probe` 不能与 `--output`、`--wav` 同用，始终分析完整源文件，不受 `--limit` 或补帧模式影响。仅分析不会解码 RAW 像素，不能代替完整转换验证。需要 RST 采集时序或流水线关联时，继续使用 Python 工具。

转换报告新增 `probe`（全片）和 `converted_probe`（本次转换范围），仅分析报告包含 `probe`。本次范围从原始时间轴位置 1 开始；达到 `--limit` 时截至最后输出的帧号，否则涵盖全片，包含开头与末尾缺帧。主要字段如下：

| 字段 | 含义 |
| --- | --- |
| `records` / `valid_frames` | 时间轴位置总数 / 有效源帧数，不包含转换器补帧 |
| `missing_frames` / `missing_percent` | 明确记录的缺帧数 / 占时间轴位置总数的百分比；空文件时间轴为 0% |
| `missing_ordinals` | 缺失的原始帧号 |
| `distinct_payloads` / `repeated_frames` | 不同源载荷数量 / 重复出现的帧数（有效帧数减不同载荷数） |
| `contiguous_repeated_frames` | 原始帧号相邻且载荷相同的重复帧数，每段首帧不算重复 |
| `repeated_runs` / `contiguous_run_lengths` | 连续相同载荷的帧号分组 / 各连续段长度的数量分布（含单帧段） |
| `repeated_payload_groups` / `repeated_payload_intervals` | 所有相同载荷的帧号分组 / 同一载荷相邻出现之间的帧号间隔分布 |

摘要中的“补帧”是转换器复制写出的 DNG 数量，“跳过”是本次范围内缺帧数减补帧数。源数据重复与转换器补帧分开统计；相同载荷只证明数据重复，不直接认定为传感器丢帧，不与 `missing_frames` 相加。白平衡元数据变化不会影响源载荷判重。

例如 7 个时间轴位置中有 3 个缺帧（包括 1 个开头缺帧），默认模式会输出 6 个 DNG：4 个有效源帧和 2 个补帧；摘要显示丢帧 `3 / 7（42.86%）`，跳过 1 帧。

库调用可用 `probe_file(Path::new("input.ZRV"))` 获取同样的分析；`convert_file` 自动附带上述统计。

## 曝光指数（EI）元数据

ZRV v13 文件头 word 28–33 可选记录 `ZEI1` 曝光指数（小端）：magic `0x3149455a`（`ZEI1`）、版本 `1`、EI 数值、基础 ISO、RAW 欠曝偏移（1/3 档）和预览增益 Q12。转换器校验各字段一致性，支持以下两组：

| 基础 ISO | EI 档位 | 偏移（1/3 档） | 预览增益 Q12 |
| --- | --- | --- | --- |
| 100 | 100 / 125 / 160 / 200 / 250 / 320 / 400 | 0–6 | 4096 / 5161 / 6502 / 8192 / 10321 / 13004 / 16384 |
| 800 | 800 / 1000 / 1250 / 1600 / 2000 / 2500 / 3200 | 0–6 | 4096 / 5161 / 6502 / 8192 / 10321 / 13004 / 16384 |

全 0 表示没有 EI 元数据；非零但魔数、版本、组别、偏移或增益不匹配会报告错误。转换/仅分析报告的顶层和 `stream` 均包含 `exposure_index`（无元数据时为 `null`）：

```json
{
  "ei": 400,
  "base_iso": 100,
  "offset_thirds": 6,
  "exposure_offset_ev": 2.0,
  "preview_gain_q12": 16384
}
```

`exposure_offset_ev` 为 RAW 欠曝的 EV（正数表示 RAW 欠曝、后期需提亮）。每个 DNG 写入 TIFF tag 50730 `BaselineExposure`（SRATIONAL，值为 `offset_thirds/3` EV）。CLI 的 stderr 摘要和 GUI 摘要会显示类似 `曝光指数: EI 400（基础 ISO 100，RAW 欠曝 +2.00 EV，预览增益 4.000×）`；没有元数据时显示 `曝光指数: 未记录`。库调用可用 `read_header_exposure_index(Path::new("input.ZRV"))` 只读取文件头获取该信息。

## 库接口

```rust,no_run
use std::path::PathBuf;
use zrv_converter::{convert_file, ColorProfile, ConvertOptions};

let report = convert_file(
    std::path::Path::new("input.ZRV"),
    &ConvertOptions {
        output: PathBuf::from("frame.dng"),
        profile: Some(ColorProfile::liveview_default()?),
        black_level: None,
        limit: None,
        force: false,
        export_wav: None,
        dropped_frames: Default::default(),
    },
    |done, total| eprintln!("{done}/{total}"),
)?;
# Ok::<(), Box<dyn std::error::Error>>(())
```

## 测试与兼容范围

在项目目录运行 `cargo test`。当前解析器支持的 Z62 v13 画面尺寸和帧率与 Python 参考转换器一致。相机文件兼容性和 DNG 渲染效果仍需使用真机录制的 ZRV 文件及支持 RAW 的软件核验。
