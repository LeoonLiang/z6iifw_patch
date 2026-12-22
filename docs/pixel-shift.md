# 像素位移拍摄（Z 6II，4 / 16 张）

## 中文

当前实现 4 张整像素位移和 16 张半像素位移拍摄、相机端自动写入 NX Studio 像素位移元数据，以及电脑端 4/16 张内容对齐合成。不机内合成。4 张和 16 张相机端流程、自动关闭菜单、自动打标以及 NX Studio 合成均已在真机验证；16 张也可用本项目电脑端合并工具做逐帧仿射对齐，输出 2 倍分辨率 DNG，绕开 NX Studio 的名义网格合并。

### 相机端

使用 `--pixel-shift` 构建 `Z62APP.BIN`，放到存储卡根目录。照片模式进入实时取景后，在设定菜单找到 `Pixel shift shooting`：

- 菜单采用三级结构，根页为 6 行：`Shots`、`Format`、`Delay`、`Interval`、`Shoot`、`Off`：
  - `Shots: 4/16`：进入张数子页选择 `4 shots` / `16 shots`，选择后返回根页并更新显示。
  - `Format: Camera/Uncompressed/Lossless`：进入格式子页选择 `Camera setting` / `Uncompressed` / `Lossless`；`Camera setting` 直接使用相机当前 RAW 位数与压缩设置，`Uncompressed`/`Lossless` 在拍摄期间临时设为 14-bit 未压缩 / 14-bit 无损压缩并在结束后恢复。
  - `Delay: Off/1/2/3/5/10 s`：菜单关闭并回到实时取景后的开始拍摄延迟，默认 `2 s`；离开实时取景会重新计时。配置键 `0x5a62001d`。
  - `Interval: ASAP/1/2/3/5/10 s`：相邻两张曝光开始之间的最小间隔，默认 `ASAP`（子页首项显示 `As Soon As Possible`，等价 0 s）；即使设为 ASAP 或较短间隔，也仍会等待上一张释放回调并固定等待 3 秒（写卡与相机恢复）后再拍下一张；`5 s`/`10 s` 会把该等待延长到对应值。配置键 `0x5a62001e`。
  - `Shoot`：按当前选择的张数、格式、延迟和间隔开始拍摄，自动关闭菜单回到实时取景。
  - `Off`：取消已准备或正在进行的任务（正在曝光/写卡时会在下一张前停止并恢复状态）。
- 在子页按左键/返回会回到根页，在根页按左键/返回会退出到设定菜单。设置保存在模块配置中（默认 4 shots / Camera setting / Delay 2 s / Interval ASAP）。完整的使用和标定步骤见[像素位移拍摄与标定指南](pixel-shift-guide.md)。
- 模块配置格式由 32 个键值槽扩展为 **512 个槽位**（`Z62MOD.CFG` 记录版本 2，文件 4112 字节）；加载旧 32 槽位版本 1 文件时会自动读取并迁移已有键值，下一次保存时写成新格式。
- 拍摄时仍会临时设置静音拍摄、单张释放、关闭自拍，并临时开启机身防抖（如需要）；如果选择 `Camera setting`，建议相机当前设为 14-bit 未压缩或 14-bit 无损压缩（12-bit 无损压缩打标已放宽但 NX Studio 合并兼容性未验证，有损压缩格式不支持像素位移打标）。

开始拍摄时保留相机当前的 RAW 位数/压缩选项，仅临时设置静音拍摄、单张释放，必要时临时开启机身防抖；4 张使用按真机测量标定的 D7 角点 `(0,0)/(25,0)/(25,24)/(0,24)`，结束后回中、恢复 D2/VR 上下文并恢复原属性。D7 步长按真机测量标定为约 X=0.99 px、Y=1.00 px；残差由电脑端合并工具继续做亚像素配准。

