[中文](README.md) | **English**

# ZRV Converter

A Rust implementation of ZRV v13 to DNG conversion, with a reusable `zrv_converter` library and two executables:

- `zrv-converter`: command-line converter.
- `zrv-converter-gui`: egui/eframe desktop interface with native file dialogs and progress reporting. Requires the `gui` feature.

The library parses Nikon Z 6II C 1.70 ZRV v13 containers, decodes Nikon F0 lossless RAW frames, writes uncompressed 16-bit Bayer DNGs, maps recorded white-balance gains to `AsShotNeutral`, parses optional `ZEI1` exposure-index metadata into DNG `BaselineExposure`, and exports embedded stereo PCM to WAV. 10-bit DNGs use `WhiteLevel=1023`; 12-bit DNGs use the profile's white level. The default profile is embedded from `README.profile.json`, matching `tools/z62_liveview_color_profile.json` in the repository.

The converter reads ZRV files on demand in bounded chunks instead of loading the whole source file into memory: parsing records only each frame payload's offset and length; missing/repeated-frame analysis hashes payloads with a fixed-size streaming buffer; conversion reads only the payload of the frame being decoded; WAV export reads PCM block by block; the input file hash is also streamed.

## Build

Use Rust 1.85 or newer; GUI dependencies include packages using edition 2024. CI uses the current stable toolchain.

Run in `zrv_converter`:

```sh
# CLI
cargo build --release --bin zrv-converter

# GUI
cargo build --release --features gui --bin zrv-converter-gui
```

Executables are created at:

```text
target/release/zrv-converter
target/release/zrv-converter-gui
```

Windows executables have an `.exe` suffix. On macOS, launch the GUI with:

```sh
./target/release/zrv-converter-gui
```

The GUI selects input ZRV, DNG prefix, optional WAV output and color profile, dropped-frame handling, frame limit, and overwrite permission. Selecting a file immediately parses and displays the resolution, frame rate, and “EI 指数” line, and decodes the first frame into a small preview window. Conversion runs in a background thread with progress displayed. Completion shows output count, missing-frame count and percentage, inserted and skipped frames, and repeated source payloads. Select an input and click “仅分析丢帧 / 重复帧” to analyze the whole clip without converting it. Current UI labels are Chinese.

## GitHub builds and releases

`.github/workflows/zrv-converter.yml` runs **manually only**. In GitHub Actions, select “Build and release ZRV Converter” → “Run workflow” and enter an existing pushed tag in `release_tag`, such as `v0.4.3`. The workflow checks out that tag and tests/builds CLI and GUI on native Windows x86_64, macOS Intel x86_64, and macOS Apple Silicon arm64 runners. Once all builds succeed, it creates or updates the tag's GitHub Release. Pushes, tags, and pull requests do not trigger it automatically.

Archives are named `zrv-converter-windows-x86_64.zip`, `zrv-converter-macos-x86_64.tar.gz`, and `zrv-converter-macos-arm64.tar.gz`. Each includes both executables, documentation, the color profile, and license, with a separate SHA-256 file. The embedded default profile does not depend on the build machine's source directory. The GUI tries Microsoft YaHei and SimHei on Windows and system Chinese fonts on macOS.

Releases also include individual CLI and GUI executables with platform suffixes and their hashes, such as `zrv-converter-gui-windows-x86_64.exe` and `zrv-converter-gui-macos-arm64`. An individually downloaded macOS binary may require `chmod +x`; the tar.gz package preserves executable permissions. Rerunning a tag replaces assets with matching names without moving the tag.

Binaries are unsigned, not Apple-notarized, and not packaged as macOS `.app` bundles. Push the workflow to the default branch to make the manual entry available. The selected tag must exist and contain the converter source you intend to release.

## CLI usage

Convert to numbered DNGs, compensating for missing frames by default:

```sh
cargo run --release --bin zrv-converter -- Z62V000.ZRV --output frames.dng
```

Output at most 100 frames, including duplicates, and allow overwriting:

```sh
cargo run --release --bin zrv-converter -- Z62V000.ZRV \
  --output frames.dng --limit 100 --force
```

Select a profile, override black level, or disable the profile:

```sh
cargo run --release --bin zrv-converter -- input.ZRV \
  --output frame.dng --color-profile profile.json --black-level 252
cargo run --release --bin zrv-converter -- input.ZRV --output frame.dng --no-profile
```

Export WAV only, or both DNG and WAV:

```sh
cargo run --release --bin zrv-converter -- input.ZRV --wav audio.wav
cargo run --release --bin zrv-converter -- input.ZRV \
  --output frame.dng --wav audio.wav
```

`--output` is a filename prefix, not a single fixed filename. Frame ordinals are appended, such as `frame-0001.dng`. The CLI prints a JSON report containing input/output hashes, geometry, effective depth, ordinals, color settings, timing summary, and optional WAV information.

## Dropped-frame compensation

CLI and GUI default to **duplicate previous**. Explicit missing-frame records are filled using the most recent valid frame's pixels, white balance, and other DNG metadata. Consecutive and trailing gaps are supported; no new motion is interpolated. Leading missing frames have no predecessor and are skipped, with the count reported as `leading_missing_frames`. A stream containing no valid frames produces no DNGs.

