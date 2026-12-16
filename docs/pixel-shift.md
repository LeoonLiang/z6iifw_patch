# 像素位移拍摄（Z 6II，4 / 16 张）

## 中文

当前实现 4 张整像素位移和 16 张半像素位移拍摄、相机端自动写入 NX Studio 像素位移元数据，以及电脑端 4 张合成。不机内合成。4 张和 16 张相机端流程、自动关闭菜单、自动打标以及 NX Studio 合成均已在真机验证，带标签的 NEF 可直接由 NX Studio 识别并完成像素位移合成。

### 相机端

使用 `--pixel-shift` 构建 `Z62APP.BIN`，放到存储卡根目录。照片模式进入实时取景后，在设定菜单找到 `Pixel shift shooting`：

- `Shoot 4 shots`：选择后自动关闭菜单回到实时取景，约 5 秒倒计时后拍摄四张；倒计时中重新进入菜单会重新计时。
- `Shoot 16 shots`：选择后自动关闭菜单回到实时取景，约 5 秒倒计时后拍摄 16 张；总耗时约为四张模式的 4 倍（约一分钟以上，取决于写卡速度）。菜单自动关闭通过原厂 MENU 键事件对 `0x250/0x24b` 连续触发两次完成；QEMU 中关闭后的画面与按原厂 MENU 键关闭后的实时取景画面一致，真机效果仍需验证。
- `Off`：取消已准备或正在进行的任务（正在曝光/写卡时会在下一张前停止并恢复状态）。

开始拍摄时自动临时设置 14-bit 未压缩 NEF、静音拍摄、单张释放，必要时临时开启机身防抖；4 张使用按真机测量标定的 D7 角点 `(0,0)/(25,0)/(25,24)/(0,24)`，结束后回中、恢复 D2/VR 上下文并恢复原属性。D7 步长按真机测量标定为约 X=0.99 px、Y=1.00 px；残差由电脑端合并工具继续做亚像素配准。

16 张使用与 Z7II 相同的 4×4 半像素网格顺序：D7 目标为粗位移 `(0,25)×(0,24)` 加半像素相位；默认半格 D7 为 X=13、Y=12。真机 `DSC_0907–0922` 实测并去除逐帧漂移后，D7 X=25 约 0.997 px、Y=24 约 0.976 px，半格 X=13 约 0.518 px、Y=12 约 0.488 px；网格拟合残差约 0.02 px。16 张的 NEF MakerNote 使用同样的 `0x51/0x56/0x5e` 标签，分组和帧号按 Z7II 的列顺序 `{0,12,15,3,4,8,11,7,1,13,14,2,5,9,10,6}+1` 写入（`frame 1/16`–`16/16`），供 NX Studio 等软件识别；真机 16 张系列已被 NX Studio 正常识别并合成。拍摄完成后，模块通过目录查询找到本次新增的 NEF，在 MakerNote 追加 Nikon `0x51/0x56/0x5e` 标签，因此复制出的原片可以直接在尼康工坊（NX Studio）中识别为像素位移系列。请固定相机和使用静止、有纹理的目标；当前构建在每张拍摄回调后不再固定等待 3 秒，而是轮询 Z6II 的拍摄空闲字段、BodyVR 捕获挂起字段和总线空闲状态，随后立即拍下一张（轮询 20 ms，最多等待约 30 秒，可取消）。预计单张间隔会从上一版实测的约 3.6 s 明显缩短，但新构建尚未真机验证，16 张总耗时、自动打标和新的序列漂移需实测后更新。

### 电脑端

从卡上复制四张 NEF 后，如果相机端已经自动打标，可直接合并；之前未打标的原片仍可用 `tag` 补写：

```sh
python3 tools/pixel_shift_merge.py merge DSC_xxxx.NEF ... --output merged.dng
# 旧原片需要先补标签时：
python3 tools/pixel_shift_merge.py tag DSC_xxxx.NEF ... --output-dir tagged/
python3 tools/pixel_shift_merge.py merge tagged/*.NEF --output merged.dng
```

