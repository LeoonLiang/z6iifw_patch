# 构建与发布指南

本文说明如何按功能组合构建一个 Z6II C 1.70 SD 原生模块，以及如何构建加载器升级包和整理 GitHub Releases 附件。

> [!WARNING]
> 构建成功只说明代码、格式和签名校验通过，不等于真机功能或稳定性通过。当前模块仍有[研究文档](research.md)中列出的已知问题。不要为其他机型或其他固件版本直接修改目标名称后刷入。

## 1. 构建产物

| 产物 | 构建入口 | 需要的额外输入 |
| --- | --- | --- |
| 可配置 SD 模块 `Z62APP.BIN` | `z62_extensions/tools/build.py` | 无 |
| 固定加载器升级包 `Z6_2_0170_loader.bin` | `tools/build_loader_firmware.py` | 官方 C 1.70 更新包，无 K8 输入 |
| 从源码重建加载器升级包 | `z62_extensions/tools/build_package.py` | 官方 C 1.70 更新包、解密表、K8 |
| 双端实验加载器升级包 | `z62_extensions/tools/build_package.py --dual` | 官方 C 1.70 更新包、解密表、K8 |
| 单独的加载器主模块 | `z62_extensions/tools/build_host.py` | 从官方更新包解出的原始主模块 |
| 副端加载器主模块 | `z62_extensions/tools/build_slave.py` | 从官方更新包解出的原始副模块 |
| 副端可重定位模块 `Z62SLV.BIN` | `z62_extensions/tools/module.py --slave` | 无 |

`build.py` 每次只生成一个 `Z62APP.BIN` 和一个同名 `.json` 配置清单。切换功能时使用 `--force` 替换这两个文件，不再为 LCD-only、movie-only、diagnostics 等配置保留独立预编译副本。

只修改 `plugins/` 中的模块代码或功能组合时，通常只需替换 SD 卡根目录的 `Z62APP.BIN`，不必重刷加载器。只有修改 `host/`、加载 ABI 或宿主地址映射时才需要重建升级包。

## 2. 环境准备

需要以下工具：

- Python 3 和 NumPy；
- 支持 ARM Thumb 的 Clang；
- GNU `arm-none-eabi-ld`；
- LLVM `llvm-objcopy` 和 `llvm-nm`（构建宿主时使用）；
- Git（获取源码）和 `zip`（仅发布打包时使用）。

NumPy 只用于固件解密和升级包构建；仅构建 SD 模块不需要它。

### macOS / Homebrew

```sh
brew install python llvm arm-none-eabi-binutils
export PATH="$PATH:$(brew --prefix llvm)/bin"

python3 -m venv .venv
source .venv/bin/activate
python -m pip install numpy
```

Homebrew LLVM 是 keg-only，`llvm-objcopy`、`llvm-nm` 默认可能不在 `PATH` 中，因此建议执行上面的 `export`。该环境变量只对当前终端有效；新开终端后需要重新执行，并重新激活虚拟环境。

这里刻意把 LLVM 目录追加到 `PATH` **末尾**，以保留系统 Clang。当前候选版已使用 Apple Clang 17 构建；Homebrew Clang 23 会对固定宽度多语言字符串数组触发 `-Wunterminated-string-initialization`，并因构建参数中的 `-Werror` 而停止。不要为了消除错误而随意扩大这些固定宽度数组。

其他操作系统安装同名工具即可，建议先使用 Clang 17 这一已验证版本。构建脚本会在 `PATH` 中查找工具；Apple Silicon Homebrew 的构建脚本还会检查 `/opt/homebrew/opt/llvm/bin`，但不要依赖这一回退路径完成全部构建。

### 检查工具

在仓库根目录执行：

```sh
python --version
python -c "import numpy; print(numpy.__version__)"
clang --version
arm-none-eabi-ld --version
llvm-objcopy --version
llvm-nm --version
```

记录这些版本，并在发布候选版时随测试结果保存。不同编译器版本可能生成不同但同样有效的机器码，因此不能仅凭 SHA-256 不同就判断构建损坏。

## 3. 选择功能并构建 SD 模块

### 功能参数

