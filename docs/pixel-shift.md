# 像素位移拍摄（Z 6II，4 / 16 张）

## 中文

当前实现 4 张整像素位移和 16 张半像素位移拍摄、相机端自动写入 NX Studio 像素位移元数据，以及电脑端 4 张合成。不机内合成。4 张和 16 张相机端流程、自动关闭菜单、自动打标以及 NX Studio 合成均已在真机验证，带标签的 NEF 可直接由 NX Studio 识别并完成像素位移合成。

### 相机端

使用 `--pixel-shift` 构建 `Z62APP.BIN`，放到存储卡根目录。照片模式进入实时取景后，在设定菜单找到 `Pixel shift shooting`：

- 菜单采用三级结构：
  - `Shots: 4/16`：进入张数子页选择 `4 shots` / `16 shots`，选择后返回根页并更新显示。
  - `Format: Camera/Uncompressed/Lossless`：进入格式子页选择 `Camera setting` / `Uncompressed` / `Lossless`；`Camera setting` 直接使用相机当前 RAW 位数与压缩设置，`Uncompressed`/`Lossless` 在拍摄期间临时设为 14-bit 未压缩 / 14-bit 无损压缩并在结束后恢复。
  - `Shoot`：按当前选择的张数和格式开始拍摄，自动关闭菜单回到实时取景，约 2 秒倒计时后开始。
  - `Off`：取消已准备或正在进行的任务（正在曝光/写卡时会在下一张前停止并恢复状态）。
- 在子页按左键/返回会回到根页，在根页按左键/返回会退出到设定菜单。设置保存在模块配置中（默认 4 shots / Camera setting）。
- 拍摄时仍会临时设置静音拍摄、单张释放、关闭自拍，并临时开启机身防抖（如需要）；如果选择 `Camera setting`，建议相机当前设为 14-bit 未压缩或 14-bit 无损压缩（12-bit 无损压缩打标已放宽但 NX Studio 合并兼容性未验证，有损压缩格式不支持像素位移打标）。

开始拍摄时保留相机当前的 RAW 位数/压缩选项，仅临时设置静音拍摄、单张释放，必要时临时开启机身防抖；4 张使用按真机测量标定的 D7 角点 `(0,0)/(25,0)/(25,24)/(0,24)`，结束后回中、恢复 D2/VR 上下文并恢复原属性。D7 步长按真机测量标定为约 X=0.99 px、Y=1.00 px；残差由电脑端合并工具继续做亚像素配准。

16 张使用与 Z7II 相同的 4×4 半像素网格顺序：实际拍摄顺序和写入 NEF 的帧号都按列优先 `{0,12,15,3,4,8,11,7,1,13,14,2,5,9,10,6}` 对应，D7 目标为粗位移 `(0,25)×(0,24)` 加半像素相位；默认半格 D7 为 X=13、Y=12。真机 `DSC_0907–0922` 实测并去除逐帧漂移后，D7 X=25 约 0.997 px、Y=24 约 0.976 px，半格 X=13 约 0.518 px、Y=12 约 0.488 px；网格拟合残差约 0.02 px。16 张的 NEF MakerNote 使用同样的 `0x51/0x56/0x5e` 标签，分组和帧号按 Z7II 的列顺序 `{0,12,15,3,4,8,11,7,1,13,14,2,5,9,10,6}+1` 写入（`frame 1/16`–`16/16`），供 NX Studio 等软件识别；拍摄时每张的 D7 位移目标也使用同一列顺序索引。此前版本误用行优先拍摄、列顺序打标，导致 NX Studio 合成时 16 张中有 12 张的位移位置与帧号不一致，出现彩色条纹/摩尔纹，已修正但需重新拍摄 16 张验证。真机 16 张系列已被 NX Studio 识别并合成。拍摄完成后，模块通过目录查询找到本次新增的 NEF，在 MakerNote 追加 Nikon `0x51/0x56/0x5e` 标签，因此复制出的原片可以直接在尼康工坊（NX Studio）中识别为像素位移系列。请固定相机和使用静止、有纹理的目标；当前构建在每张拍摄回调后等待 Z6II 拍摄空闲字段、BodyVR 捕获挂起字段和总线空闲，同时等待卡上出现新的完整 NEF（文件长度稳定且不小于 1 MiB），随后立即拍下一张（100 ms 轮询，最多约 30 秒，可取消）。根据真机日志单张等待约 0.7 s（旧版固定 3 s），4/16 张流程已采用该逻辑；新的单张间隔和序列漂移请以实测为准。

### 电脑端

从卡上复制四张 NEF 后，如果相机端已经自动打标，可直接合并；之前未打标的原片仍可用 `tag` 补写：

```sh
python3 tools/pixel_shift_merge.py merge DSC_xxxx.NEF ... --output merged.dng
# 旧原片需要先补标签时：
python3 tools/pixel_shift_merge.py tag DSC_xxxx.NEF ... --output-dir tagged/
python3 tools/pixel_shift_merge.py merge tagged/*.NEF --output merged.dng
```

`merge` 输出 `6048×4024` 16-bit 线性 RGB DNG；四张整像素位移用于每个像素重建 RGB，不增加像素数量。电脑端 `tag`/`info` 已支持无损压缩 NEF（保留原 MakerNote 格式 3），但 `merge` 仍只支持 14-bit 未压缩 packed NEF；压缩 NEF 和 16 张半像素合并请使用 NX Studio。

