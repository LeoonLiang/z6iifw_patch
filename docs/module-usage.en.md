[中文](module-usage.md) | **English**

# Module usage guide

This guide covers the `release/Z62APP.BIN` bundle: load status indication, portrait UI, normal-movie duration limit removal, MOV/MP4 orientation metadata, and ZRV v13 RAW video. It targets the Nikon Z 6II running C 1.70 only.

Native firmware modifications can cause freezes, startup failure, or data loss. Back up your memory card, charge the battery, and keep a copy of the original C 1.70 firmware for recovery.

## Installation and verification

1. Install the SD module loader using the [README instructions](../README.en.md#installation).
2. Copy `release/Z62APP.BIN` to the card root, keeping its filename. Do not copy the `.json` manifest to the camera.
3. Wait for card activity to finish, then turn the camera off and on.
4. With the camera in landscape orientation, check the native Setup menu for `hacked by imjiong` and `Module config: ready`. These indicate that the configuration service is attached, not that every feature has been verified.
5. Test with nonessential footage and inspect the resulting photos and videos on a computer.

Before replacing or disabling a module, wait for card access to finish and shut down. Removing `Z62APP.BIN` and restarting disables extensions; reinstalling Nikon's stock Z6II C 1.70 update removes the loader.

## Load status indicator

In builds without portrait UI, the default configuration service adds load status and `Module config: ready` to the native Setup menu. Portrait builds use the same shared configuration backend without creating a second menu-publishing task, so the status rows do not appear in the portrait menu interface.

This indicator confirms that the configuration service loaded. It is not a recording indicator, card health check, or full diagnostic of other plugins.

## Portrait UI

Turn the camera to portrait orientation to rotate rear-screen shooting information and supported menus, with corresponding mapping of supported touch regions. The scene image itself does not rotate. The main MENU, playback, and unsupported overlays retain their native layouts. The i menu supports a 4×3 layout and some secondary settings pages.

Test both portrait orientations and return to landscape. Check shooting information, direction keys, touch selection, exposure adjustments, and the i menu. An unrotated page or overlay does not imply a change in camera state; exit it and check basic shooting controls first.

## Recording duration limit removal

When normal recording starts, the module updates the recording task and display with a time estimate based on the selected card's capacity, removing the native 29-minute-59-second limit. The display is capped at `999 min 59 sec`, while the task retains the underlying capacity value.

If the module also includes `--raw12-video` and RAW video is enabled in the camera menu, the estimate uses the compressed 12-bit RAW rate: with `Suppress MOV=On` it counts ZRV data (including frame alignment and PCM audio); with `Suppress MOV=Off` the native MOV/MP4 rate is added. The compressed rate is estimated at about 58% of uncompressed 12-bit data for the target resolution and varies with the scene.

Storage space, file-count, battery, and thermal limits still apply. Special paths such as 100/120p are outside scope. Displayed time is a capacity estimate, not a guarantee of write speed, recording duration, or thermal behavior. Start with short clips to check recording, stopping, splitting, and playback, then increase test duration.

## Video orientation metadata

Normal internal MOV/MP4 recording samples and latches camera orientation when a new file opens, writing it to the video track display matrix. Rotating during a recording does not change the current file's orientation. Native file splitting samples orientation again for the next file. Pixels are not rotated or re-encoded.

Record short landscape and portrait MOV/MP4 clips and inspect their orientation using a player or media analysis tool. Playback depends on support for track orientation metadata; unsupported players may display landscape. Check split files individually.

## RAW video

RAW video uses a `--raw12-video` build and stores continuous RAW frames in ZRV v13. Select 12-bit in the camera menu and use the MXIC write-window build that has been validated for 1080p60 (see the steps below); the current `release/Z62APP.BIN` does not yet include this 1080p60-validated build. When recording-duration extension (`--movie`) is also enabled, the remaining-time estimate uses the compressed 12-bit RAW rate and adds the native MOV rate according to `Suppress MOV`; without `--movie` the remaining time is not adjusted for RAW. Compression varies with the scene, so make a short test and inspect the files before important use.

### Current verification status

- **1080p60 12-bit: validated and usable.** With a CFexpress A card and `Suppress MOV=On`, the direct-write build with the MXIC write window recorded about 27 seconds: 1600 valid frames out of 1629 records (about 98.2%, 58.9 fps), with a median single-frame write time of about 3.6 ms; two ~5-second clips reached about 59.2 and 59.3 fps. The remaining ~1–2% missing frames come from capture/DMA/NEF-encode timing jitter; write-slot-full blocking was zero.
- **Simultaneous MOV/MP4 recording: not tested.** The 1080p60 results above were obtained with native MOV/MP4 file writing disabled (`Suppress MOV=On`). RAW plus MOV/MP4 simultaneous recording with `Suppress MOV=Off` has not been validated for functionality, shared bus bandwidth, or stability.
- **4K RAW: not tested and currently unavailable.** A 4K30 attempt fails during startup memory allocation (writes `RVSxxx.BIN`, reason `0x3002`) and produces no 4K ZRV. The current 4-slot buffers and available memory pools cannot fit 4K source frames.
- **10-bit: not recommended.** 10-bit has known performance problems; an experimental fast bit-conversion build caused preview to drop to about 20 fps, froze the countdown, and made buttons unresponsive after recording started. Use 12-bit.
- Earlier results showing 1080p24 / 1080p30 on SD cards remain recorded, but they do not represent the current 1080p60 CFexpress result.

### 1080p60 recording steps

1. Use the verified MXIC write-window build: `artifacts/raw12-1080p60-mxic-window-v4-trace/Z62APP.BIN` (SHA-256 `eb50c411e2b6874150d4199bd7d0d14d221ef834bfacca529389301ae8f425f1`), or build it with:

   ```sh
   python3 z62_extensions/tools/build.py --raw12-video \
     --raw12-video-source-trace --raw12-video-queue-trace \
     --raw12-video-direct-write --raw12-video-mxic-test \
     --raw12-video-mxic-window --raw12-card-priority 10 --raw12-card-core 2 \
     --output artifacts/raw12-1080p60-mxic-window-v4-trace/Z62APP.BIN --force
   ```

2. In the module menu confirm `RAW video = 12-bit`, `ZRV card = A (CFB)`, and `Suppress MOV = On`.
3. Enter 1080p60 movie mode and press record; the ZRV is written to the CFexpress card root when stopped. Do not attempt 4K RAW recording.
4. Convert or inspect with the converter below or `tools/zrv_to_dng.py`; start with a short clip and check the file and dropped-frame statistics.

### ZRV files and bit depth

ZRV v13 is a continuous RAW container, not DNG or a directly playable video. It retains frame records, timing/write diagnostics, and optional audio and white-balance metadata. The camera menu offers OFF, 12-bit, and 10-bit. In 10-bit mode, captured 12-bit samples are shifted right by two bits before passing through Nikon's native 12-bit lossless NEF compressor; this is not native 10-bit sensor readout. The effective-depth header field tells converters which range to use.

### Convert with the Rust `zrv_converter`

`zrv_converter/` provides a shared library, the `zrv-converter` CLI, and the `zrv-converter-gui` egui interface, without a Python dependency. It decodes ZRV v13 to uncompressed Bayer DNG sequences, supports 12-bit/10-bit data, per-frame white balance, WAV export, and dropped-frame compensation. It does not create MOV/MP4, demosaic images, or apply automatic white-balance correction.

#### Get and launch the converter

Choose a converter archive from the project's GitHub Release assets for Windows x86_64, macOS Intel x86_64, or macOS Apple Silicon arm64. Archives include CLI, GUI, documentation, and a color profile. On Windows run `zrv-converter-gui.exe`; on macOS run `./zrv-converter-gui` from the extracted directory. Packages are currently unsigned and not notarized.

Alternatively, build from the repository root:

```sh
cd zrv_converter
cargo build --release --features gui --bins
./target/release/zrv-converter-gui
```

Both programs are placed in `zrv_converter/target/release/`, with `.exe` suffixes on Windows. See the [converter README](../zrv_converter/README.en.md) for build and release details.

#### Graphical interface

1. Select the input ZRV.
2. Choose a DNG filename prefix, such as `frames.dng` inside a new output directory. Actual files will be named `frames-0001.dng`, etc.
3. Select an output path under “音频 WAV” to export audio. Leaving it unset disables audio export.
4. Under “丢帧处理”, choose the default “复制上一帧” (duplicate previous) or “跳过” (skip). Set an optional color profile, frame limit, and overwrite permission as needed.
5. Click “开始转换” (start conversion). On completion, review missing-frame counts and percentages, inserted and skipped frames, and repeated source payloads before importing the DNG sequence into RAW-capable software.

To inspect a clip without converting, select the input and click “仅分析丢帧 / 重复帧”; no output path is required. The CLI equivalent is `./zrv-converter /path/to/Z62V000.ZRV --probe`. Reports distinguish the whole clip from the converted timeline prefix, ending at the last output ordinal when the frame limit is reached. Repeated data is reported separately from confirmed missing frames. See [analysis fields](../zrv_converter/README.en.md#missing-and-repeated-frame-analysis).

The current GUI labels are Chinese.

#### Command line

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

### Convert with `zrv_to_dng.py`

`tools/zrv_to_dng.py` parses and decodes ZRV v13 into uncompressed DNGs, each containing a Bayer RAW image. It does not encode MOV, denoise, demosaic, render colors, or apply automatic white-balance correction. Continue processing in RAW/DNG-capable software.

Run the Python reference implementation from the repository root:

```sh
python3 tools/zrv_to_dng.py /path/to/Z62V000.ZRV --output /path/to/frames.dng
```

Outputs are named `frames-0001.dng`, `frames-0002.dng`, etc. The output argument specifies a filename prefix. Create a separate directory with sufficient space and avoid name conflicts. `--limit N` converts only the first N valid frames for sampling; `--force` allows overwriting existing DNGs.

The converter reads `tools/z62_liveview_color_profile.json` by default and reports the input hash, frame ordinals, depth, profile, and output hashes. `--color-profile PATH` selects another compatible profile, while `--black-level N` overrides black level in output code values. 10-bit output uses `WhiteLevel=1023` and scales the default 12-bit black level to that depth; 12-bit uses its corresponding range. With no ZRV white-balance record, profile defaults apply. Initial and per-frame white-balance records map to each DNG's `AsShotNeutral`. These are RAW metadata; final color still depends on the decoder and profile.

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

### WAV example

```sh
python3 tools/zrv_to_dng.py /path/to/Z62V000.ZRV \
  --output /tmp/zrv-frames.dng \
  --wav /tmp/Z62V000.wav
```

### RST diagnostics

If recording also produced an RST trace, analyze it alone or with its ZRV:

```sh
python3 tools/analyze_zrv_source.py /path/to/Z62V000.RST
python3 tools/analyze_zrv_source.py /path/to/Z62V000.ZRV /path/to/Z62V000.RST
```

RST diagnoses acquisition and writing; it is not conversion input, and normal ZRV-to-DNG conversion does not require it. Write benchmarks and recording queue traces generate diagnostic data. Read the relevant build and on-camera test instructions before enabling them.