| 参数 | 功能 | 依赖 |
| --- | --- | --- |
| `--portrait` | LCD 拍摄信息、触控和已适配菜单的竖屏路径 | 无 |
| `--evf` | 实验性 EVF 竖屏拍摄信息 | 自动启用 `--portrait` |
| `--waveform` | 照片和视频模式的 LCD [实时亮度波形图](waveform.md)；照片和视频模式另含[画幅辅助线](framing-guide.md)（1:1、4:3、2:1、2.35:1、3:1） | 保留默认配置菜单，以便切换 Show / Wave 与 Framing guide |
| `--movie` | 实验性普通录像时长扩展 | 无，可独立构建 |
| `--video-rotation` | 普通内录 MOV/MP4 开档锁姿并写入视频轨方向矩阵 | 无，可独立构建 |
| `--raw12-video` | 连续 RAW 视频，默认使用 ZRV v13、音频、preview-ring、十槽裁剪区复制和 class-pool 槽缓冲 | 无需另加 ZRV13、音频或 preview-ring 子选项；`--raw12-video-generic-pool` 可回退通用池；真机稳定性以对应测试结果为准 |
| `--raw12-video-source-trace` | 将默认采集的内存 source trace 导出到单独 RST 文件 | 只控制是否落盘，不控制 trace 采集；write-bench 和 queue-trace 依赖此选项 |
| `--raw12-video-write-bench` | 停止并关闭每段 ZRV 后测试 256 KiB / 2 MiB 写入并把结果写入 RST | 需要 `--raw12-video-source-trace`；基准写入会产生测试数据 |
| `--raw12-video-queue-trace` | 记录每帧 ZRV 写入前后的 ready/writing 槽数量 | 需要 `--raw12-video-source-trace` |
| `--raw12-video-write-chunk {1048576,2097152,4194304}` | 限制 RAW 视频单次文件写入调用的最大字节数 | 只与 `--raw12-video` 一起使用，默认 2 MiB |
| `--raw12-video-direct-write` | 用直接加锁写接口 `0x104739c9` 替代文件服务 `0x105c17e5` | 只与 `--raw12-video` 一起使用；真机空闲基准约 88 MB/s |
| `--raw12-video-coalesce-gaps` | 将缺帧占位页放入输出槽预留前缀，与下一帧合并为一次文件服务写调用 | 只与 `--raw12-video` 一起使用；默认关闭，尚未真机验证 |
| `--raw12-video-10bit` | 测试用：录制前把 12bit 样本右移 2 位（快速批量位操作）按 10-bit 压缩 | 只与 `--raw12-video` 一起使用；覆盖菜单并写入 `header[15]=10`，尚未真机验证 |
| `--raw12-video-mxic-window` | 测试用：Z7II 式在 NVMe 写提交前后清零/恢复 `0x20012618` 并校验模式见证字 | 只与 `--raw12-video` 一起使用；建议同时加 `--raw12-video-mxic-test` 写诊断页；尚未真机验证 |
| `--raw12-video-wide-dma` | 测试用：把裁剪区按 30400×108 的宽行连续跨度交给 raster DMA，抽样校验失败或超时则自动回退原 2880×1080 裁剪复制 | 只与 `--raw12-video` 一起使用；状态写入 RST 扩展字 `dma_wide.ok/failed`；真机已确认无提速，不建议启用 |
| `--raw12-video-advance2` | 测试用：复制期间 preview frontend 最多前进 2 格时，若裁剪区源采样未变且几何校验通过则放行 | 只与 `--raw12-video` 一起使用；4 槽环在第 3 次前进才复用源槽；尚未真机验证 |
| `--raw12-video-direct-idmac` | 测试用：采集 worker 直接写空闲 IDMAC **channel 0** 寄存器（`0x20070010/14..30`）并在副本抽样校验通过时跳过原厂 raster 消息任务（原厂使用 channel 1），失败自动回退原路径 | 只与 `--raw12-video` 一起使用；不调用 `0x102de400/0x102de454` 资源门控；状态写入 `trace.dma_direct`（含 last_error）、`trace.raster_ctx` 与 `dma_diag_flags` bit5–7；尚未真机验证 |
| `--raw12-hook-core {1,2}` | 采集 worker 任务核心（默认 1） | 需要 `--raw12-video` 或 `--write-zrv-bench`；默认与 card writer（core 2）分离 |
| `--raw12-hook-priority N` | 覆盖采集 worker 任务优先级（0 保持模板值；当前 C1.70 模板 0x10005/AUTOOP 为 12） | 数值越小优先级越高；需 `--raw12-video` 或 `--write-zrv-bench` |
| `--raw12-card-priority N` | 覆盖 card writer 任务优先级（0 保持模板值） | 需 `--raw12-video` 或 `--write-zrv-bench` |
| `--raw12-card-core {1,2}` | card writer 任务核心（默认 1；已验证构建用 2） | 需 `--raw12-video` 或 `--write-zrv-bench` |
| `--raw12-video-mxic-test` | 只读记录 RAW 写卡时 MXIC 寄存器状态 | 只与 `--raw12-video` 一起使用，不修改 MXIC |
| `--raw12-video-hplus-table` | 只读快照候选 H+ 模式表及其配置块 | 需要 `--raw12-video` 和 `--raw12-video-mxic-test` |
| `--nef-dump` | 正常拍摄 NEF 后导出原厂预设、码表、LUT、完成状态、寄存器及完整封装上下文候选 | 只读诊断，不启动自定义压缩；等待上限 600 秒；上下文扫描尚待真机验收 |
| `--write-bench` | 分别以 256 KiB、1 MiB、4 MiB 写调用测试 64 MiB，缓存维护固定为 256 KiB | 无；QEMU 三份内容已逐字节校验；不采集 RAW；真机待验证 |
| `--write-bench-4k24` | 按 4K24 满帧跨度测试 2 MiB、4 MiB、8 MiB 和整帧 12,443,648 B 单次写入，每档 8 帧 | 隐含 `--write-bench`；QEMU 四份内容已逐字节校验；真机 A 卷 CFB 四档写入通过，4K24 RAW 实拍仍未验证 |
| `--write-latency-bench` | 写入延迟分布基准：256 KiB–8 MiB 突发写、2 MiB 29.97 fps 定速写，记录每次写/缓存/打开/关闭耗时和长尾直方图 | 独立于 `--write-bench`/`--write-bench-4k24`；QEMU 内容和状态校验通过；真机待验证 |
| `--write-zrv-bench` | 空闲状态按 ZRV 1.5 MiB 帧与 4 KiB 占位模式测试 A 卷写入，输出 `WZBxxx.BIN`/`WZSxxx.BIN` | 独立基准；约 1.2 GB 测试数据 |
| `--write-zrv-bench-video` | 普通录像进行中运行 ZRV 模式写入基准 | 隐含 `--write-zrv-bench`；约 445 MB 测试数据 |
| `--write-zrv-bench-direct` | 用直接加锁写接口 `0x104739c9` 替代文件服务运行 ZRV 基准 | 需配合 `--write-zrv-bench` 或 `--write-zrv-bench-video` |
| `--write-zrv-bench-dual` | 普通录像期间两任务并发运行直接写（`WZD`）与文件服务写（`WZF`），状态写 `WDSxxx.BIN` | 隐含 `--write-zrv-bench-video`；每路 240×1,900,000 B，约 912 MB；尚未真机验证 |
| `--write-bench-volume {auto,A,B}` | 限制基准输出卷；延迟/4K24 模式 `auto` 先 A 后 B，标准模式先 B 后 A，日志记录实际卷 | 只能与写速基准选项一起使用，默认 `auto` |
| `--focus-probe` | 对焦属性和原生绘制诊断，生成 `FOCUSPROP.BIN` | 自动启用 `--portrait` |
| `--pixel-shift-probe` | 独立只读 BodyVR/拍照属性探针，采样 10 次并写 `PSPxxx.BIN` | 独立构建，不能与其它功能组合；不发移动命令、不拍 NEF |
| `--pixel-shift-probe-safe` | 同上的排障版：不发送 BodyVR F040、不写 VR 内存 | 独立构建，与 `--pixel-shift-probe`/`--pixel-shift-move-probe` 互斥 |
| `--pixel-shift-move-probe` | 移动/准备探针：基线 F040、D7 移动、回中、D2 恢复正常 VR、设置并恢复 14-bit 未压缩/静音属性、上下文恢复 | 独立构建，互斥；会短暂移动机身防抖机构并临时修改属性，尚未真机验证 |
| `--pixel-shift-capture-probe` | 单张拍摄探针：设置 14-bit 未压缩/静音，调用 Z6II 原厂释放函数拍一张 NEF，恢复属性并写报告 | 独立构建，互斥；会触发一次快门并写 NEF，尚未真机验证 |
| `--pixel-shift-sequence-probe` | 四张序列探针：设置 14-bit 未压缩/静音，D7 四角移动并各拍一张 NEF，回中、D2 恢复、恢复属性 | 独立构建，互斥；会移动传感器并拍四张 NEF，尚未真机验证 |
| `--no-loaded-indicator` | 关闭非竖屏配置服务中的 `hacked by imjiong` 设定菜单行 | 默认开启 |
| `--no-module-config` | 关闭非竖屏配置服务菜单行/初始化；SDK 配置读写 API 仍可由其他功能使用 | 默认开启 |
| `--output PATH` | 指定模块输出路径 | 默认 `artifacts/Z62APP.BIN` |
| `--force` | 替换旧模块及其配置清单 | 切换配置时显式指定 |

