[中文](README.md) | **English**

# z6ii-cinematic

![enbyware](https://pride-badges.pony.workers.dev/static/v1?label=enbyware&labelColor=%23555&stripeWidth=8&stripeColors=FCF434%2CFFFFFF%2C9C59D1%2C2C2C2C)

A native SD module loader and extension module for the **Nikon Z 6II running C firmware 1.70**. This project is not affiliated with Nikon. It supports only this camera and firmware version; do not use it on other cameras or firmware.

**Modifying firmware and running native modules can cause freezes, data loss, or failure to start. Back up your photos and memory card, and ensure the camera battery is charged before installation.**

## Feature list

| Feature | Module contents | Guide |
| --- | --- | --- |
| Portrait UI | Rotates LCD shooting information, touch regions, and supported menus | [Portrait UI guide](docs/portrait-ui.md#english) |
| Recording duration limit removal | Calculates available normal-movie recording time from memory card capacity | [Recording duration guide](docs/recording-duration.md#english) |
| Video orientation metadata | Writes camera orientation at file creation into MOV/MP4 track metadata | [Video orientation guide](docs/video-orientation.md#english) |
| 12-bit RAW video | Records continuous RAW to ZRV v13; 12-bit 1080p60 is validated, both ZRV-only and simultaneous MOV recording work (4K untested) | [RAW video guide](docs/raw-video.md#english) |
| OpenGate video | OpenGate 24p/25p/30p/50p/60p video modes with 3:2 full-frame preview and 2016×1344 MOV recording; 24p-60p recording, 3:2 framing guides, and hiding the native 16:9 guide frame are validated | [OpenGate guide](docs/opengate.md#english) |
| Live luminance waveform | View brightness distribution across the frame on the rear LCD in photo and movie modes | [Waveform guide](docs/waveform.md#english) |
| Exposure index (EI) | RAW-video-only ARRI-style rated EI: ISO 100 group EI 100–400, ISO 800 group EI 800–3200, 1/3-stop steps; preview gain, persistent EI indicator, and ZRV `ZEI1` metadata (DNG writes BaselineExposure) | [EI mode guide](docs/exposure-index.md#english) |
| Framing guides | Composition guide lines for 1:1, 4:3, 2:1, 2.35:1, and 3:1 on the rear LCD live view in photo and movie modes | [Framing guide](docs/framing-guide.md#english) |
| Battery percent | Shows battery percentage beside the rear-LCD battery icon, following native battery layer visibility; toggle under **Setup menu → Battery percent** | [Battery percent guide](docs/battery-percent.md#english) |
| Framing grid | Rewrites the native framing-grid page into a style selector (Off/4x4/3x3/Golden ratio, optional 2×2) and overlays grid lines on live view; ported from z6iifw_patch, verified on camera (2026-12-22) | [Framing grid guide](docs/grid-guide.md#english) |

## Installation tutorial

### Requirements

1. A Nikon Z 6II running **C 1.70**.
2. Nikon's original `Z6_2_0170.bin` update package; this project does not include stock firmware.
3. A backed-up memory card, and Python 3 on a computer.

### Step 1: Generate the SD module loader firmware

Run from the repository root:

```sh
python3 tools/build_loader_firmware.py /path/to/Z6_2_0170.bin \
  --output release/Z6_2_0170_loader.bin
```

Replace `/path/to/Z6_2_0170.bin` with the actual path to the stock file. The script checks the stock package hash, applies the built-in binary loader patch, and verifies the module CRC, package CRC, signature, and decrypted readback. It writes the output file only after all checks pass.

The expected SHA-256 of the generated file for the current version is:

```text
aa5e2e8599f9126e92476c64e7de7c966d662d101e7d9ab19a358d1bb19ceacf
```

On macOS run `shasum -a 256 release/Z6_2_0170_loader.bin`; on Linux use `sha256sum`. If the output file already exists, confirm it may be replaced and add `--force`; the script never overwrites the stock input firmware.

### Step 2: Install the loader

1. Copy the generated `Z6_2_0170_loader.bin` to the memory card root.
2. Disconnect USB, select Setup menu → Firmware version → Update firmware in the camera, and confirm the update.
3. Delete the loader update package from the card after the update completes.

If the same loader is already installed, this step is not needed.

### Step 3: Install the full-feature module

1. Delete any existing `Z62APP.BIN` from the memory card root; do not rely on overwriting it directly.
2. Copy the latest `release/Z62APP.BIN` to the memory card root without changing the filename.
3. Wait until memory card access finishes, turn the camera off, and turn it back on.

### Disable or restore

- **Disable extension features**: delete `Z62APP.BIN` from the memory card root, shut down completely, and start the camera again.
- **Remove the loader**: reinstall Nikon's original Z6II C 1.70 firmware package.
- **Module failure**: turn the camera off, remove the memory card, and start the camera again; do not remove the card while the camera is accessing it.

## Special thanks

+ [qemu-expeed](https://github.com/abaeyens/qemu-expeed)
+ [z7ii-extensions](https://github.com/JKWTCN/z7ii-extensions)
+ @Cookie-co0

## Star History

[![Star History Chart](https://api.star-history.com/svg?repos=xioi/z6ii-cinematic&type=Date)](https://star-history.com/#xioi/z6ii-cinematic&Date)
