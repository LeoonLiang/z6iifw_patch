**中文** | [English](module-usage.en.md)

# 模块使用说明

本文对应 `release/Z62APP.BIN` 的发布组合：加载状态提示、竖屏 UI、解除普通录像时长限制、固化 MOV/MP4 视频方向，以及 ZRV v13 RAW 视频。该模块面向 Nikon Z 6II C 1.70；不要用于其他机型或固件版本。

刷写原生模块有死机、无法启动和数据丢失风险。先备份存储卡数据，确认电量充足，并保留可恢复的原厂 C 1.70 固件包。

## 安装与确认

1. 使用 README 安装教程安装 SD 模块加载器。
2. 将 `release/Z62APP.BIN` 复制到已加载器 SD 卡根目录，保持文件名为 `Z62APP.BIN`。不要把 `.json` 清单复制到相机。
3. 等待卡访问结束，关机后重新开机。
4. 在横屏构图下进入相机「设定」根菜单，确认显示 `hacked by imjiong` 和 `Module config: ready`。这两行仅表示模块配置服务已挂接，不代表其余功能均已逐项验证。
5. 测试各功能前先使用非重要拍摄内容，并在电脑端检查照片和视频文件。

更换或停用模块时，先等待存储卡访问结束，再关机。删除 `Z62APP.BIN` 后重新启动可停用扩展；刷回尼康官方 Z6II C 1.70 升级包可移除加载器。

## 加载状态提示

默认构建会在非竖屏配置的原厂「设定」根菜单添加加载提示和 `Module config: ready` 状态行。竖屏配置使用同一共享配置后端，但不创建第二个根菜单发布任务，所以状态行不会出现在竖屏菜单界面。

此提示用于确认默认配置服务已加载，不是录像状态、存储卡健康状况或其他插件功能的完整诊断结果。

## 竖屏 UI

将相机转为竖拍方向后，模块会旋转后屏拍摄信息和已适配的菜单，并同步部分拍摄界面的触控区域。场景图像本身不旋转；实体 MENU、回放及尚未适配的覆盖层仍保持原厂布局。i 菜单支持 4×3 布局及部分二级设置页。

验证时分别测试左转和右转竖拍，再回到横拍；检查拍摄信息、方向键/触控选择、曝光参数调整和 i 菜单。若某个覆盖层或页面未旋转，不要据此假定相机状态已改变，先退出该页面并确认基础拍摄操作。

## 解除录像时长限制

普通录像开始时，模块将录像任务和界面使用的时长状态更新为按所选存储卡容量计算的值，解除原厂普通录像 29 分 59 秒的固定上限。界面显示上限为 `999分59秒`；后台仍保留容量计算值。

若模块同时编译了 `--raw12-video` 且相机菜单中 RAW video 为开启状态，时长估算改用压缩 12bit RAW 码率：`Suppress MOV=On` 时按 ZRV 数据（含帧对齐和 PCM 音频）计算，`Suppress MOV=Off` 时再叠加原厂 MOV/MP4 码率。压缩率按目标分辨率未压缩 12bit 数据的约 58% 估算，实际会随画面变化。

存储空间、文件数量、电池和过热保护仍然有效。100/120p 等特殊录像路径不在此功能范围内。显示的可录时长是容量估算，不是对实际写入速度、连续录制时长或温度条件的保证。先用短片测试正常开始、停止、分段及回放，再逐步增加测试时长。

## 固化视频方向

普通内录 MOV/MP4 在打开新文件时读取并锁定当时机身姿态，将方向写入视频轨显示矩阵。录制期间旋转相机不会改变当前文件方向；原厂分段并打开新文件时会重新读取姿态。模块不重编码，也不旋转视频像素。

分别以横屏和竖屏录制短 MOV 与 MP4，并在电脑播放器或媒体分析工具中检查实际显示方向。方向依赖播放器读取视频轨元数据；不支持该元数据的软件可能显示为横向。分段文件应分别检查。

