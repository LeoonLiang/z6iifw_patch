[中文](framing-guide.md) | **English** | [Home](../README.en.md)

# Framing guides

This feature draws composition guide lines on the Nikon Z 6II C 1.70 rear LCD live view in both photo and movie modes. It has been tested on camera.

## Enable and switch

1. Install the [full module](../README.en.md#step-3-install-the-full-module). If the same loader is already installed, only update `Z62APP.BIN` in the card root.
2. Open **MENU → Setup menu → Framing guide**.
3. Select `Off`, `1:1`, `4:3`, `2:1`, `2.35:1`, or `3:1` in the submenu and press **OK**.
4. Return to live view to see the guides.

The selected aspect ratio is saved and restored after restart. Select `Off` to hide the guides.

## Guide layout

- **2.35:1, 2:1, 3:1**: two horizontal lines mark the top and bottom crop boundaries.
- **4:3, 1:1**: two vertical lines mark the left and right crop boundaries.
- The lines are light gray and 2 pixels thick. Changing the aspect ratio clears the old lines and redraws the new ones immediately.
- Photo mode fills the 720×480 (3:2) rear LCD. Normal movie mode shows a centered 16:9 image with black bars above and below, while OpenGate movie mode uses the full 3:2 display. The guides are based on the active image area for each mode and do not treat normal-movie letterbox bars as part of the frame.
- The guides are drawn only on the rear LCD preview. They **do not crop photos, MOV/MP4, or ZRV RAW files and do not change recorded dimensions or metadata**.

## Scope and troubleshooting

- Works on the rear LCD live view in photo and movie modes. The guides are hidden in menus, playback, and the EVF.
- Leaving live view or setting `Framing guide` to `Off` clears the drawn lines.
- The guides are visible in movie standby and while recording. During RAW video recording they remain a preview-only overlay and are not written into the ZRV file.
- The guides can be used together with the [live luminance waveform](waveform.en.md); the waveform still occupies the native histogram page.
- If no guides appear, confirm that you are in rear LCD live view, have closed the menu, `Framing guide` is not `Off`, and the display is not routed to the EVF.

For custom builds, enable `--waveform` and keep the default configuration menu; no extra build option is required. See the [build guide](building.md) (Chinese).