`merge` 输出 `6048×4024` 16-bit 线性 RGB DNG；四张整像素位移用于每个像素重建 RGB，不增加像素数量。电脑端 `merge` 尚未支持 16 张半像素合并，16 张原片目前可使用 NX Studio 合并（兼容性待真机验证）。

## English

The current version implements four full-pixel-shift captures, sixteen half-pixel-shift captures with automatic on-camera NX Studio pixel-shift metadata, and PC-side merging for four-shot series, without in-camera merging. The four-shot and sixteen-shot camera-side flows, automatic menu closing, automatic tagging and NX Studio merging have been camera-verified; NX Studio recognizes the tagged NEFs directly and completes the pixel-shift merge.

### Camera side

Build `Z62APP.BIN` with `--pixel-shift` and copy it to the card root. In photo live view, open `Pixel shift shooting` in the setup menu:

- `Shoot 4 shots`: arms a four-shot sequence, closes the menu back to live view, then starts after a five-second countdown. Re-entering the menu resets the countdown.
- `Shoot 16 shots`: arms a sixteen-shot sequence, closes the menu back to live view, then starts after a five-second countdown; a full series takes roughly four times as long as four shots (about a minute or more depending on card write speed). Automatic menu closing triggers the stock MENU-key event pair `0x250/0x24b` twice; in QEMU the resulting frame matches a stock MENU-key close back to live view, but camera-side behavior still needs verification.
- `Off`: cancels an armed or running sequence; a running exposure is stopped before the next shot and state is restored.

The sequence temporarily selects 14-bit uncompressed NEF, silent photography and single-frame release, enables VR if needed, uses measured D7 corners `(0,0)/(25,0)/(25,24)/(0,24)` for four shots, then recenters and restores D2, VR context and all original settings. The calibrated D7 steps are about X=0.99 px and Y=1.00 px; residual subpixel offsets are still corrected by the PC merge tool.

Sixteen shots use the same 4×4 half-pixel grid order as the Z7II: coarse D7 offsets `(0,25)×(0,24)` with half-pixel phases. The defaults are half-step D7 X=13, Y=12. In the camera test `DSC_0907–0922`, after removing per-frame drift, D7 X=25 gave about 0.997 px and Y=24 about 0.976 px; half-steps X=13 and Y=12 gave about 0.518 px and 0.488 px, with grid-fit residuals around 0.02 px. Their NEF MakerNotes use the same `0x51/0x56/0x5e` tags, with group and frame numbers following the Z7II column order `{0,12,15,3,4,8,11,7,1,13,14,2,5,9,10,6}+1` (`frame 1/16`–`16/16`); the sixteen-shot series was recognized and merged normally by NX Studio. After capture, the module finds the new NEFs through the catalog API and appends Nikon MakerNote tags `0x51/0x56/0x5e`. In the current build, after each capture callback the module no longer waits a fixed 3 seconds; it polls the Z6II capture-idle fields, BodyVR capture-pending field and bus-idle state, then starts the next shot immediately (20 ms polling, about 30 s maximum, cancellable). The per-shot interval is expected to be much shorter than the previous measured ~3.6 s, but this build is not yet camera-verified; total sixteen-shot duration, automatic tagging and new sequence drift need measurement. In the earlier test series, sequence drift was about +0.021 px/frame in X and −0.027 px/frame in Y; use a stable support and retest if high precision is needed.

### PC side

Copy the four NEFs from the card and run `merge` (use `tag` only for older untagged files). The output is a `6048×4024` 16-bit linear RGB DNG. Four full-pixel shifts reconstruct RGB at each pixel; they do not increase pixel count. The PC `merge` command does not yet support sixteen-shot half-pixel merging; use NX Studio for sixteen-shot series for now (compatibility to be verified on camera).
