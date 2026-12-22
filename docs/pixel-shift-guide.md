# Z6II 像素位移拍摄与机身标定指南 / Pixel Shift Shooting and Calibration Guide

本文是面向使用的操作教程：相机端 4/16 张像素位移拍摄、拍摄延迟/间隔、PC 端 DNG 合并，以及每台机身的 D7 位移标定。参数和实现证据见 [像素位移功能说明](pixel-shift.md) 与 [研究记录](research-notes.md)。

## 中文

### 一、准备

1. 相机：Nikon Z 6II，C 固件 1.70，使用项目构建的 `Z62APP.BIN`（至少包含 `--pixel-shift`）。
2. 存储卡：备份后把 `Z62APP.BIN` 放到卡根目录，关机再开机。
3. 三脚架和静止、有纹理的被摄体。像素位移需要多张画面内容一致；避免人物、树叶、水流、风、闪烁光源和反光表面。
4. 建议使用 14-bit 未压缩或 14-bit 无损压缩 RAW，手动对焦，固定光圈/快门/ISO，关闭包围曝光和闪光。两组模式差别：
   - `4 shots`：输出原生 6048×4024，每个像素获得完整 RGB，主要消除 Bayer 插值和摩尔纹。
   - `16 shots`：输出 12096×8048（2 倍线性尺寸），适合静态高精度翻拍、产品、纹理和建筑等；耗时和文件更大。
5. 确认存储卡剩余空间足够（16 张无损 NEF 约 450–500 MB；PC 合并 DNG 约 584 MB）。

### 二、相机端拍摄

进入照片实时取景，打开：

**设定菜单 → Pixel shift shooting**

根页有 6 行：

| 菜单项 | 选项 | 说明 |
| --- | --- | --- |
| `Shots` | `4 shots` / `16 shots` | 拍摄张数；16 张使用 4×4 半像素网格 |
| `Format` | `Camera setting` / `Uncompressed` / `Lossless` | `Camera setting` 保留相机当前 RAW 位数和压缩；另外两项在拍摄期间临时设为 14-bit 未压缩/无损并恢复 |
| `Delay` | `Off` / `1 s` / `2 s` / `3 s` / `5 s` / `10 s` | 菜单关闭回到实时取景后的开始延迟，默认 `2 s`；离开实时取景会重新计时 |
| `Interval` | `ASAP` / `1 s` / `2 s` / `3 s` / `5 s` / `10 s` | 相邻曝光开始之间的最小间隔，默认 `ASAP`。内页首项显示 `As Soon As Possible`；每张释放回调后仍固定等待约 3 秒完成写卡与恢复（5 s/10 s 会延长到对应间隔） |
| `Shoot` | — | 按当前设置开始序列，自动关闭菜单回到实时取景 |
| `Off` | — | 取消已准备或正在进行的序列；当前曝光/写卡结束后恢复原设置 |

操作步骤：

1. 设置张数、格式、延迟和间隔；建议先设置 `Delay` 为 `2 s` 或更长，让机身稳定。
2. 返回实时取景确认构图和对焦，保持相机和被摄体静止。
3. 进入菜单选择 `Shoot`。菜单自动关闭，回到实时取景后经过 `Delay` 开始 4 或 16 张拍摄。
4. 保持静止直到序列结束。期间不要按其他按钮、拔卡或移动相机；`Off` 可请求在下一张前停止并恢复。
5. 全部拍摄完成后，模块会等待并自动给本次新增 NEF 追加像素位移 MakerNote 标签（`0x51/0x56/0x5e` 和帧号）。把这一组 NEF 复制到电脑。

延迟/间隔说明：

- `Delay: Off` 表示没有额外的开始倒计时；进入序列准备后立即拍摄。
- `Interval: ASAP`（`As Soon As Possible`）表示不额外等待固定间隔；下一张仍要等上一张 D7 定位、曝光、释放回调后的约 3 秒固定等待完成后才拍。
- 设置为 `1 s`/`2 s`/`3 s` 或 `ASAP` 时，实际每张释放回调后仍至少固定等待约 3 秒（安全下限，避免 NEF 尚未写完就开始下一张导致机身卡死）；设置为 `5 s`/`10 s` 时等待延长到对应值。

### 三、电脑端合并（推荐内容对齐 DNG）

相机端已经自动写入帧号标签。16 张输入可以任意顺序，工具会按帧号排序；4 张按传入顺序合成。支持 14-bit 未压缩 packed 和 14-bit 无损压缩 NEF（无损解码首次运行会自动调用系统中的 `cc` 编译 `tools/nef_lossless.c`，需要 NumPy 和 C 编译器）。

```sh
# 4 张：输出 6048×4024 16-bit 线性 RGB DNG
python3 tools/pixel_shift_merge.py merge DSC_08xx.NEF ... --output merged4.dng --json shifts4.json

# 16 张：输出 12096×8048 16-bit 线性 RGB DNG
python3 tools/pixel_shift_merge.py merge /path/to/DSC_09*.NEF \
  --output merged16.dng --json shifts16.json
```

