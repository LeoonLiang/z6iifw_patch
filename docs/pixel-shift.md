# 像素位移拍摄（Z 6II，四张）

## 中文

当前实现 4 张整像素位移拍摄、相机端自动写入 NX Studio 像素位移元数据，以及电脑端合成。不机内合成。相机端流程和自动打标已在真机验证，带标签的 NEF 可直接由 NX Studio 识别并完成像素位移合成。

### 相机端

使用 `--pixel-shift` 构建 `Z62APP.BIN`，放到存储卡根目录。照片模式进入实时取景后，在设定菜单找到 `Pixel shift shooting`：

- `Shoot 4 shots`：进入约 5 秒倒计时并拍摄四张；退到实时取景后才开始计时。倒计时中重新进入菜单会重新计时。
- `Off`：取消已准备或正在进行的任务（正在曝光/写卡时会在下一张前停止并恢复状态）。

开始拍摄时自动临时设置 14-bit 未压缩 NEF、静音拍摄、单张释放，必要时临时开启机身防抖；使用按测量标定的 D7 角点 `(0,0)/(25,0)/(25,24)/(0,24)`，结束后回中、恢复 D2/VR 上下文并恢复原属性。D7 步长按真机测量标定为约 X=0.99 px、Y=1.00 px；残差由电脑端合并工具继续做亚像素配准。拍摄完成后，模块通过目录查询找到本次新增的四张 NEF，在 MakerNote 追加 Nikon `0x51/0x56/0x5e` 标签（分组和 `1/4`–`4/4` 帧号），因此复制出的原片可以直接在尼康工坊（NX Studio）中识别为像素位移系列。请固定相机和使用静止、有纹理的目标。

### 电脑端

从卡上复制四张 NEF 后，如果相机端已经自动打标，可直接合并；之前未打标的原片仍可用 `tag` 补写：

```sh
python3 tools/pixel_shift_merge.py merge DSC_xxxx.NEF ... --output merged.dng
# 旧原片需要先补标签时：
python3 tools/pixel_shift_merge.py tag DSC_xxxx.NEF ... --output-dir tagged/
python3 tools/pixel_shift_merge.py merge tagged/*.NEF --output merged.dng
```

`merge` 输出 `6048×4024` 16-bit 线性 RGB DNG；四张整像素位移用于每个像素重建 RGB，不增加像素数量。尚未实现 16/32 张半像素模式和更高像素输出。

## English

The current version implements four full-pixel-shift captures, automatic on-camera NX Studio pixel-shift metadata, and PC-side merging, without in-camera merging. The camera-side flow and automatic tagging have been camera-verified; NX Studio recognizes the tagged NEFs directly and completes the pixel-shift merge.

### Camera side

Build `Z62APP.BIN` with `--pixel-shift` and copy it to the card root. In photo live view, open `Pixel shift shooting` in the setup menu:

- `Shoot 4 shots`: arms a four-shot sequence after returning to live view and a five-second countdown. Re-entering the menu resets the countdown.
- `Off`: cancels an armed or running sequence; a running exposure is stopped before the next shot and state is restored.

The sequence temporarily selects 14-bit uncompressed NEF, silent photography and single-frame release, enables VR if needed, uses measured D7 corners `(0,0)/(25,0)/(25,24)/(0,24)`, then recenters and restores D2, VR context and all original settings. The calibrated D7 steps are about X=0.99 px and Y=1.00 px; residual subpixel offsets are still corrected by the PC merge tool. After capture, the module finds the four new NEFs through the catalog API and appends Nikon MakerNote tags `0x51/0x56/0x5e` (group and frames `1/4`–`4/4`), so the originals are recognized directly by NX Studio for pixel-shift merge.

### PC side

Copy the four NEFs from the card and run `merge` (use `tag` only for older untagged files). The output is a `6048×4024` 16-bit linear RGB DNG. Four full-pixel shifts reconstruct RGB at each pixel; they do not increase pixel count. Half-pixel 16/32-shot higher-resolution output is not implemented.
