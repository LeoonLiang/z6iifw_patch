[中文](README.md) | **English**

# Z6II Firmware Patch

![enbyware](https://pride-badges.pony.workers.dev/static/v1?label=enbyware&labelColor=%23555&stripeWidth=8&stripeColors=FCF434%2CFFFFFF%2C9C59D1%2C2C2C2C)

A native SD module loader and extension module for the **Nikon Z 6II running C firmware 1.70**. This project is not affiliated with Nikon. It supports only this camera and firmware version.

## Purpose

Install the SD module loader through a one-time firmware update. After that, update extensions by replacing `Z62APP.BIN` in the memory card root, without reflashing the entire firmware. The loader validates modules, performs relocation and cache synchronization, and tries `B:\Z62APP.BIN` followed by `A:\Z62APP.BIN`.

Modifying firmware and running native modules can cause freezes, data loss, or failure to start. Back up your files and charge the battery before installation.

`--raw12-video-hplus-table` is a dangerous, unverified experimental option. At recording startup, it invokes a candidate native H+ index-1 mode-table loader, which may affect the imaging pipeline, freeze the camera, or cause a restart. It is intended only for brief developer tests on an empty card with the risks understood. Power-cycle after a failure; do not use it for everyday shooting.

## Stable features

| Feature | Behavior | Instructions |
| --- | --- | --- |
| Load status indicator | Shows module load status in the native Setup menu | [Module guide](docs/module-usage.en.md#load-status-indicator) |
| Portrait UI | Rotates LCD shooting information, touch regions, and supported menus | [Module guide](docs/module-usage.en.md#portrait-ui) |
| Recording duration limit removal | Calculates normal-movie recording time from card capacity | [Module guide](docs/module-usage.en.md#recording-duration-limit-removal) |
| Video orientation metadata | Records camera orientation at file creation in MOV/MP4 track metadata | [Module guide](docs/module-usage.en.md#video-orientation-metadata) |
| 12-bit RAW video | Records continuous RAW to ZRV v13; 12-bit 1080p60 is validated for both ZRV-only and simultaneous MOV recording (4K untested) | [RAW video guide](docs/module-usage.en.md#raw-video) |
| OpenGate video | OpenGate 24p/25p/30p/50p/60p video modes with 3:2 full-frame preview and 2016×1344 MOV recording; 24p-60p recording, 3:2 framing guides, and hiding the native 16:9 guide frame are validated | [Module guide](docs/module-usage.en.md) |
| Live luminance waveform | Check brightness across the frame on the rear LCD in photo and movie modes | [Waveform guide](docs/waveform.en.md) |
| Framing guides | Composition guide lines for 1:1, 4:3, 2:1, 2.35:1, and 3:1 on the rear LCD in photo and movie live view | [Framing guide](docs/framing-guide.en.md) |
| Exposure index (EI) | RAW-video-only ARRI-style rated EI: ISO 100 group EI 100–400, ISO 800 group EI 800–3200, 1/3-stop steps; preview gain, persistent EI indicator, and ZRV `ZEI1` metadata (DNG `BaselineExposure`) | [EI mode guide](docs/exposure-index.en.md) |

The full module includes all features listed above. See the [module guide](docs/module-usage.en.md) for installation and setup. RAW video uses 12-bit; see the [RAW video section](docs/module-usage.en.md#raw-video) for conversion.

### Live luminance waveform

Select **Setup menu → Histogram display → WAVE**, return to live view, and press **DISP** until you reach the histogram page. Horizontal position follows the image from left to right. Brighter areas appear higher on the plot. Select `HIST` to restore the Nikon histogram. The Setup root row shows the current value as `WAVE` or `HIST`. See the [waveform guide](docs/waveform.en.md) for examples.

### Framing guides

Select **Setup menu → Framing guide → 1:1 / 4:3 / 2:1 / 2.35:1 / 3:1**, then return to rear LCD live view to show the guides; select `Off` to hide them. Tested on camera. Photo mode uses the full 3:2 display, normal movie mode uses the centered 16:9 image area, and OpenGate movie mode uses the full 3:2 display. The guides are preview-only and do not crop photos or video files. See the [framing guide](docs/framing-guide.en.md) for details.

### Exposure index (EI)

Active only while recording RAW video. Set the movie ISO to 100 or 800, then select an EI value in **Setup menu → Exposure index**: ISO 100 provides EI 100–400 and ISO 800 provides EI 800–3200 (1/3-stop steps). Choosing EI above the base ISO intentionally underexposes the RAW while brightening the preview by the same offset, preserving highlight headroom. A persistent `EI xxx` indicator appears at the top left of the movie shooting screen, with a yellow exclamation badge when the ISO is not 100/800. ZRV files carry `ZEI1` metadata, and DNG conversion writes `BaselineExposure`. See the [EI mode guide](docs/exposure-index.en.md).

### Load status indicator

- In builds without portrait UI, the default configuration service adds `hacked by imjiong` and `Module config: ready` to the native Setup menu to indicate that the service loaded.
- Portrait builds reuse the shared configuration storage and API without starting a second root-menu publishing task, avoiding competition with the portrait menu.
- Build with `--no-loaded-indicator` to hide the indicator or `--no-module-config` to disable the service menu entry. The shared configuration API is the module SDK's default configuration backend.

### Portrait UI

- Rotates rear-screen shooting information and supported menus according to camera orientation.
- Maps shooting touch regions and supports a 4×3 i menu and some secondary settings pages.
- The scene image retains its original orientation. The main MENU, playback, and unsupported overlays retain their native layout.

### Recording duration limit removal

- Normal-movie duration state uses card-capacity estimates instead of the native 29-minute-59-second limit.
- The display is capped at `999 min 59 sec`; the recording task retains the actual capacity value.
- Storage space, file-count, battery, and overheating limits remain effective. Special paths such as 100/120p are outside this feature's scope.

### Video orientation metadata

- Normal internal MOV/MP4 recording latches camera orientation when opening a file and writes it to the video track display matrix.
- Rotating the camera during recording does not change the current file's orientation. Orientation is sampled again when native file splitting opens the next file.
- Pixels are neither re-encoded nor rotated. Playback software must support track orientation metadata.

### 12-bit RAW video

- Continuous RAW video is stored as 12-bit data in ZRV v13; the menu provides `Off` / `12-bit`, `ZRV card`, and `Suppress MOV`.
- **12-bit 1080p60 is validated:** with a CFexpress A card and the direct-write build with the MXIC write window, both ZRV-only (`Suppress MOV=On`) and simultaneous MOV recording (`Suppress MOV=Off`) work. The mixed test recorded about 113 seconds: `DSC_1086.MOV` is 1920×1080 at 60000/1001, 6774 frames, 113.013 s, and decodes cleanly; ZRV contains 6662 records with 6661 valid frames and only one missing-frame placeholder. The ZRV file sequence is now persisted in `Z62MOD.CFG`, so later recordings start directly from the next free index. Only the first run after installation (or when the saved index is missing) scans existing ZRV files once, which is slower when more files exist (about 2.6 s with 8 existing files); later starts take about 10–30 ms. See the [RAW video guide](docs/module-usage.en.md#raw-video) for the build command and steps.
- **4K RAW has not been tested and is currently unavailable:** a 4K30 attempt fails during startup memory allocation (`RVSxxx.BIN`, reason `0x3002`) and produces no 4K ZRV.
- When both recording-duration extension and RAW video are enabled, the estimate uses the compressed 12-bit RAW rate: `Suppress MOV=On` counts ZRV data only; with suppression off the native MOV/MP4 rate is added. The compressed rate is estimated at about 58% of uncompressed 12-bit data for the target resolution and is still not a guarantee of write speed or actual compression.
- Earlier 1080p24 and 1080p30 SD-card tests remain recorded, but higher modes and other card types still require validation and may vary by card, scene, and settings.
- RAW video is separate from normal MOV/MP4 recording. Make a short test recording and verify readability and card speed before important use.

## Installation

### Requirements

1. A Nikon Z 6II running **C 1.70**.
2. Nikon's original `Z6_2_0170.bin` update package; stock firmware is not distributed with this project.
3. A backed-up memory card and Python 3 on your computer. The generator uses only the Python standard library: **no K8, `key.json`, NumPy, or compiler is required**.

### Step 1: Generate loader firmware

Run from the repository root:

```sh
python3 tools/build_loader_firmware.py /path/to/Z6_2_0170.bin \
  --output release/Z6_2_0170_loader.bin
```

Replace the input path with the actual stock file. The script checks its hash, applies the embedded binary loader patch, and verifies module CRCs, package CRC, signature, and decrypted readback. Output is written only after all checks pass.

The expected SHA-256 for the current loader output is:

```text
aa5e2e8599f9126e92476c64e7de7c966d662d101e7d9ab19a358d1bb19ceacf
```

On macOS, check with `shasum -a 256 release/Z6_2_0170_loader.bin`; on Linux use `sha256sum`. If output already exists, add `--force` after confirming it may be replaced. The script will not overwrite the stock input firmware.

### Step 2: Install the loader

1. Copy `Z6_2_0170_loader.bin` to the memory card root.
2. Disconnect USB, then select Setup menu → Firmware version → Update on the camera and confirm.
3. Delete the loader update package from the card after installation.

Skip this step if the same loader is already installed.

### Step 3: Install the full module

1. Delete the existing `Z62APP.BIN` from the card root rather than relying on overwrite-in-place.
2. Copy the latest `release/Z62APP.BIN` to the card root without renaming it.
3. Wait for card activity to finish, then turn the camera off and back on.
4. Check landscape, both portrait orientations, menus, shooting parameter adjustments, normal recording, and playback.

`release/Z62APP.BIN.json` is a computer-side manifest for checking build information and enabled features. Do not copy it to the camera.

### Disable or restore

- **Disable extensions:** delete `Z62APP.BIN` from the card root, shut down completely, and restart.
- **Remove the loader:** install Nikon's original Z6II C 1.70 firmware package.
- **Module failure:** turn the camera off, remove the card, and restart. Do not remove a card while it is being accessed.
## Changelog

### 2026-12-22

- Added the Exposure Index (EI) mode description to the README feature list and the standalone guide `docs/exposure-index.en.md`.
- Removed the pixel-shift shooting feature, its Setup menu entry, documentation, and PC tools due to stability issues; OpenGate runtime hooks now stay quiet in photo mode.
- Updated `release/Z62APP.BIN` to the current full-feature build with 1080p60 12-bit RAW (MXIC write window + direct write), OpenGate, waveform/framing guides, EI, and all other released features.
- OpenGate movie mode now uses the 3:2 full-frame geometry for framing guides, while normal movie mode keeps the centered 16:9 area; validated on camera in OpenGate.
- Fixed cold-boot Setup menu root-row values disagreeing with submenu selections; `Histogram display` now shows the current `HIST` / `WAVE` mode directly in the root row.
- OpenGate 24p-50p recording is validated in addition to 60p; 3:2 preview, hiding the native 16:9 guide frame, and 3:2 framing guides work correctly.
- Fixed the page-restore timing when switching from OpenGate to 4K through the i menu; removed the abandoned i-menu OpenGate option experiment.
- Removed the 10-bit RAW menu and documentation; RAW capture is fixed at 12-bit.
- `zrv_converter` / `tools/zrv_to_dng.py`: removed invalid tags 50830/50831, added `DefaultScale`, `DefaultCropOrigin`, `DefaultCropSize`, and `FrameRate`.
- 12-bit RAW 1080p60 simultaneous ZRV + MOV recording is validated on camera: about 113 seconds of mixed recording with a 6774-frame MOV that decodes cleanly and 6661 valid ZRV frames with only one missing-frame placeholder. Fixed mixed-mode ZRV file-service writes starving the native MOV writer and the delayed Suppress MOV state refresh race.