- 默认对每帧做平移、旋转、缩放、剪切的内容配准并按实际位置重建 2 倍网格，不依赖 NX Studio 的名义网格假设；`--translation-only` 只修正平移，`--no-align` 使用名义网格对照。
- 输出是线性 DNG，可在支持 DNG 的显影软件中处理；`exiftool -validate` 应返回 OK。
- 仍可使用 NX Studio 合成；若 NX Studio 报合并后的 NEFX 加载失败，见 [像素位移说明中的无损 NEFX 修复](pixel-shift.md#中文)。

### 四、机身 D7 标定教程

为什么需要标定：不同 Z6II 机身的防抖执行器对同一 D7 指令的实际移动量不同；NX Studio 合并还按帧号对应的名义半格网格放置样本，不读取实际位置元数据。PC 标定会测量你这台机身的位移偏差，生成每位置 D7 微调表写入卡根 `Z62PXCAL.BIN`，相机拍摄时自动叠加到目标。

#### 1. 拍摄标定序列

1. 使用稳固三脚架，选择一块平整、哑光、横竖都有细节的印刷品/纹理板，光线稳定均匀，避免反光和大片空白。
2. 手动对焦，固定光圈、快门、ISO、焦距；使用与正式拍摄相同的张数（4 或 16）和 RAW 格式（推荐 14-bit 无损或未压缩）。建议 `Delay` 设为 `5 s` 或 `10 s` 减少启动抖动；`Interval` 使用 `ASAP` 或固定值均可，但要保持整组一致。
3. 按正常流程拍摄一组完整的像素位移序列。**拍摄文件名按时间顺序复制整理**；运行 `calibrate` 时传入顺序必须是实际拍摄顺序（macOS/Linux 下 `DSC_*.NEF` 通常正是文件名顺序）。
4. 把 NEF 复制到电脑。

#### 2. 在电脑上生成标定文件

```sh
python3 tools/pixel_shift_merge.py calibrate /path/to/DSC_09*.NEF \
  --output "/Volumes/NIKON Z 6_2/Z62PXCAL.BIN" \
  --json calibration.json
```

- 4 张或 16 张都可以；16 张要求完整相机帧号标签 `1/16–16/16`。工具也可处理未打标的 4 张（按输入顺序当作 grid 0–3）。
- 工具测量各帧相对帧 1 的内容位移，扣除线性序列漂移，拟合本机的 px/D7 响应，再换算为整数 D7 偏移；16 张会按 4 个输出子相位组分配偏移。偏移通常为 ±1–2 个 D7 单位。
- `--output` 指向卡根 `Z62PXCAL.BIN`（也可以先输出到电脑再复制到卡根）。如果文件中已有另一档位（例如先标了 4 张，再标 16 张），会保留另一档位。
- JSON 中可查看每帧实测位置、静态误差和最终 D7 偏移。若提示 `measured positions do not match the expected pixel-shift grid`，通常是文件不是同一组、顺序不对、没有完成拍摄或画面移动过大。

#### 3. 相机加载与验证

- 把 `Z62PXCAL.BIN` 放在卡根目录（相机优先读 `B:\Z62PXCAL.BIN`，其次 `A:\Z62PXCAL.BIN`），重新进入拍摄流程即可；不需要重刷模块。
- 文件固定 96 字节，包含 `PXCL` magic、版本、4/16 张 mask、校验和和 `int16` dx/dy 偏移。相机在序列开始时读取并校验；文件缺失、损坏或档位不匹配时直接使用固件默认目标。
- grid 0（中心）的偏移始终为 0，其余位置在 `pxs_target()` 中叠加到 D7 目标。
- 标定后用相同张数、格式、延迟/间隔和构图再拍一组，查看高反差边缘和纹理；也可以运行 `tools/pixel_shift_merge.py merge` 或 NX Studio 合成对比。如果仍有偏差，可在稳定状态下再拍一组并重新运行 `calibrate` 覆盖当前档位；它写的是相对固件名义目标的绝对修正表，不是累加值。
- 删除卡根 `Z62PXCAL.BIN` 即可停用标定，恢复默认目标。
- 注意：标定只修正静态网格/机身系统性偏差，不能消除每一张的随机抖动、风、被摄体运动或对焦误差；建议在正式拍摄前用同一支撑条件复测。

### 五、常见问题

- **菜单看不到 Delay/Interval**：确认卡根 `Z62APP.BIN` 是包含本功能的构建，并完整关机重启；旧版模块没有这两项。
- **配置文件**：配置保存在 `B:\Z62MOD.CFG`，当前为 512 槽位版本（4112 字节）；旧 32 槽位文件会自动迁移。
- **16 张合并 DNG 很大**：12096×8048 16-bit 线性 RGB 约 584 MB，属于正常。
- **`calibrate` 找不到 `cc` 或 `nef_lossless`**：安装 Xcode Command Line Tools（macOS）或系统 C 编译器；工具首次运行会把小辅助库编译到临时目录并缓存。
- **想用 NX Studio**：相机端已经自动打标，可直接导入一组 4/16 张 NEF；高倍率下若仍有轻微红蓝相位纹理，优先使用本项目的内容对齐 DNG 合并，或先运行标定。

## English

### 1. Preparation

1. Nikon Z 6II on C firmware 1.70 with `Z62APP.BIN` built with `--pixel-shift`.
2. Back up the card, copy `Z62APP.BIN` to the card root, and power-cycle.
3. Use a tripod and a static, textured subject. Avoid moving people/leaves/water, wind, flickering lights, and reflections.
4. Prefer 14-bit uncompressed or 14-bit lossless RAW, manual focus, fixed aperture/shutter/ISO, and no bracketing/flash. `4 shots` restores full RGB at 6048×4024; `16 shots` produces a 2× grid at 12096×8048 for static high-detail reproduction.

### 2. Camera Capture

Enter photo live view and open **Setup menu → Pixel shift shooting**. The six-row root page contains:

- `Shots`: `4 shots` / `16 shots`.
- `Format`: `Camera setting` / `Uncompressed` / `Lossless`.
- `Delay`: `Off` / `1 s` / `2 s` / `3 s` / `5 s` / `10 s` (default `2 s`).
- `Interval`: `ASAP` / `1 s` / `2 s` / `3 s` / `5 s` / `10 s` (default `ASAP`; the child page's first item reads `As Soon As Possible`). Each shot still waits about 3 seconds after the release callback for card write and camera recovery.
- `Shoot`: closes the menu to live view and starts the sequence after `Delay`.
- `Off`: cancels an armed/running sequence before the next shot and restores settings.

Keep the camera and subject still until all shots finish. The module appends Nikon pixel-shift MakerNote tags to the new NEFs. `Delay: Off` starts immediately after entering live-view preparation; `Interval: ASAP` adds no extra wait, but each shot still waits about 3 seconds after the release callback for card write and camera recovery.

### 3. PC Merge

Inputs may be passed in any order for 16 shots (sorted by MakerNote frame number); 4-shot input uses the given shot order. Both 14-bit packed and 14-bit lossless compressed NEFs are supported. Lossless decoding compiles `tools/nef_lossless.c` automatically with the system `cc` into a temporary cache on first use; NumPy and a C compiler are required.

```sh
# 4 shots -> 6048x4024 16-bit linear RGB DNG
python3 tools/pixel_shift_merge.py merge DSC_08xx.NEF ... --output merged4.dng --json shifts4.json

# 16 shots -> 12096x8048 16-bit linear RGB DNG
python3 tools/pixel_shift_merge.py merge /path/to/DSC_09*.NEF \
  --output merged16.dng --json shifts16.json
```

The default 16-shot merge performs per-frame subpixel affine registration (translation, rotation, scale, shear) and reconstructs actual positions into the 2× grid instead of assuming NX Studio's nominal grid. `--translation-only` disables rotation/scale/shear correction; `--no-align` uses the nominal grid. The result is a linear DNG; `exiftool -validate` should report OK.

### 4. Per-body D7 Calibration

Different bodies move the sensor by different amounts for the same D7 commands, and NX Studio merges on the nominal half-pixel grid from frame numbers. PC calibration measures your body and writes per-grid D7 offsets to `Z62PXCAL.BIN` in the card root; the camera adds them to `pxs_target()` before a sequence.

1. Use a stable tripod and a flat matte printed/textured target with detail in both directions, uniform lighting, manual focus, fixed exposure, and the same shot count/format you will use. A longer `Delay` (5 or 10 s) is safer; keep the same `Interval` for the series.
2. Capture one complete 4- or 16-shot series and copy the NEFs to the computer in capture order (filename order).
3. Generate the calibration file:

```sh
python3 tools/pixel_shift_merge.py calibrate /path/to/DSC_09*.NEF \
  --output "/Volumes/NIKON Z 6_2/Z62PXCAL.BIN" \
  --json calibration.json
```

- 16-shot calibration requires complete camera frame tags `1/16..16/16`; 4-shot supports tagged input or falls back to input order for untagged files.
- The tool measures displacement relative to frame 1, removes linear sequence drift, estimates the camera's px-per-D7 response, and writes integer D7 offsets. For 16 shots, integer offsets are distributed within each output phase group. Offsets are typically ±1–2 D7 units.
- Existing profiles for the other shot count are preserved.
- An error `measured positions do not match the expected pixel-shift grid` usually means wrong files/order, missing tags, or a moving scene.

4. Put `Z62PXCAL.BIN` in the card root. The camera tries `B:\Z62PXCAL.BIN` then `A:\Z62PXCAL.BIN`. The 96-byte file contains magic `PXCL`, version 1, profile mask, checksum, and int16 dx/dy offsets for 4/16-shot grids. Missing, invalid, or mismatched profiles leave the firmware defaults unchanged. Grid 0 stays zero.
5. Shoot another series with the same settings and compare the DNG/NX Studio result. Rerunning `calibrate` replaces the selected profile (absolute corrections relative to firmware defaults, not cumulative); delete `Z62PXCAL.BIN` to disable calibration.
6. Calibration only removes static per-body grid errors; it cannot remove per-frame jitter, wind, subject motion, or focus error.