当前 1080p60 12-bit RAW 已验证构建命令（MXIC 写窗口 + 直接写）：

```sh
python3 z62_extensions/tools/build.py --raw12-video \
  --raw12-video-source-trace --raw12-video-queue-trace \
  --raw12-video-direct-write --raw12-video-mxic-test \
  --raw12-video-mxic-window --raw12-card-priority 10 --raw12-card-core 2 \
  --output artifacts/raw12-1080p60-mxic-window-v4-trace/Z62APP.BIN --force
```

该配置在 CFexpress A 卡、`Suppress MOV=On` 下验证了 1080p60（约 59 fps、98% 有效帧）；同时录制 MOV/MP4 未测试，4K RAW 未测试且当前会因内存分配失败（`RVS` reason `0x3002`）。

1080p100p worker 调度与 DMA 优化测试构建（尚未真机验证）：

```sh
python3 z62_extensions/tools/build.py --raw12-video \
  --raw12-video-source-trace --raw12-video-queue-trace \
  --raw12-video-direct-write --raw12-video-mxic-test \
  --raw12-video-mxic-window --raw12-card-priority 10 --raw12-card-core 2 \
  --raw12-hook-priority 8 --raw12-hook-core 1 --raw12-video-wide-dma \
  --output artifacts/raw12-1080p100p-worker-dma/Z62APP.BIN --force
```

任务模板 `0x10005`（`AUTOOP`）的默认值为 core 1、priority 12；`--raw12-hook-priority 30` 是降低优先级。新构建增加：worker 维护任务（MOV sink 配置刷新 + EI 增益更新）从每轮改为 5 ms 节流；高帧率录制且已有待处理帧时跳过轮询休眠；宽行连续 DMA 复制（30400 字节×108 行，覆盖完整 3040 pitch 行）带抽样校验与安全复制回退，成功时 NEF 输入指针改为槽首 + 96 字节。RST source trace 自 v18 起追加 `dma_lock_ticks`、`dma_callback_tick`、`dma_queue_state`、`dma_diag_flags`，v22 起（带 queue trace 为 v24，记录 368 字节；无 queue v22/v23 为 360 字节）再追加 `dma_post_tick`、`dma_hw_before`、`dma_hw_change_tick`、`dma_hw_change_regs`、`dma_hw_done_tick`、`dma_hw_done_regs`，在等待循环中采样 IDMAC `0x20070010/0x20070050` 状态，用于区分 raster 排队、硬件复制和 worker 调度延迟；扩展区 words 51..57 仍写入 `RHT1` 魔数、模板/实际 core 与 priority、wide DMA 成功/失败计数，`tools/analyze_zrv_source.py` 输出 `trace.hook_task`、`trace.dma_wide` 以及每帧 `dma_lock_us`、`dma_post_us`、`dma_post_to_hw_change_us`、`dma_hw_busy_us`、`dma_hw_done_to_callback_us`、`dma_callback_us`、`dma_wake_lag_us`、原始寄存器字等字段。`--raw12-video-advance2` 可测试允许 frontend 前进 2 格的放行条件；源采样改为裁剪区 3 行×2 列共 6 个 64 字节点。

共享配置 API 是模块的默认配置后端。其他模块可包含 `sdk/user_config.h`，用 `z62_user_config_get(key, fallback)` 读取、`z62_user_config_set(key, value)` 写入 512 个持久化键值；批量写入可用 `z62_user_config_set_many(keys, values, count)`。键由模块自行分配且必须非零，配置记录优先读取 SD 卷 `B:\Z62MOD.CFG`，不存在或不可用时回退 `A:\Z62MOD.CFG`；写入优先已加载的卷，失败再回退另一卷。仅插入 CFB（A 卷）时配置仍可保存，不会导致 EI、ZRV card 等菜单项“点了没反应”。配置包含版本与校验。竖屏 UI 的设置也使用此后端，并使用 `0x5a620000` 起始的保留键区；不读取或迁移旧 `Z62APP.CFG`。`Z62_USER_CONFIG_OK` 表示写入成功，零键、槽位不足和文件写入错误返回非成功值。

默认非竖屏构建在原厂「设定」根菜单挂入 `hacked by imjiong` 与 `Module config: ready` 状态行。竖屏构建复用相同 API/文件，但不再创建第二个菜单发布任务，避免和竖屏根菜单争用；因此竖屏组合不显示这两行状态提示。`--no-module-config` 关闭服务菜单入口/初始化，SDK 读写 API 仍可用于其他功能。持久化行为和相机菜单显示仍需真机验证。