## RAW 视频

RAW 视频使用 `--raw12-video` 构建，将连续 RAW 帧保存为 ZRV v13 文件。推荐在相机菜单中选择 12bit，并优先使用已通过 1080p60 真机验证的 MXIC 写窗口构建（见下方步骤）；当前 `release/Z62APP.BIN` 尚未合入这个 1080p60 验证构建。同时启用录像时长扩展（`--movie`）时，剩余录制时间会按压缩 12bit RAW 码率估算，并按 `Suppress MOV` 决定是否叠加原厂 MOV 码率；若构建未包含 `--movie`，剩余时间不会据此调整。压缩率随画面变化，正式拍摄前仍应短时试录并检查文件。

### 当前验证状态

- **1080p60 12bit：已验证可用。** 在 CFexpress A 卡、`Suppress MOV=On` 下，启用 MXIC 写窗口的直接写构建已测得约 27 秒长录：1629 条记录中 1600 有效帧（约 98.2%，58.9 fps），单帧写入中位约 3.6 ms；两段约 5 秒短片分别约 59.2 fps / 59.3 fps。剩余约 1–2% 缺帧来自采集/DMA/NEF 编码时间抖动，写槽满阻塞为 0。
- **同时录制 MOV/MP4：尚未测试。** 上述 1080p60 结果是在关闭原厂 MOV/MP4 文件写入（`Suppress MOV=On`）下取得的；未验证关闭该选项后 RAW 与 MOV/MP4 同时录制的功能、总线带宽和稳定性。
- **4K RAW：尚未测试，当前不可用。** 4K30 尝试会在启动内存分配阶段失败（生成 `RVSxxx.BIN`，reason `0x3002`），不会生成 4K ZRV；当前 4 槽缓冲与可用内存池无法容纳 4K 源帧。
- **10bit：不推荐。** 10bit 存在已知性能问题；实验性快速位转换构建曾导致开始录制后预览降至约 20 fps、倒计时停滞、按键无响应。请使用 12bit。
- 早期 1080p24 / 1080p30 可使用 SD 卡录制的记录仍保留，但不等同于当前 1080p60 CFexpress 验证结论。

### 1080p60 录制步骤

1. 使用当前已验证的 MXIC 写窗口构建：`artifacts/raw12-1080p60-mxic-window-v4-trace/Z62APP.BIN`（SHA-256 `eb50c411e2b6874150d4199bd7d0d14d221ef834bfacca529389301ae8f425f1`），或按以下命令自行构建：

   ```sh
   python3 z62_extensions/tools/build.py --raw12-video \
     --raw12-video-source-trace --raw12-video-queue-trace \
     --raw12-video-direct-write --raw12-video-mxic-test \
     --raw12-video-mxic-window --raw12-card-priority 10 --raw12-card-core 2 \
     --output artifacts/raw12-1080p60-mxic-window-v4-trace/Z62APP.BIN --force
   ```

2. 在模块菜单确认 `RAW video = 12-bit`、`ZRV card = A (CFB)`、`Suppress MOV = On`。
3. 进入 1080p60 视频模式并按录像键录制；停止后 ZRV 写入 CFexpress 卡根目录。不要使用 4K 模式尝试 RAW 录制。
4. 使用下方转换器或 `tools/zrv_to_dng.py` 检查 DNG/音频；首次使用先短录并确认文件与丢帧统计。

### ZRV 文件与位深

ZRV v13 是相机写出的连续 RAW 容器，不是 DNG，也不是可直接播放的视频。它保留帧记录、时间/写入诊断信息以及可选的音频和白平衡元数据。相机菜单可选择 OFF、12bit 或 10bit；10bit 是先把采集到的 12bit RAW 样本右移两位，再交给原厂 12bit NEF 无损压缩路径，并非传感器原生 10bit 读出。v13 头部的有效位深字段用于让转码器按 10bit 或 12bit 解释数据范围。

