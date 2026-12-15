# Tools 文件清单

## RAW、DNG 与 ZRV

- `zrv_to_dng.py`：将 ZRV v13 原始视频流解码为逐帧未压缩 DNG；同时可导出 ZRV 中的嵌入式立体声 WAV。脚本内部包含 Nikon F0 RAW 解码和 DNG 写入实现，并支持逐帧白平衡元数据。
- `verify_raw_compress.py`：独立解码并校验 Nikon F0 压缩 RAW 帧。

## QEMU 与固件构建

- `qemu_module_image.py`：将 Z62APP 模块重定位为 qemu-expeed RAM 镜像。
- `hmp_send.py`：通过 QEMU HMP TCP 接口发送脚本化相机按键或监视器命令。
- `run_raw_compress_qemu.sh`：运行 RAW 压缩相关的 QEMU 测试流程。
- `build_loader_firmware.py`：仅使用原厂包构建 Z6II C 1.70 SD-loader 更新包。

## 相机 PTP 与诊断

- `ptp_read_memory.py`：通过 PTP 读取相机内存。
- `movie_probe.py`：探测尼康录像相关的 PTP 命令、属性和录像流程。
- `probe5.py`：探测录像禁止条件。
- `grab_gphoto.sh`：使用 gphoto2 抓取相机文件或诊断数据。
- `parse_focusprop.py`：解析对焦属性诊断模块生成的 `FOCUSPROP.BIN`。
- `analyze_zrv_source.py`：解析并分析 ZRV 配套的 RST 源数据跟踪，可单独分析 RST 或配对比较 ZRV 与 RST。

## Picture Control

- `generate_nlog8_pc.py`：从 `RawLinear.NCP` 生成实验性的 NLOG8 自定义 Picture Control。
- `generate_raw_assist_pc.py`：从 `RawLinear.NCP` 生成 RAW 曝光辅助 Picture Control，支持线性 RAW 响应与 Flat/Log 预览两种模式。

## Ghidra / Java 研究工具

- `RawPathResearch.java`：Ghidra 中用于研究 RAW 路径的脚本。
- `NefXref.java`：Ghidra 中用于研究 NEF 相关交叉引用的脚本。
- `NefSubmitResearch.java`：Ghidra 中用于研究 NEF 提交流程的脚本。
- `NefGlobals.java`：Ghidra 中用于整理或检查 NEF 相关全局变量的脚本。

## 配置文件

- `z62_liveview_color_profile.json`：Live View RAW 的 DNG 色彩矩阵、黑电平和白平衡校准配置。
- `z62_canoe_color_profile.json`：Canoe RAW 的 DNG 色彩矩阵、黑电平和白平衡校准配置。