默认开启共享配置服务，因此无需附加功能参数也能构建默认模块；使用 `--no-module-config` 时需至少选择一个其他功能。`--evf` 或 `--focus-probe` 自动包含竖屏依赖，但不会自动包含录像功能。`--raw12-video` 是连续 RAW 录像的唯一构建入口，固定包含 ZRV v13、音频、preview-ring、十槽裁剪区复制与 class-pool 槽缓冲；source/copy 采样 hash 不一致默认只记录诊断并在 source_valid/source_unchanged 通过时放行（`--raw12-video-hash-strict` 可恢复严格丢弃）；source trace 始终在内存中采集，只有 `--raw12-video-source-trace` 才导出 RST。已移除单帧 RAW12、采集 DMA 和自定义 RAW 压缩研究模式的构建开关。`--video-rotation` 独立于 `--movie` 和 `--portrait`，只负责视频文件方向元数据。旧版自制直方图/水平仪已确认不兼容，不提供构建开关。

RAW 配置的二级菜单提供 4 行：`Off`、`12-bit`、`ZRV card: ...`、`Suppress MOV: ...`。其中 `ZRV card` 和 `Suppress MOV` 会进入独立的原生三级子菜单：ZRV card 提供 `Auto`、`A (CFB)`、`B (SD)` 三项，Suppress MOV 提供 `Off`、`On` 两项；选中后返回 RAW 页面并更新父行标签，返回键回到 RAW 页面。10-bit 选项已从菜单移除，RAW 采集固定为 12-bit；此前 10-bit 只是在私有采集副本上由 CPU 右移 2 位再交给原厂 12bit NEF 无损压缩，性能过慢，且当前未找到 EXPEED 6 硬件加速转 10bit 或原生 10bit RAW 读取路径。ZRV v13 的 `header[7]` 始终表示 12bit NEF 码流，`header[15]` 记录有效位深 12；旧配置里残留的 10-bit 键值会被写入 12bit 并被采集启动逻辑忽略。若后续找到硬件 10-bit 路径，再将位数选择移到三级菜单。

`ZRV card` 切换 ZRV 文件写入位置（配置键 `0x5a620102`）：Auto 保持旧行为（先 A 后 B），A (CFB)/B (SD) 为只写指定卷；修改在下一段录像生效。`Suppress MOV` 是实验项（配置键 `0x5a620103`，默认 Off），仅在 RAW 视频启用时隐藏原厂 MOV/MP4 文件写入以消除同卡并发写；它通过替换原厂电影文件回调表 `0xC1F2D598` 的 open/write/seek/flush/close 回调实现，关闭时完全透传。启用后原厂录像状态机继续运行但不会生成 MOV 文件；若 ZRV 启动失败可能同时没有 MOV 文件，因此默认关闭并需真机确认。

```sh
python3 tools/zrv_to_dng.py Z62V000.ZRV --output frame.dng
```

转换器只接受 v13。10bit DNG 使用 `WhiteLevel=1023`，默认 LiveView 配置的黑电平按位深右移（252→63）；12bit 为黑电平 252、白电平 4095。`--black-level` 按输出码值覆盖黑电平。`tools/z62_canoe_color_profile.json` 的 12bit 黑电平 63 已由真机反馈确认不准确，不适用于 LiveView/ZRV，不要用该值转换 ZRV。当前 RAW 菜单已移除 10-bit 选项，采集固定为 12-bit；转换器仍可读取旧的 10bit ZRV 文件，但机内 10bit 连续录制不再提供。

三档写速基准不采集 RAW，只在非录像状态执行：

```sh
python3 z62_extensions/tools/build.py --write-bench \
  --output artifacts/write-bench-camera/Z62APP.BIN --force
# 需要强制某个逻辑卷时，额外加入 --write-bench-volume A 或 B
```