```sh
# Default: duplicate the previous frame
./target/release/zrv-converter input.ZRV --output frame.dng --dropped-frames duplicate-previous
# Skip missing frames and retain gaps in filename ordinals
./target/release/zrv-converter input.ZRV --output frame.dng --dropped-frames skip
```

`--limit` caps the number of DNGs actually written, including duplicates. `duplicated_frames` reports inserted frames; `frames` reports total output, and `stream.missing_frames` remains the source missing-frame count. The GUI's “丢帧处理” option uses the same rules.

WAV always covers the full recording timeline, regardless of skip mode or `--limit`. Playing skipped output as a continuous, gapless sequence shortens video duration. Leading gaps require audio alignment using original frame ordinals.

## Missing and repeated frame analysis

On completion, the CLI prints a summary to stderr and the GUI displays it in the window. CLI stdout remains JSON for redirection. Analysis follows the source NEF payload SHA-256 comparisons in `tools/analyze_zrv_source.py`, without requiring Python or an RST file. To analyze a whole clip without writing DNG or WAV files:

```sh
./target/release/zrv-converter input.ZRV --probe
```

`--probe` conflicts with `--output` and `--wav`. It always analyzes the whole source, regardless of `--limit` or the compensation mode. It does not decode RAW pixels and cannot replace full conversion validation. Continue using the Python tool for RST capture timing and pipeline correlation.

Conversion reports include `probe` for the entire source and `converted_probe` for the converted timeline prefix. Probe-only reports include `probe`. The converted prefix starts at original timeline position 1 and ends at the last output ordinal if `--limit` is reached; otherwise it covers the entire clip, including leading and trailing gaps.

| Field | Meaning |
| --- | --- |
| `records` / `valid_frames` | Timeline positions / valid source frames, excluding inserted frames |
| `missing_frames` / `missing_percent` | Explicit missing records / their percentage of timeline positions; 0% for an empty timeline |
| `missing_ordinals` | Missing original frame ordinals |
| `distinct_payloads` / `repeated_frames` | Unique source payloads / repeat occurrences (valid frames minus unique payloads) |
| `contiguous_repeated_frames` | Repeats with consecutive original ordinals and identical payloads, excluding each run's first frame |
| `repeated_runs` / `contiguous_run_lengths` | Groups of consecutive identical frames / histogram of run lengths, including singletons |
| `repeated_payload_groups` / `repeated_payload_intervals` | Groups of all identical payloads / histogram of ordinal intervals between successive occurrences of each payload |

The summary's inserted count is the number of DNGs duplicated by the converter. Its skipped count is missing frames within the converted prefix minus inserted frames. Repeated source payloads are counted separately from inserted frames and are not added to `missing_frames`: identical data alone does not establish sensor frame loss. White-balance metadata does not affect payload comparisons.

For example, a seven-position timeline with three missing frames, including one leading gap, produces six DNGs by default: four valid source frames and two inserted frames. The summary reports `3 / 7 (42.86%)` missing and one skipped frame.

Library users can call `probe_file(Path::new("input.ZRV"))` for the same analysis; `convert_file` includes these statistics automatically.

## Exposure index (EI) metadata

ZRV v13 header words 28–33 optionally record `ZEI1` exposure index (little-endian): magic `0x3149455a` (`ZEI1`), version `1`, EI value, base ISO, RAW underexposure offset in 1/3-stop units, and preview gain Q12. The converter validates their consistency and supports two groups:

| Base ISO | EI values | Offset (1/3-stop units) | Preview gain Q12 |
| --- | --- | --- | --- |
| 100 | 100 / 125 / 160 / 200 / 250 / 320 / 400 | 0–6 | 4096 / 5161 / 6502 / 8192 / 10321 / 13004 / 16384 |
| 800 | 800 / 1000 / 1250 / 1600 / 2000 / 2500 / 3200 | 0–6 | 4096 / 5161 / 6502 / 8192 / 10321 / 13004 / 16384 |

All zeros mean no EI metadata; nonzero metadata with a mismatched magic, version, group, offset, or gain is reported as an error. Conversion and probe reports include `exposure_index` at the top level and inside `stream` (`null` when absent):

```json
{
  "ei": 400,
  "base_iso": 100,
  "offset_thirds": 6,
  "exposure_offset_ev": 2.0,
  "preview_gain_q12": 16384
}
```

`exposure_offset_ev` is the RAW underexposure in EV (positive means the RAW is underexposed and needs later brightening). Every DNG receives TIFF tag 50730 `BaselineExposure` (SRATIONAL, value `offset_thirds/3` EV). The CLI stderr summary and GUI summary show a line such as `曝光指数: EI 400（基础 ISO 100，RAW 欠曝 +2.00 EV，预览增益 4.000×）`, or `曝光指数: 未记录` when absent. Library users can call `read_header_exposure_index(Path::new("input.ZRV"))` to read only the file header.

## Library API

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

## Tests and compatibility

Run `cargo test` in this directory. Supported Z62 v13 geometry and frame rates match the Python reference converter. Camera-file compatibility and DNG rendering still require verification with actual recordings and RAW-capable applications.