16 张使用 4×4 半像素网格；D7 目标为粗位移 `(0,25)×(0,24)` 加半像素相位，默认半格 D7 为 X=13、Y=12。拍摄顺序和写入 NEF 的帧号都使用相位平衡顺序 `{0,12,8,4,7,11,15,3,5,9,1,13,14,2,10,6}`：每个 `2×2` 输出子相位组（按帧号 `p=((frame-1)>>2)&3`）的拍摄序号之和均为 30，线性序列漂移在四个相位组之间抵消；首帧仍为帧号 1，末帧仍为帧号 7。旧 Z7II 列顺序 `{0,12,15,3,4,8,11,7,1,13,14,2,5,9,10,6}` 会让相位组平均时刻相差 4 张，在高反差纹理处留下明显 `2×2` 类拜耳相位纹理；相位平衡顺序真机复测后纹理明显减轻。真机 `DSC_0907–0922` 实测并去除逐帧漂移后，D7 X=25 约 0.997 px、Y=24 约 0.976 px，半格 X=13 约 0.518 px、Y=12 约 0.488 px；网格拟合残差约 0.02 px。16 张的 NEF MakerNote 使用同样的 `0x51/0x56/0x5e` 标签，分组与帧号按相位平衡顺序写入（`frame 1/16`–`16/16`）；拍摄时每张的 D7 位移目标与帧号使用同一顺序索引。真机 16 张系列已被 NX Studio 识别并合成。需要注意 NX Studio 16 张合并按帧号对应的名义半格网格放置样本，不读取 `0x54` 实际位置元数据，也不做基于图像内容的逐帧配准；因此源片实际位置约 0.02 px 的残差会在放大 1000% 时表现为高反差边缘红蓝交错条纹。拍摄完成后，模块通过目录查询找到本次新增的 NEF，在 MakerNote 追加 Nikon `0x51/0x56/0x5e` 标签，因此复制出的原片可以直接在尼康工坊（NX Studio）中识别为像素位移系列。请固定相机和使用静止、有纹理的目标；当前构建在收到每张释放回调后固定等待 `max(菜单 Interval, 3 秒)` 再拍下一张（等待期间不调用目录/文件 API，不轮询相机空闲字段），以保证相机完成写卡与恢复。真机验证 4 张与 16 张均不再卡住；诊断构建的 `PSXxxx.BIN` 写卡会与相机自身 NEF 写入并发并导致相机冻结，因此正式包不要启用 `--pixel-shift-diag`。单张间隔约 3.3 秒，序列漂移以实测为准。

### 电脑端

从卡上复制 NEF 后，如果相机端已经自动打标，可直接合并；之前未打标的原片仍可用 `tag` 补写：

```sh
# 四张：中心→X→X+Y→Y，输出 6048×4024 DNG
python3 tools/pixel_shift_merge.py merge DSC_xxxx.NEF ... --output merged.dng
# 十六张：传入完整 16 张（可任意文件顺序，按 MakerNote 帧号排序），输出 12096×8048 DNG
python3 tools/pixel_shift_merge.py merge DSC_09xx.NEF ... --output merged16.dng --json shifts.json
# 旧原片需要先补标签时：
python3 tools/pixel_shift_merge.py tag DSC_xxxx.NEF ... --output-dir tagged/
```

`merge` 支持 14-bit 未压缩 packed 和 14-bit 无损压缩 NEF；无损解码通过 `tools/nef_lossless.c` 在首次运行时自动用 `cc` 编译到临时目录。4 张合并用 2×2 Bayer 平均 + 亚像素仿射配准修正残差，输出 `6048×4024` 16-bit 线性 RGB DNG。16 张合并按 MakerNote 帧号排序并以帧号 1 为参考，逐帧用原始 Bayer 2×2 平均做亚像素仿射配准（平移、旋转、缩放、剪切），再按 4×4 半像素网格重建每个 `2×2` 输出子相位并合成 `12096×8048` 16-bit 线性 RGB DNG；默认使用完整仿射变换，`--translation-only` 只修正平移，`--no-align` 按名义网格合成。该流程直接使用内容配准后的实际位置，不依赖 NX Studio 的名义网格假设；真机 `DSC_0961–0976` 测试中 DNG 四个裁切区域的输出相位残差约 `0.003–0.009 px`（NX Studio NEFX 同组约 `0.014–0.030 px`）。`exiftool -validate` 通过。