### 使用 Rust 版本 `zrv_converter` 转码

`zrv_converter/` 提供共享转换库、命令行程序 `zrv-converter` 和 egui 图形界面 `zrv-converter-gui`，不依赖 Python。它将 ZRV v13 解码为未压缩 Bayer DNG 序列，支持 12bit／10bit、逐帧白平衡元数据、WAV 音频导出和丢帧补偿；不会直接生成 MOV/MP4，也不会对画面做去马赛克或自动白平衡校正。

#### 获取与启动

在项目 GitHub Release 提供的转换器附件中，按电脑选择 Windows x86_64、macOS Intel x86_64 或 macOS Apple Silicon arm64 压缩包。解压后包含 CLI、GUI、中文说明及色彩配置文件。Windows 运行 `zrv-converter-gui.exe`；macOS 在解压目录运行 `./zrv-converter-gui`。当前发布包未签名或公证。

也可从源码编译，在仓库根目录运行：

```sh
cd zrv_converter
cargo build --release --features gui --bins
./target/release/zrv-converter-gui
```

两个程序生成在 `zrv_converter/target/release/`；Windows 文件名带 `.exe`。详细编译及发布说明见 [Rust 转换器 README](../zrv_converter/README.md)。

#### 图形界面

1. 选择输入的 ZRV 文件。
2. 选择 DNG 输出文件名前缀，例如新建输出目录中的 `frames.dng`，实际生成 `frames-0001.dng` 等文件。
3. 如需音频，在「音频 WAV」中选择输出路径；未选择时不导出音频。
4. 选择「丢帧处理」：默认「复制上一帧」，也可选择「跳过」。按需设置色彩配置、帧数限制及覆盖选项。
5. 点击「开始转换」，完成后查看丢帧数量和比例、补帧、跳过及源数据重复统计，再将 DNG 序列导入支持 RAW 的软件处理。