**NX Studio 合并无损压缩原片的已知问题：** NX Studio 合并无损压缩 NEF 组时，会把原片的 MakerNote 压缩标记 `0x93=3`（Lossless）带到输出的 NEFX，但合并结果实际是 14-bit packed RGB（`0x51` 格式 10）。这种 NEFX 在 Finder 中可预览、NX Studio 也能完成合并，但 NX Studio 再次加载/显影时会报“加载图像失败”。可用修复脚本生成 `_NX_compatible` 副本（只把 MakerNote `0x93` 从 3 改为 10）：

```sh
python3 tools/repair_nefx.py /path/to/DSC_xxxx_merged.NEFX
```

## English

The current version implements four full-pixel-shift captures, sixteen half-pixel-shift captures with automatic on-camera NX Studio pixel-shift metadata, and PC-side merging for four-shot series, without in-camera merging. The four-shot and sixteen-shot camera-side flows, automatic menu closing, automatic tagging and NX Studio merging have been camera-verified; NX Studio recognizes the tagged NEFs directly and completes the pixel-shift merge.

### Camera side

Build `Z62APP.BIN` with `--pixel-shift` and copy it to the card root. In photo live view, open `Pixel shift shooting` in the setup menu:

- The pixel-shift page uses a three-level menu:
  - `Shots: 4/16`: opens a child page with `4 shots` / `16 shots`; choosing returns to the root page and updates the value.
  - `Format: Camera/Uncompressed/Lossless`: opens a child page with `Camera setting` / `Uncompressed` / `Lossless`; `Camera setting` keeps the camera's current RAW bit depth and compression, while the other two temporarily select 14-bit uncompressed / lossless compressed and restore afterward.
  - `Shoot`: arms the selected count and format, closes the menu to live view, and starts after a two-second countdown.
  - `Off`: cancels an armed or running sequence; a running exposure is stopped before the next shot and state is restored.
- Left/back in a child page returns to the root page; left/back in the root page exits to the setup menu. Settings are stored in the module configuration (defaults: 4 shots, Camera setting).
- The module temporarily sets silent photography, single release and self-timer off, and enables VR if needed. With `Camera setting`, 14-bit uncompressed or 14-bit lossless compressed RAW is recommended (12-bit lossless tagging is accepted but NX Studio merge compatibility is unverified; lossy compressed formats are not supported by pixel-shift tagging).

The sequence keeps the camera's current RAW bit depth and compression, temporarily selects silent photography and single-frame release, enables VR if needed, uses measured D7 corners `(0,0)/(25,0)/(25,24)/(0,24)` for four shots, then recenters and restores D2, VR context and all original settings. The calibrated D7 steps are about X=0.99 px and Y=1.00 px; residual subpixel offsets are still corrected by the PC merge tool.

Sixteen shots use the same 4×4 half-pixel grid order as the Z7II: both the actual capture order and the NEF frame tags follow the column order `{0,12,15,3,4,8,11,7,1,13,14,2,5,9,10,6}`, with coarse D7 offsets `(0,25)×(0,24)` and half-pixel phases. The defaults are half-step D7 X=13, Y=12. The previous build captured row-major but tagged column-order frames, so 12 of 16 frames had mismatched shift positions in NX Studio and could produce colored stripes/moire; fixed here and requires a new 16-shot series for verification. In the camera test `DSC_0907–0922`, after removing per-frame drift, D7 X=25 gave about 0.997 px and Y=24 about 0.976 px; half-steps X=13 and Y=12 gave about 0.518 px and 0.488 px, with grid-fit residuals around 0.02 px. Their NEF MakerNotes use the same `0x51/0x56/0x5e` tags, with group and frame numbers following the Z7II column order `{0,12,15,3,4,8,11,7,1,13,14,2,5,9,10,6}+1` (`frame 1/16`–`16/16`); the sixteen-shot series was recognized and merged normally by NX Studio. After capture, the module finds the new NEFs through the catalog API and appends Nikon MakerNote tags `0x51/0x56/0x5e`. In the current build, after each capture callback the module waits for the Z6II capture-idle fields, BodyVR capture-pending field and bus-idle state, and for a new complete NEF to appear on the card (stable file length of at least 1 MiB), then starts the next shot immediately (100 ms polling, about 30 s maximum, cancellable). The camera log showed about 0.7 s wait per shot versus the old fixed 3 s; measure the new per-shot interval and sequence drift on camera. In the earlier test series, sequence drift was about +0.021 px/frame in X and −0.027 px/frame in Y; use a stable support and retest if high precision is needed.

### PC side

Copy the four NEFs from the card and run `merge` (use `tag` only for older untagged files). The output is a `6048×4024` 16-bit linear RGB DNG. Four full-pixel shifts reconstruct RGB at each pixel; they do not increase pixel count. PC `tag`/`info` accept lossless compressed NEFs (preserving MakerNote format 3), while `merge` still requires uncompressed packed 14-bit NEFs; use NX Studio for compressed NEFs and sixteen-shot merging.

**Known NX Studio issue with lossless-compressed sources:** when merging a lossless-compressed NEF series, NX Studio carries the source MakerNote compression tag `0x93=3` into the merged NEFX even though the merged image is 14-bit packed RGB (`0x51` format 10). Finder Quick Look can preview it and merging completes, but NX Studio fails to load it again with “Failed to load images”. Use `python3 tools/repair_nefx.py /path/to/DSC_xxxx_merged.NEFX` to create an `_NX_compatible` copy with only MakerNote `0x93` changed from 3 to 10.