备份并替换卡上的 `Z62APP.BIN`，确保至少有 256 MiB 可用空间，保持非录像状态启动并等待约 25 秒。每轮生成 `BENCH000–002.BIN`（各 64 MiB，共 192 MiB）及对应的 `B12S000–002.BIN`；最后一份状态头 `data[18]` 应为 3、`data[2]` 应为 0。若相机开始录像，基准会停止并关闭当前文件。测试后恢复正式模块，取回三份状态文件供分析；旧数据不会被覆盖，重复测试前自行清理不再需要的 `BENCH*.BIN`。状态布局和速度换算见[研究笔记](research-notes.md#相机文件系统写速基准)。QEMU 内容校验不代表真机数据已读回校验，也不代表模拟器速度适用于真实介质。

### 4K24 帧跨度写入基准（试验 4K24 RAW 可行性）

4K24 12-bit 满幅帧为 `3840×2160×12/8 = 12,441,600` 字节，按 ZRV v13 的 64 字节帧头和 4 KiB 对齐，最大单帧跨度为 `12,443,648` 字节；24 fps 需要 **298.648 MB/s**（写入含帧头和填充）。该基准不采集 RAW，只验证相机文件服务对 4K24 帧跨度、不同单次写大小的接受程度和持续吞吐：

```sh
python3 z62_extensions/tools/build.py --write-bench --write-bench-4k24 \
  --write-bench-volume A --output artifacts/write-bench-4k24/Z62APP.BIN --force
```

分配 `12,443,648 + 63` 字节并按固定图案填充；四档依次使用 **2 MiB、4 MiB、8 MiB 和整帧 12,443,648 B** 作为单次写调用上限。每档写入 8 个 12,443,648 字节的完整帧跨度（每档 94.94 MiB，四档共约 **379.75 MiB**，请预留至少 400 MiB 可用空间）。每档每个写块先执行与该块等长的缓存维护，再调用文件写接口，以匹配 `raw12_export_write()` 的实际行为。差异会在单档写/关闭失败后继续测试后续档位，并逐档写出状态；若写入卷打不开则停止。

上机时备份并替换卡根 `Z62APP.BIN`，保持非录像状态启动并等待约 45 秒（等待时间取决于实际卡速；基准不会修改相机设置）。每次运行生成 4 个 `BENCHxxx.BIN`（各 99,549,184 字节）及 4 个 `B12Sxxx.BIN`（各 384 字节）；文件名从卡上未占用的编号开始，通常为 `000–003`，重复测试前可清理旧的 `BENCH*.BIN`/`B12S*.BIN`。若开始录像，基准以阶段 5 停止当前档并关闭文件。取回 `B12Sxxx.BIN` 后用以下命令分析：

```sh
python3 tools/analyze_write_bench.py B12S003.BIN
```

阶段 0 表示所有档位完成，1=分配失败、2=打开失败、3=写入失败、4=关闭失败、5=被录像打断。每档记录写块大小、写返回码、关闭返回码、实际字节数、实际卷、数据/缓存/写调用 ticks、调用次数和开始/结束 ticks；速度换算为 `实际字节数 × 48,000,000 / data_ticks / 1,000,000` MB/s，按 4K24 满帧跨度换算的等效帧率为 `实际字节数 × 48,000,000 / data_ticks / 12,443,648`。`equiv_fps ≥ 24`（或速度 ≥ 298.648 MB/s）才说明最坏情况未压缩 4K24 的写路径有余量；若只有较慢档失败或速度低于该值，可结合 NEF 实际压缩率（1080p 样片约 55–58%）另行估算，但不能把基准结果等同于 4K24 RAW 采集、DMA、NEF 压缩或排队已经可用。完整状态字段和 QEMU 结果见[研究笔记](research-notes.md#4k24-帧跨度写入基准)。

> [!NOTE]
> QEMU 验证只覆盖逻辑和文件内容一致性，其速度数字不能外推到真机或具体存储卡。真机 A 卷 CFB 已实测接受 2/4/8 MiB 和整帧 12,443,648 B 单次写，持续写速度最高约 **248 MB/s**（满幅 4K24 等效约 19.9 fps），低于未压缩满幅 4K24 所需的 298.648 MB/s；压缩后的 4K 帧若不超过满幅约 83% 则带宽有余量，但实际 NEF 压缩率及 4K24 RAW 采集链仍未验证。

### 写入延迟与长尾分布基准

该基准用于定位 1080p RAW 偶发写入长尾（此前样片出现过 123/131 ms 长尾导致缺帧）。文件写接口 `0x105c17e5` 内部同步无限等待，不存在超时/取消入口，因此不能安全地“中途掐断”一次正在进行的长写；本模块改为测量各组成部分和长尾分布：

```sh
python3 z62_extensions/tools/build.py --write-latency-bench \
  --write-bench-volume A --output artifacts/write-latency-bench/Z62APP.BIN --force
```

不采集 RAW，保持非录像状态启动后自动执行（等待约 5 秒开始，全程通常 5–20 秒）。共写入约 **320 MiB**，请预留至少 340 MiB 可用空间；每档使用独立文件 `LATxxx.BIN`，每档后写状态快照 `L12Sxxx.BIN`（每份 3,264 字节，通常生成 000–006）。七档设置：

| 档位 | 模式 | 单次写块 | 次数 | 数据量 |
| --- | --- | ---: | ---: | ---: |
| 0 | 突发 | 256 KiB | 64 | 16 MiB |
| 1 | 突发 | 512 KiB | 32 | 16 MiB |
| 2 | 突发 | 1 MiB | 32 | 32 MiB |
| 3 | 突发 | 2 MiB | 64 | 128 MiB |
| 4 | 突发 | 4 MiB | 8 | 32 MiB |
| 5 | 突发 | 8 MiB | 4 | 32 MiB |
| 6 | 29.97 fps 定速 | 2 MiB | 32 | 64 MiB |

定速档按一个 29.97 fps 帧周期（48 MHz 下 1,601,600 ticks，约 33.367 ms）发起一次 2 MiB 写，统计超过帧周期的次数和最大迟到时间。每档分别记录打开、关闭、缓存维护和文件写调用耗时，每次写调用耗时同时写入 12 个延迟区间直方图（0.25/0.5/1/2/5/10/20/50/100/200/500 ms 为分界）和最多 64 个原始耗时样本。若开始录像，以阶段 5 中止当前档并写状态。

取回最新的 `L12Sxxx.BIN` 后分析：

```sh
python3 tools/analyze_write_bench.py L12S006.BIN
python3 tools/analyze_write_bench.py L12S006.BIN --calls   # 额外列出每次写耗时（毫秒）
```

解析器自动识别旧的 `B12S`（v2/v3）和新的 `L12S`（v1）状态格式。新格式头 `data[0]=0x4232314C`、`data[1]=1`、`data[2]` 阶段、`data[3]` 成功档数、`data[4]` 失败档数、`data[5]=7`、`data[6]=64`（最多保存调用数）、`data[7]=48`（每档记录字数）、`data[8]=48,000,000`、`data[10]` 请求卷、`data[11..16]` 总计字节/调用/缓存/写耗时、`data[17..18]` 起止 ticks、`data[19]=1,601,600` 定速周期。每档记录 48 字：`0` 档索引、`1` 模式（0 突发/1 定速）、`2` 写块字节、`3` 计划次数、`4` 实际次数、`5` 写入字节、`6` 卷、`7` 打开返回/句柄、`8` 打开 ticks、`9` 关闭返回、`10` 关闭 ticks、`11` 数据墙钟 ticks（含定速等待）、`12` 写调用总 ticks、`13` 缓存维护总 ticks、`14` 最小写 ticks、`15` 最大写 ticks、`16` 最大写调用序号、`17` 首次写 ticks、`18` 写调用数、`19` 缓存调用数、`20` 定速周期、`21` 超期次数、`22` 最大迟到 ticks、`23` 总 ticks、`24` 开始 tick、`25` 结束 tick、`26` 最大缓存 ticks、`27` 最大缓存序号、`28` 写返回码、`32..43` 12 个直方图计数。记录区之后是 `7×64` 个 u32 的逐次写调用 ticks，全零表示未使用。

真机 A 卷 CFExpress 七档全部成功：2 MiB 突发平均 10.209 ms、中位 6.344 ms、最大 37.806 ms；2 MiB 定速 29.97 fps 的 32 次调用最大 20.788 ms、无周期超期；缓存维护单次最大 4.546 ms，打开/关闭分别不超过 4.7/23 ms。独立空闲基准没有复现此前录像中的 123/131 ms 长尾，推测与录像期原厂 MOV 并发写同一卷或较少见的后台刷新/控制器竞争有关。完整结果见[研究笔记](research-notes.md#写入延迟与长尾分布基准)。

### 像素位移 BodyVR 只读探针

```sh
python3 z62_extensions/tools/build.py --pixel-shift-probe \
  --output artifacts/pixel-shift-probe-v1/Z62APP.BIN --force
```

排障用安全构建不发送 F040、不写任何 VR 内存，也不查询 VR 模式能力，只读属性/内存快照并写报告（样本 `vr_status=0x202`）：

```sh
python3 z62_extensions/tools/build.py --pixel-shift-probe-safe \
  --output artifacts/pixel-shift-probe-safe/Z62APP.BIN --force
```

D7 移动/准备探针会先读取 F040 基线，发送 x=5、y=5 的 F1F1/D7 命令，回读 F040，再发送回中命令，调用 D2 恢复链路把 VR 状态恢复为 `VR_NORMAL`，随后临时设置 14-bit、未压缩、静音并读取验证，最后恢复原始属性与 VR 上下文；报告新增 `move_status[8]`（包含基线读状态、移动命令状态、移动后读状态、回中命令状态、D2 restore 返回值、恢复后读状态/report 和属性设置/恢复位掩码）。该模式会短暂移动传感器并临时修改属性，尚未真机验证：

```sh
python3 z62_extensions/tools/build.py --pixel-shift-move-probe \
  --output artifacts/pixel-shift-probe-move/Z62APP.BIN --force
```

单张拍摄探针会设置 14-bit 未压缩 + 静音，调用 Z6II 原厂释放候选 `0x103bcb0b` 拍一张 NEF，3 秒后恢复属性并写报告。`move_status[8]` 在拍摄模式下记录释放返回值、回调次数、设置/恢复位掩码、设置后属性值和最后回调事件；上机请使用测试卡并检查 DCIM 新 NEF。尚未真机验证：

```sh
python3 z62_extensions/tools/build.py --pixel-shift-capture-probe \
  --output artifacts/pixel-shift-probe-capture/Z62APP.BIN --force
```

四张序列探针启动后先等待约 10 秒用于取景和对焦，再发送 D7 回中并等待真正的中心 `VR_HOLD` 作为原点，随后按 Z7II 4-shot 网格位置 `(0,0)(21,0)(21,18)(0,18)` 依次 D7 移动、等待目标稳定、各调用一次原厂释放拍照，随后回中、D2 恢复 `VR_NORMAL`、恢复原始属性并写报告。报告包含 `sequence_data[64]`（`move_status[8]` 之后），解析脚本会打印每张的释放/回调/移动/稳定状态及中心/D2/属性结果，并显示 `[31]` 组前回中命令、`[32]` 组前中心 settle、`[33..56]` 四张拍摄后的 F040 report/target/measured/读状态；会拍四张 NEF。拍照后用 `tools/measure_pixel_shift.py` 配准 NEF 检查实际位移，尚未真机验证：

```sh
python3 z62_extensions/tools/build.py --pixel-shift-sequence-probe \
  --output artifacts/pixel-shift-probe-sequence/Z62APP.BIN --force
```

```sh
python3 z62_extensions/tools/build.py --pixel-shift-move-probe \
  --output artifacts/pixel-shift-probe-move/Z62APP.BIN --force
```

该配置为独立诊断模块，不与其它功能组合。将输出复制到卡根目录的 `Z62APP.BIN`；开机进入照片模式并保持实时取景；启动延迟约 1.5 秒、随后每秒采样一次，共 10 次。F040 正常时约 12 秒完成；若遥测持续超时，每个样本最多等待约 2 秒，最多约 30 秒后写完，请等写卡指示灯结束再关机取卡。模块在 B 或 A 卡优先选择未占用的 `PSP000.BIN` 至 `PSP999.BIN` 写出报告；用下面的命令读取：

```sh
python3 tools/analyze_pixel_shift_probe.py /path/to/PSP000.BIN
```

报告包含 13 项拍照相关属性、VR 模式可选能力、BodyVR 队列/状态/VR 参数原始字，以及 F040 只读遥测（发送前后校验队列，仅在服务空闲时尝试）。采样结束后会保存/恢复 BodyVR 的 state+0x28、command+0x78、write_context+8，避免遗留上下文影响原厂 VR/显示。探针不发送 D7 位置移动命令，不修改相机属性，不触发拍照，也不生成 NEF。真机结果尚未验证；若 `vr_status=0` 且 telemetry 中位置字段合理，才说明 BodyVR 读取链可用。

### 默认发布组合

```sh
python z62_extensions/tools/build.py --portrait --portrait-live-invalidate-probe-hook \
  --movie --video-rotation --raw12-video --waveform --output release/Z62APP.BIN --force
```

默认生成：

```text
artifacts/Z62APP.BIN       # 复制到相机 SD 卡的唯一模块
artifacts/Z62APP.BIN.json  # 配置、编译定义、符号、重定位和 SHA-256 清单
```

终端会输出简要 JSON，确认所选配置、尺寸和哈希。完整报告保存在 `.json` 清单中；其中 `camera_verified` 始终为 `false`，真机测试需要另行记录。

### 其他组合

以下是**互斥示例**，只执行需要的一条。`--force` 表示用新配置替换默认输出，而不是另外保留一份变体：

```sh
# LCD 竖屏 + 录像，不含 EVF
python z62_extensions/tools/build.py --portrait --movie --force

# 仅 LCD 竖屏
python z62_extensions/tools/build.py --portrait --force

# LCD + EVF 竖屏，不含录像
python z62_extensions/tools/build.py --evf --force

# 仅录像时长扩展
python z62_extensions/tools/build.py --movie --force

# 仅视频方向元数据
python z62_extensions/tools/build.py --video-rotation --force

# 对焦诊断，自动包含 LCD 竖屏，不含 EVF 和录像
python z62_extensions/tools/build.py --focus-probe --force
```

每次切换后都应检查新的 `.json` 清单和终端哈希，再把同一个输出文件复制到 SD 卡。不要根据旧的文件名猜测当前配置。

底层 `z62_extensions/tools/module.py` 仍可用于编译指定 C 入口和调试模块格式；正式组合构建统一使用 `build.py`，避免绕过功能依赖和配置清单。

## 4. 构建加载器升级包

### 终端用户：固定加载器生成器

只需要安装当前加载器时，使用独立生成器，不需要 K8、`key.json`、NumPy 或编译工具：

```sh
python3 tools/build_loader_firmware.py /path/to/Z6_2_0170.bin \
  --output release/Z6_2_0170_loader.bin
```

脚本内置当前 host 的二进制补丁和容器变换数据，只接受哈希匹配的原厂 C 1.70 包。固定输出 SHA-256 为 `aa5e2e8599f9126e92476c64e7de7c966d662d101e7d9ab19a358d1bb19ceacf`，脚本会验证目录、模块 CRC、包 CRC、固定签名、解密回读和完整包哈希。它不会读取 K8，也不能用于证明修改后的 host 源码；host 发生变化时必须使用下面的开发链重新构建和验证。

### 开发链必需输入

以下输入只用于从 host 源码重新构建，不是终端安装当前固定加载器的依赖：

| 输入 | 说明 |
| --- | --- |
| 官方 `Z6_2_0170.bin` | Z6II C 1.70 官方更新包，必须保持原始内容 |
| `key.json` | 与该机型的旧版固件容器匹配的 `T1`、`T2`、`T3` 及自检哈希 |
| `sig_z6ii.json` | 与该官方包匹配的 8 字节 `K8` 及可选自检哈希 |

仓库不包含官方固件、独立密钥文件或 K8 文件，也不会自动获取它们。修改 host 后缺少这些输入时仍可构建 SD 模块，但不能重新生成和验证新的签名升级包。不要把真实密钥文件提交到 Git、贴到 Issue 或上传到 Release。

构建器锁定的原厂输入哈希为：

```text
官方 C 1.70 更新包：
5a9640b4c07abe1ecbf5a52655cbec6b893bba045bb2a1a1d21055b9f8f9d06d

更新包内原始 eg1850_mas_ 主模块：
bb83613121f843d65101da936d942acdc513d86dbd3abc26259d0d870d03f5d4
```

### 开发链：一步构建可刷写升级包

将示例路径替换为实际输入路径：

```sh
python z62_extensions/tools/build_package.py \
  --stock-package /path/to/Z6_2_0170.bin \
  --key /path/to/key.json \
  --sig /path/to/sig_z6ii.json \
  --output artifacts/Z6_2_0170_loader.bin
```

成功后生成：

```text
artifacts/Z6_2_0170_loader.bin             # 可放入 SD 卡的升级包
artifacts/Z6_2_0170_loader.bin.json        # 构建与验证报告
artifacts/eg1850_mas_01700_loader.bin      # 更新包内的主模块，不是独立升级包
```

构建过程会：

1. 校验并解密官方更新包；
2. 确认提供的 K8 能验证原厂包；
3. 唯一识别并校验 Z6II C 1.70 主模块；
4. 编译宿主、检查 Hook 原指令和 BSS 边界并追加加载器；
5. 重算主模块 CRC、包 CRC 和 K8 签名；
6. 重新解密产物，验证目录、CRC、签名及所有非目标成员逐字节不变。

报告中的 `roundtrip_verified: true` 只代表容器回读验证通过；`camera_verified` 仍为 `false`，不能用构建报告替代真机测试。

### 实验：双端加载器升级包

第二颗 EXPEED 6 的双端加载仍在实验阶段。`--dual` 会同时修改主模块 `eg1850_mas_` 和副模块 `eg1850_sla_`，让主端在加载完 SD 模块后按槽位发送 `Z62SLV.BIN`：

```sh
python z62_extensions/tools/build_package.py \
  --stock-package /path/to/Z6_2_0170.bin \
  --key /path/to/key.json \
  --sig /path/to/sig_z6ii.json \
  --dual --output artifacts/Z6_2_0170_dual.bin
```

配套的副端模块用 `module.py --slave` 生成，与双端 host 无关、不可被单端加载器加载：

```sh
python z62_extensions/tools/module.py z62_extensions/plugins/slave_probe.c \
  --slave --output artifacts/dual-e6-v1/Z62SLV.BIN
```

双端地址映射、副端内存差异和模拟验证见[研究笔记](research-notes.md)。该路径尚未真机验证，不能替代固定单端加载器。

### 可选：单独构建加载器主模块

这个入口用于检查宿主编译和地址补丁，**不会生成可直接刷写的完整升级包**：

```sh
python z62_extensions/tools/build_host.py \
  --stock-master /path/to/eg1850_mas_01700.bin \
  --output artifacts/eg1850_mas_01700_loader.bin
```

`build_package.py` 会自行调用同一套宿主构建逻辑，因此正常构建升级包时不需要先执行这一步，也不要把独立主模块当作固件升级文件。

## 5. 校验构建结果

先检查模块清单中的实际配置：

```sh
python -c "import json; print(json.load(open('artifacts/Z62APP.BIN.json'))['configuration'])"
```

macOS 使用 `shasum`，Linux 可换成 `sha256sum`：

```sh
shasum -a 256 \
  artifacts/Z6_2_0170_loader.bin \
  artifacts/Z62APP.BIN
```

README 列出了固定加载器的校验值。当前全功能模块使用 `--portrait --portrait-live-invalidate-probe-hook --movie --video-rotation --raw12-video --waveform`，包括 LCD 竖屏刷新、录像时长扩展、视频方向、ZRV v13 RAW 视频、照片/视频 LCD 波形图和画幅辅助线。RAW 视频建议使用 12bit；10bit 可选但存在性能问题。输出为 `release/Z62APP.BIN`；manifest 中的 `module_sha256` 是本地构建产物哈希。README 不固定记录模块 SHA，正式发布哈希由对应 GitHub Release 页面公布。EVF 和其他研究功能不属于该发布配置。不同源码或工具链生成的模块哈希可能不同，发布时应对实际附件重新计算 SHA-256。

至少确认：

- `.json` 中的 `configuration` 和 `defines` 与计划构建的功能一致；
- 加载器报告的 `stock_package_sha256` 和 `stock_sha256` 与上述原厂值一致；
- 加载器的 `only_master_changed` 和 `roundtrip_verified` 均为 `true`；
- 发布 ZIP 中的模块、清单和实际测试文件一致；
- 没有把 `eg1850_mas_01700_loader.bin` 错当成完整升级包发布；
- 没有把旧版自制直方图模块或 ROM 直改录像表固件重新混入发布包。

## 6. 整理 GitHub Release

Git 源码仓库会忽略 `firmware/`、`sd/`、`artifacts/` 和 `*.bin`。GitHub 自动生成的 Source code 压缩包因此只包含源码，**必须另外上传包含预编译产物的 Release ZIP**。

以下 macOS 示例整理一种发布配置。先设置自己的版本号，并确保 `artifacts/Z62APP.BIN` 是准备发布的配置：

```sh
VERSION=0.1.0-rc1
STAGE="artifacts/release-$VERSION"

mkdir -p "$STAGE/firmware" "$STAGE/sd"

cp artifacts/Z6_2_0170_loader.bin \
  artifacts/Z6_2_0170_loader.bin.json \
  "$STAGE/firmware/"
cp artifacts/Z62APP.BIN artifacts/Z62APP.BIN.json "$STAGE/sd/"
cp README.md LICENSE "$STAGE/"
cp -R docs "$STAGE/"
```

在发布目录内生成校验文件并打包：

```sh
(
  cd "$STAGE"
  shasum -a 256 \
    firmware/Z6_2_0170_loader.bin \
    sd/Z62APP.BIN > SHA256SUMS.txt
  zip -r "../z62fw_patch-$VERSION.zip" \
    README.md LICENSE docs firmware sd SHA256SUMS.txt
)

shasum -a 256 "artifacts/z62fw_patch-$VERSION.zip" \
  > "artifacts/z62fw_patch-$VERSION.zip.sha256"
```

发布时建议：

1. 先提交源码并创建与 `VERSION` 对应的 Git 标签，记录实际测试提交。
2. 上传 `z62fw_patch-$VERSION.zip` 及其 `.sha256`，不要只依赖自动 Source code 附件。
3. 在 Release Notes 中写明模块构建参数，并附上对应 `.json` 清单。
4. 链接 README 的已知问题，列出工具链版本、QEMU 范围和真机测试范围。
5. 未验证的 EVF、录像超过 29:59、Z6II 真机视频方向文件、其他参数组合和长期稳定性不得标为已完成。
6. 不上传官方固件、`key.json`、`sig*.json`、解密后的原厂模块或包含这些材料的构建目录。

## 7. 常见问题

| 错误 | 原因与处理 |
| --- | --- |
| `select at least one feature` | 没有选功能；添加 `--portrait`、`--evf`、`--movie`、`--video-rotation` 或 `--focus-probe`。 |
| `ModuleNotFoundError: No module named 'numpy'` | 构建升级包前尚未激活虚拟环境或安装 NumPy；仅构建 SD 模块不需要 NumPy。 |
| `Missing build tool: ...` | 工具未安装或不在 `PATH`；macOS 检查 `export PATH="$PATH:$(brew --prefix llvm)/bin"`，并确认 `clang` 仍是已验证的系统版本。 |
| `-Wunterminated-string-initialization` 被 `-Werror` 提升为错误 | Homebrew Clang 23 与当前固定宽度字符串数组的已知兼容性问题；改用已验证的 Apple Clang 17，不要通过扩大数组来改变数据布局。 |
| `output or manifest already exists` | 构建器正在防止覆盖旧配置；确认当前输出可以替换后添加 `--force`。 |
| `Requires the exact original Z6II C 1.70 master` | 更新包、主模块或版本不正确；核对上面的原厂 SHA-256，不要绕过检查。 |
| `The supplied K8 does not verify the stock package` | K8 与机型或官方更新包不匹配；检查输入，不要提交或公开密钥。 |
| `Undefined module symbol` | 模块引用了未提供的外部符号；模块是 freestanding 原生镜像，不能直接依赖主机 libc。 |
| 重建后 SHA-256 不同 | 先检查功能参数和 `.json`，再检查源码与工具链版本；不要沿用旧配置的真机结论。 |

## 8. 真机验证边界

构建和哈希检查之后，应针对**当前清单中的配置**验证：

- 无 `Z62APP.BIN` 时相机正常启动；
- 横屏、左右竖屏和恢复横屏的行为；
- 照片/视频模式、各 DISP 页面、i 根菜单和二级菜单；
- 参数调整页、曝光补偿、ISO、放大及 LCD/EVF 切换；
- 短录像和正常停止，再在具备散热与存储条件时测试长录像；
- 启用 `--video-rotation` 时，分别录制横屏和竖屏的短 MOV、MP4，在电脑上检查显示矩阵、实际播放方向及分段文件的方向；
- 对焦诊断结束后重新构建正式配置，不要继续把诊断模块留在卡上。

任何真机失败都应保留构建参数、模块哈希、操作步骤和恢复结果。QEMU 成功或模块返回 0 不能替代这些检查，一个配置通过也不能推导其他组合全部通过。

**所有成功或失败的复现流程细节统一写入[研究笔记](research-notes.md#可复现验证的记录规范)，包括准确的按键、等待时间、状态读取和文件验收方法；不能只留在对话或终端历史中。** 普通录像的 QEMU 基线流程也已记录在该章节。

正式像素位移功能使用 `--pixel-shift` 编译（可与其它功能组合；单独构建用于首次真机测试）：

```sh
python3 z62_extensions/tools/build.py --pixel-shift \
  --output artifacts/pixel-shift-feature/Z62APP.BIN --force
```

该功能在设定菜单加入 `Pixel shift shooting`，子页提供 `Shoot 4 shots` 和 `Off`。选择 `Shoot 4 shots` 后返回照片实时取景，探针在实时取景持续约 5 秒后自动：临时设置 14-bit 未压缩/静音/单张释放，必要时临时开启 VR；按 `(0,0)/(25,0)/(25,24)/(0,24)` 的 D7 目标拍摄四张 NEF；回中并恢复 D2、VR 和全部原属性。拍摄后模块通过目录接口查找本次新增的四张 NEF，并自动追加 Nikon MakerNote `0x51/0x56/0x5e` 像素位移标签，供 NX Studio 识别；电脑端 `tools/pixel_shift_merge.py merge` 可用于 DNG 合成。相机端自动打标尚未真机验证；`--pixel-shift` 与波形图/EI/RAW 视频组合只做编译检查（菜单标签槽位已错开）。