只需检查文件时，选择输入后点击「仅分析丢帧 / 重复帧」，无需选择输出路径。CLI 对应命令为 `./zrv-converter /path/to/Z62V000.ZRV --probe`。转换报告区分全片与本次转换范围；设置帧数上限后，本次范围截至最后输出的原始帧号。重复数据不直接计为已确认丢帧，详细字段见 [转换器统计说明](../zrv_converter/README.md#丢帧与重复帧分析)。

#### 命令行

以下命令在解压目录执行；Windows PowerShell 将 `./zrv-converter` 换为 `.\zrv-converter.exe`。

```sh
# 转换 DNG，并导出音频；默认复制上一帧补偿丢帧
./zrv-converter /path/to/Z62V000.ZRV \
  --output /path/to/output/frames.dng --wav /path/to/output/audio.wav

# 跳过缺帧
./zrv-converter /path/to/Z62V000.ZRV \
  --output /path/to/output/frames.dng --dropped-frames skip

# 小样本转换：最多输出 100 幅 DNG（包含补帧）
./zrv-converter /path/to/Z62V000.ZRV \
  --output /path/to/output/frames.dng --limit 100

# 仅导出音频
./zrv-converter /path/to/Z62V000.ZRV --wav /path/to/output/audio.wav
```

默认色彩配置嵌入程序，无需另行选择。`--color-profile PATH` 可指定配置 JSON，`--black-level N` 可覆盖黑电平，`--force` 允许覆盖同名输出。ZRV 中的白平衡增益会用于各帧 DNG 的 `AsShotNeutral`；没有白平衡记录时使用配置中的默认值。

丢帧补偿依据 ZRV 的缺帧记录：`--dropped-frames duplicate-previous`（默认）复制最近有效帧的像素和白平衡，支持连续缺帧及末尾缺帧，不进行运动插值。开头没有上一帧的缺帧会跳过；全片没有有效帧时不输出 DNG。`skip` 模式不补帧，文件名保留原始帧号间隙。CLI 的 JSON 报告包含输出总帧数、补帧数、开头缺帧数及文件哈希。

WAV 始终按完整录制时间轴导出，不随 `--limit` 或跳过模式缩短。若把跳过模式的 DNG 当成无间隙序列播放，画面时长会缩短；开头缺帧也需要按原始帧号对齐音频。建议先转换少量帧检查颜色和位深，再导出完整序列。

### 使用 `zrv_to_dng.py` 转码

`tools/zrv_to_dng.py` 将 ZRV v13 逐帧拆解、解码并写为未压缩 DNG 序列。每个 DNG 保存一幅 Bayer RAW 图像；工具不会把序列重新编码成 MOV，也不会对 RAW 做降噪、去马赛克、色彩渲染或自动白平衡校正。应在支持 RAW/DNG 的软件中继续处理这些文件。

在仓库根目录运行 Python 参考实现：

```sh
python3 tools/zrv_to_dng.py /path/to/Z62V000.ZRV --output /path/to/frames.dng
```

输出将采用 `frames-0001.dng`、`frames-0002.dng` 这样的序号文件名。输出路径指定的是文件名前缀；建议先创建独立输出目录，确保磁盘空间足够，并避免与已有帧文件重名。加 `--limit N` 可只转换前 N 个有效帧，适合先做小样本检查；加 `--force` 才会覆盖已存在的同名 DNG。

转码器默认读取 `tools/z62_liveview_color_profile.json`，并在报告中记录输入哈希、帧序号、位深、色彩配置和每帧输出哈希。可以通过 `--color-profile PATH` 指定其他兼容的色彩配置；用 `--black-level N` 按 DNG 输出码值覆盖黑电平。10bit 输出使用 `WhiteLevel=1023`，并将默认 12bit 黑电平按位深缩放；12bit 输出使用对应的 12bit 范围。没有 ZRV 白平衡记录时使用色彩配置中的默认值；存在开录初始白平衡及逐帧更新记录时，转码器将其映射到对应帧的 DNG `AsShotNeutral`。这只是写入 RAW 元数据，最终颜色仍由 RAW 解码器和色彩配置决定。

可选参数：

```text
--output PATH          DNG 文件名前缀和输出位置
--wav PATH             另行导出容器中的立体声 PCM 音频 WAV
--color-profile PATH   指定 DNG 色彩配置 JSON，默认使用 tools/z62_liveview_color_profile.json
--black-level N        覆盖输出 DNG 黑电平
--limit N              限制转换的有效帧数，0 表示不限制
--force                允许覆盖目标文件
```

只导出 WAV 时可省略 `--output`；若同时转 DNG 和导出音频，则同时提供两项。WAV 通过同一容器解析流程导出，缺失的音频样本以静音补齐。ZRV 中没有完整 PCM 负载时会报错。

脚本拒绝非 v13、损坏的记录、未知位深和超出所声明白电平的帧。若转码中断，检查终端错误和已生成帧，不要将部分输出当成完整序列。若颜色不正确，先确认使用了匹配机型/RAW 路径的色彩配置，并在 RAW 软件中检查 CFA、黑电平、白电平和 `AsShotNeutral`；转码器不会自动保证所有软件的渲染一致。

### WAV 音频示例

```sh
python3 tools/zrv_to_dng.py /path/to/Z62V000.ZRV \
  --output /tmp/zrv-frames.dng \
  --wav /tmp/Z62V000.wav
```

### RST 诊断文件

若录制时另有生成 RST 跟踪文件，可单独分析或与 ZRV 配对：

```sh
python3 tools/analyze_zrv_source.py /path/to/Z62V000.RST
python3 tools/analyze_zrv_source.py /path/to/Z62V000.ZRV /path/to/Z62V000.RST
```

RST 用于诊断采集和写入行为，不是转码输入；普通 ZRV 转 DNG 不需要 RST。启用写速基准或录像期队列跟踪会写入诊断数据，使用前应阅读对应构建说明和模块生成的上机提示。