**机身 D7 标定（PC 生成，相机读取）：**

```sh
# 按拍摄顺序传入 4 张或 16 张 NEF，生成卡根标定文件（可同时保留另一档位）
python3 tools/pixel_shift_merge.py calibrate /path/to/DSC_09*.NEF \
  --output "/Volumes/NIKON Z 6_2/Z62PXCAL.BIN" --json calibration.json
```

- 标定文件 `Z62PXCAL.BIN` 固定 96 字节：magic `PXCL`、版本 1、profile mask（bit0=4 张，bit1=16 张）、checksum、`int16` 的 4 张 dx/dy 偏移和 16 张 dx/dy 偏移。PC 会保留文件中已有的另一个张数档位；相机读取 `B:\Z62PXCAL.BIN`，缺失时尝试 `A:\Z62PXCAL.BIN`；文件不存在或无效时使用固件默认 D7 目标。删除该文件即可停用标定。
- 相机在拍摄序列开始前读取对应张数的偏移，并在 `pxs_target()` 中叠加到每个网格位置的 D7 目标；帧号对应的 grid 0（中心）偏移始终为 0。偏移是相对当前固件名义目标的微调值（通常为 ±1~2 个 D7 单位），4 张和 16 张 profile 分别独立生效。
- PC 端复用现有 RAW 解码与 2×2 Bayer 内容配准：以帧号 1 为参考测量各帧仿射位移，按拍摄序号拟合线性序列漂移并扣除，再拟合实测位置对 D7 指令的响应斜率（px/D7），把静态位置误差换算成整数 D7 偏移；16 张按 4 个输出子相位组做整数分配，尽量同时消掉相位组平均误差和单帧误差。输入的 4 张/16 张文件需按实际拍摄顺序给出（文件名顺序即可）；16 张要求带有完整的相机像素位移帧号标签。
- 标定是静态网格修正，不改变每张实际拍摄时的随机抖动；若单次序列噪声较大，建议在相机稳定支撑下重拍一组再运行 `calibrate` 覆盖对应档位。当前尚未真机验证 `calibrate` 结果写入后的相机行为。

**NX Studio 合并无损压缩原片的已知问题：** NX Studio 合并无损压缩 NEF 组时，会把原片的 MakerNote 压缩标记 `0x93=3`（Lossless）带到输出的 NEFX，但合并结果实际是 14-bit packed RGB（`0x51` 格式 10）。这种 NEFX 在 Finder 中可预览、NX Studio 也能完成合并，但 NX Studio 再次加载/显影时会报“加载图像失败”。可用修复脚本生成 `_NX_compatible` 副本（只把 MakerNote `0x93` 从 3 改为 10）：

```sh
python3 tools/repair_nefx.py /path/to/DSC_xxxx_merged.NEFX
```

## English

The current version implements four full-pixel-shift captures, sixteen half-pixel-shift captures with automatic on-camera NX Studio pixel-shift metadata, and PC-side content-aligned merging for four- and sixteen-shot series, without in-camera merging. The four-shot and sixteen-shot camera-side flows, automatic menu closing, automatic tagging and NX Studio merging have been camera-verified; sixteen-shot series can also be merged by the PC tool with per-frame affine alignment into a 2x-resolution DNG, bypassing NX Studio's nominal-grid merge.

### Camera side

Build `Z62APP.BIN` with `--pixel-shift` and copy it to the card root. In photo live view, open `Pixel shift shooting` in the setup menu:

- The pixel-shift page uses a three-level, six-row menu: `Shots`, `Format`, `Delay`, `Interval`, `Shoot`, `Off`:
  - `Shots: 4/16`: opens a child page with `4 shots` / `16 shots`; choosing returns to the root page and updates the value.
  - `Format: Camera/Uncompressed/Lossless`: opens a child page with `Camera setting` / `Uncompressed` / `Lossless`; `Camera setting` keeps the camera's current RAW bit depth and compression, while the other two temporarily select 14-bit uncompressed / lossless compressed and restore afterward.
  - `Delay: Off/1/2/3/5/10 s`: start delay after the menu closes to live view, default `2 s`; leaving live view restarts the countdown. Config key `0x5a62001d`.
  - `Interval: ASAP/1/2/3/5/10 s`: minimum interval between the starts of consecutive exposures, default `ASAP` (the child page's first item reads `As Soon As Possible`, equivalent to 0 s). Even at ASAP or short values, the next shot still waits for the previous card write and camera idle. Config key `0x5a62001e`.
  - `Shoot`: arms the selected count, format, delay and interval, then closes the menu to live view.
  - `Off`: cancels an armed or running sequence; a running exposure is stopped before the next shot and state is restored.
- Left/back in a child page returns to the root page; left/back in the root page exits to the setup menu. Settings are stored in the module configuration (defaults: 4 shots, Camera setting, Delay 2 s, Interval ASAP). See the [pixel shift and calibration guide](pixel-shift-guide.md#english) for complete usage and calibration steps.
- The module configuration format now has **512 key/value slots** (`Z62MOD.CFG` record version 2, 4112 bytes). A previous version-1 32-slot file is loaded and migrated in memory; the next save writes the new format.
- The module temporarily sets silent photography, single release and self-timer off, and enables VR if needed. With `Camera setting`, 14-bit uncompressed or 14-bit lossless compressed RAW is recommended (12-bit lossless tagging is accepted but NX Studio merge compatibility is unverified; lossy compressed formats are not supported by pixel-shift tagging).

The sequence keeps the camera's current RAW bit depth and compression, temporarily selects silent photography and single-frame release, enables VR if needed, uses measured D7 corners `(0,0)/(25,0)/(25,24)/(0,24)` for four shots, then recenters and restores D2, VR context and all original settings. The calibrated D7 steps are about X=0.99 px and Y=1.00 px; residual subpixel offsets are still corrected by the PC merge tool.

Sixteen shots use a 4×4 half-pixel grid with coarse D7 offsets `(0,25)×(0,24)` and half-pixel phases; the defaults are half-step D7 X=13, Y=12. Both the capture order and NEF frame tags use the phase-balanced order `{0,12,8,4,7,11,15,3,5,9,1,13,14,2,10,6}`: each 2×2 output subpixel phase group (`p=((frame-1)>>2)&3`) has the same capture-index sum 30, cancelling linear sequence drift between phases; frame 1 remains the first shot and frame 7 the last. The old Z7II column order `{0,12,15,3,4,8,11,7,1,13,14,2,5,9,10,6}` gave phase-group mean times differing by four shots and left visible 2×2 Bayer-like phase texture on high-contrast detail; a camera retest with the balanced order reduced the texture. In `DSC_0907–0922`, after removing per-frame drift, D7 X=25 gave about 0.997 px and Y=24 about 0.976 px; half-steps X=13 and Y=12 gave about 0.518 px and 0.488 px, with grid-fit residuals around 0.02 px. NEF MakerNotes use the same `0x51/0x56/0x5e` tags with frame numbers following the same balanced order; the sixteen-shot series is recognized and merged by NX Studio. Note that NX Studio's 16-shot merge places samples on the nominal half-pixel grid from frame numbers; it ignores actual `0x54` position metadata and does not do content registration, so ~0.02 px residual position errors remain visible as red/blue fringes on high-contrast edges at 1000% zoom. After capture, the module finds the new NEFs through the catalog API and appends Nikon MakerNote tags `0x51/0x56/0x5e`. In the current build, after each capture callback the module waits for the Z6II capture-idle fields, BodyVR capture-pending field and bus-idle state, and for a new complete NEF to appear on the card (stable file length of at least 1 MiB), then starts the next shot immediately (100 ms polling, about 30 s maximum, cancellable). The camera log showed about 0.7 s wait per shot versus the old fixed 3 s; measure the new per-shot interval and sequence drift on camera. In the earlier test series, sequence drift was about +0.021 px/frame in X and −0.027 px/frame in Y; use a stable support and retest if high precision is needed.

### PC side

Copy the NEFs from the card and run `merge` (use `tag` only for older untagged files). For four shots the output is a `6048×4024` 16-bit linear RGB DNG; for sixteen shots the output is `12096×8048` (2× linear resolution). `merge` accepts both 14-bit packed uncompressed and 14-bit lossless compressed NEFs; the lossless decoder in `tools/nef_lossless.c` is compiled automatically with `cc` into a temporary directory on first use. For sixteen shots, inputs may be in any order: they are sorted by MakerNote frame number, frame 1 is the reference, and each frame is registered against it with the same subpixel affine fit (translation, rotation, scale, shear). The four 2×2 output subpixel phases are then accumulated from actual content-aligned positions; `--translation-only` disables rotation/scale/shear correction and `--no-align` uses the nominal grid. This bypasses NX Studio's nominal-grid assumption. On `DSC_0961–0976`, the output DNG phase residuals across four tested crops were about `0.003–0.009 px` versus `0.014–0.030 px` for NX Studio NEFX; `exiftool -validate` passed.

**Per-body D7 calibration (PC-generated, camera-loaded):**

```sh
# Pass 4 or 16 NEFs in capture order; the other shot-count profile is preserved.
python3 tools/pixel_shift_merge.py calibrate /path/to/DSC_09*.NEF \
  --output "/Volumes/NIKON Z 6_2/Z62PXCAL.BIN" --json calibration.json
```

- `Z62PXCAL.BIN` is a fixed 96-byte file: magic `PXCL`, version 1, profile mask (bit0 = 4-shot, bit1 = 16-shot), checksum, int16 dx/dy offsets for 4-shot and 16-shot grids. The camera reads `B:\Z62PXCAL.BIN`, falling back to `A:\Z62PXCAL.BIN`; a missing or invalid file leaves the firmware defaults unchanged. Delete the file to disable calibration.
- The camera loads the offsets for the active shot count before a sequence and adds them to each grid position's D7 target in `pxs_target()`; grid 0 (center) stays at zero. Offsets are small integer D7 trims relative to the firmware nominal targets and are stored independently for 4-shot and 16-shot profiles.
- The PC command reuses the existing RAW decode and 2×2 Bayer content registration. It measures positions relative to frame 1, removes a linear per-shot sequence drift, estimates the actual px-per-D7 response from the series, converts static position errors into integer D7 offsets, and for 16 shots distributes rounded offsets within each 2×2 output phase group to reduce phase-average error. Pass files in capture order (filename order); 16-shot calibration requires complete camera frame tags `1/16..16/16`.
- This is a static grid calibration and cannot remove frame-to-frame random jitter; rerun `calibrate` on a clean, stable series to update a profile. Camera-side verification of the loaded calibration file is still pending.

**Known NX Studio issue with lossless-compressed sources:** when merging a lossless-compressed NEF series, NX Studio carries the source MakerNote compression tag `0x93=3` into the merged NEFX even though the merged image is 14-bit packed RGB (`0x51` format 10). Finder Quick Look can preview it and merging completes, but NX Studio fails to load it again with “Failed to load images”. Use `python3 tools/repair_nefx.py /path/to/DSC_xxxx_merged.NEFX` to create an `_NX_compatible` copy with only MakerNote `0x93` changed from 3 to 10.
