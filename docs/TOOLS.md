# 工具与模拟器用法（TOOLS）

本文记录本项目（`z62fw_patch`）实际使用过的工具、来源、调用方式和注意事项。构建功能组合的完整参数表见[构建说明](building.md)；研究结论与内存布局证据见[研究笔记](research-notes.md)。

除非特别说明，命令在 `z62fw_patch` 根目录执行。本机的 qemu-expeed 与 z7ii-extensions 副本位于相邻仓库 `../nikon-fw-key-tool/other_researches/`（在 `nikon-fw-key-tool` 仓库内记作 `other_researches/`），下面按该相对路径示例。

> [!NOTE]
> 模拟器通过不等于真机验证；所有临时测试产物放 `artifacts/`（已被 `.gitignore` 忽略）。不要把 `key.json`、`sig*.json` 或 K8 等密钥材料提交到 Git。

## 1. 工具来源总览

| 工具 / 路径 | 来源 | 主要用途 |
| --- | --- | --- |
| `z62_extensions/tools/build.py` | 本项目，始于提交 `2f66d30` 的 Z6II 移植源码 | 按功能开关构建 SD 模块 `Z62APP.BIN` 和 JSON 清单 |
| `z62_extensions/tools/module.py` | 本项目；容器与重定位思路来自 `JKWTCN/z7ii-extensions` 的模块构建（MIT） | 构建单个原生 Thumb 模块；`--slave` 构建副端 `Z62S` 模块 |
| `z62_extensions/tools/map_addresses.py` | 本项目（提交 `2f66d30`），使用 Capstone | 用代码片段与 RAM 字面量锚点把 Z7II 地址映射到 Z6II |
| `z62_extensions/tools/apply_address_map.py` | 本项目（提交 `2f66d30`） | 把审核过的映射写入源码副本并生成报告 |
| `z62_extensions/tools/build_host.py` | 本项目；`--dual` 双端逻辑移植自 `JKWTCN/z7ii-extensions`（MIT） | 给原厂主模块打补丁并追加加载器 host |
| `z62_extensions/tools/build_slave.py` | 移植自 `JKWTCN/z7ii-extensions` 的 `tools/build_slave.py` 并适配 Z6II（MIT） | 给原厂副模块打补丁并追加副端加载器 host |
| `z62_extensions/host/slave_*.{c,S,h}`、`z62_extensions/host/dual_host.h`、`z62_extensions/sdk/slave*.h` | 移植自 `JKWTCN/z7ii-extensions`（MIT；许可见 `z62_extensions/host/LICENSE.z7ii-extensions`，Copyright 2026 JKWTCN） | 双 EXPEED 6 副端加载、共享窗口传输与 peer 邮箱 |
| `z62_extensions/tools/build_package.py` | 本项目；调用 `decrypt_firmware.py` / `repack_firmware.py` | 从官方更新包重建带签名的加载器升级包；`--dual` 同时改主、副模块 |
| `tools/qemu_module_image.py` | 本项目（提交 `da0ce94`） | 将 `Z62APP.BIN` 重定位为 qemu-expeed 可加载的 RAM 镜像 |
| `tools/build_loader_firmware.py` | 本项目（提交 `026bdad`） | 用固定内置 host 和容器参数生成加载器升级包，不需要 K8 |
| `tools/hmp_send.py` | 本项目 | 通过 TCP 向 QEMU HMP 发送按键或监视器命令 |
| `tools/measure_pixel_shift.py` | 本项目 | 读取 14-bit packed NEF，按 2×2 Bayer 单元平均、高通去除照明后用亚像素仿射配准测量帧间位移/旋转（需 NumPy） |
| `tools/pixel_shift_merge.py` | 本项目 | 给 Z6II NEF 追加像素位移 MakerNote 标签，或对 4/16 张做内容对齐并合成 16-bit 线性 RGB DNG（需 NumPy） |
| `tools/nef_lossless.py`、`tools/nef_lossless.c` | 本项目 | 通过轻量 C 辅助库解码 Nikon 14-bit 无损压缩 NEF RAW strip（首次运行时自动编译） |
| `decrypt_firmware.py`、`repack_firmware.py` | 本项目早期固件脚本（提交 `2f66d30`，需要 NumPy） | 旧式固件容器解密校验、重打包与重新签名 |
| `../nikon-fw-key-tool/other_researches/qemu-expeed` | 第三方 `abaeyens/qemu-expeed`（GPL-2.0-or-later；本地有 macOS 构建适配和未提交修改） | 运行 Z6II C1.70 主、副固件的 QEMU 模拟器 |
| `../nikon-fw-key-tool/other_researches/z7ii-extensions` | 第三方 `JKWTCN/z7ii-extensions`（MIT） | Z7II 双端/波形图/竖屏等实现参考；**Z7II 地址不能直接用于 Z6II** |

其他依赖：Clang/LLVM（`llvm-objcopy`、`llvm-nm`）、`arm-none-eabi-ld`、Python 3、Capstone（`map_addresses.py`）、NumPy（固件解密）、Unicorn（临时模拟验证脚本）、`mkfs.vfat` 与 `mtools`（`mcopy`/`mdir`）、`exiftool`、`gdb-multiarch`、本地构建的 `qemu-system-arm`。第三方仓库基线提交和使用边界见[第三方仓库与可用性指南](third-party-repos.md)。

## 2. 地址映射：`map_addresses.py` 与 `apply_address_map.py`

### 2.1 准备输入

- 映射脚本处理的是从基址 `0x10020000` 开始的原始固件成员（主端 `eg1840_mas_*`/`eg1850_mas_*`，副端 `eg1840_sla_*`/`eg1850_sla_*`）。主、副端必须各自配对映射，不能跨端混用。
- Z7II、Z6II 主模块可直接使用已解出的 raw（如 `modules/Z7_2_0170/eg1840_mas_01700.raw`、`modules/Z6_2_0170/3_eg1850_mas_01700.raw`，路径相对于 `nikon-fw-key-tool`）。
- Z7II 副模块可用 `decrypt_firmware.py` 得到 `.dec` 后按模块目录偏移提取：`Z7_2_0170.dec` 的模块目录位于 body 偏移 `0x8e0d4`、记录长度含末尾 2 字节 CRC，`eg1840_sla_01700.raw` 为去 CRC 后的镜像；Z6II 副模块为 `modules/Z6_2_0170/5_eg1850_sla_01700.raw`。
- 待查地址可以直接写在文本文件或源码中，脚本会匹配所有 `0x[0-9a-fA-F]{8}`。

### 2.2 生成映射报告

```sh
python3 z62_extensions/tools/map_addresses.py \
  --z7 /path/to/eg1840_mas_01700.raw \
  --z6 /path/to/3_eg1850_mas_01700.raw \
  --output artifacts/dual-e6-v1/master.json \
  artifacts/dual-e6-v1/master.txt
```

副端映射把 `--z7`/`--z6` 换成 `eg1840_sla_01700.raw`/`5_eg1850_sla_01700.raw`，输入换成副端地址列表。脚本会对 `0x10020000..0x12600000` 范围内的地址用代码匹配，对 `0xb0000000..0xc0000000` 的 RAM 地址用字面量引用投票；常量地址不映射。输出 JSON 每条包含：

- 代码：`kind="code"`、`prefix`（成功匹配的公共前缀字节数，按 64/48/32/24/16/12/8 逐级尝试）、`candidates`、`common`；若前缀匹配失败会给出 `normalized_candidates`（屏蔽分支/PC 相对操作数后匹配）。只有唯一命中才写 `mapped`（保留原地址 Thumb 位）。若存在多个候选，不要臆测。
- RAM：`kind="ram"`、`references`、`votes`、`evidence`，`mapped` 为票数最高的候选。
- 未解析地址会在终端打印 `UNRESOLVED ...`，并计入末尾统计。

**`mapped` 是候选映射**：短前缀、RAM 投票和 normalized 匹配都需要回查反汇编/调用约定/数据结构后才能使用。Z6II 主副端内存布局可能不同（例如双端窗口地址、启动复制表和状态区），不能只看低 24 位相同就照搬。

### 2.3 应用映射到源码副本

```sh
python3 z62_extensions/tools/apply_address_map.py \
  --map artifacts/dual-e6-v1/master.json \
  --overrides artifacts/.../overrides.json \
  path/to/copied_sources...
```

`--overrides` 是 `{"0x7ii地址": "0x6ii地址"}` 的 JSON，用来手填或覆盖已确认地址；脚本固定跳过 `0xb1853e64`。对源码应用前确认使用的是副本，提交前检查 diff，并重新反汇编确认函数边界。

## 3. 构建工具

### 3.1 组合模块：`build.py`

完整开关见 `python3 z62_extensions/tools/build.py --help` 与[构建说明](building.md)。常用示例：

```sh
# 全功能组合（照片/视频波形图、竖屏、录像时长、视频方向、RAW 视频）
python3 z62_extensions/tools/build.py \
  --portrait --portrait-live-invalidate-probe-hook \
  --movie --video-rotation --raw12-video --waveform \
  --output artifacts/<版本>/Z62APP.BIN --force

# 单独波形图功能（保留配置菜单）或关闭配置菜单的诊断版
python3 z62_extensions/tools/build.py --waveform --output artifacts/<版本>/Z62APP.BIN --force
python3 z62_extensions/tools/build.py --waveform --no-module-config --output artifacts/<版本>/Z62APP.BIN --force

# 菜单 SDK 隔离测试
python3 z62_extensions/tools/build.py --menu-sdk-test --no-module-config \
  --output artifacts/menu-sdk-qemu-v1/Z62APP.BIN
```

输出为 `Z62APP.BIN` 和同名 `.json` 清单（配置、符号、大小、SHA-256、`camera_verified=false`）。`--force` 才会覆盖已有输出。注意 `--portrait-live-invalidate-probe-hook` 会占用竖屏的 `LIVE_UPDATE` 槽，`--waveform` 在全量构建中依赖该 probe 串联，组合变化要重新验证 QEMU/真机。

### 3.2 单个原模块：`module.py`

```sh
# 普通 Z62M 模块（主端 ABI）
python3 z62_extensions/tools/module.py path/to/module.c \
  --output artifacts/foo/Z62APP.BIN --force

# 副端 Z62S 模块（Cortex-A7，魔数 Z62S）
python3 z62_extensions/tools/module.py z62_extensions/plugins/slave_probe.c \
  --slave --output artifacts/dual-e6-v1/Z62SLV.BIN --force
```

编译使用仓库内 Clang 与 `arm-none-eabi-ld`，输出 JSON 报告到标准输出。`--slave` 会改魔数为 `Z62S` 并设置 `engine="slave"`；主端默认是 `Z62M`。

### 3.3 加载器 host 镜像：`build_host.py` / `build_slave.py`

输入必须是**带末尾 2 字节 CRC 的原厂成员镜像**（与 `out/eg1850_mas_01700`/`out/eg1850_sla_01700` 或反汇编之前用 `crc_hqx` 补 CRC 的形式一致）。脚本会校验原厂哈希、CRC、Hook 原指令、启动/复制表边界。

```sh
# 双端主端 host；去掉 --dual 则构建单端 host（应与固定加载器哈希一致）
python3 z62_extensions/tools/build_host.py --dual \
  --stock-master artifacts/eg1850_mas_01700_stock.bin \
  --output artifacts/dual-e6-v1/master.bin

# 从 raw + 末尾 CRC 生成副端 stock 文件（也可以直接用 unpack_fw_update 的结果）
python3 - <<'PY'
import binascii, pathlib
raw = pathlib.Path('/path/to/5_eg1850_sla_01700.raw').read_bytes()
pathlib.Path('artifacts/eg1850_sla_01700_stock.bin').write_bytes(
    raw + binascii.crc_hqx(raw, 0).to_bytes(2, 'big'))
PY
python3 z62_extensions/tools/build_slave.py \
  --stock-slave artifacts/eg1850_sla_01700_stock.bin \
  --output artifacts/dual-e6-v1/slave.bin
```

`build_slave.py` 会修改副端服务入口 `0x100b5d2a` 到追加的 host、扩展主/副启动复制表到状态区 `0xc1017de0` 并写入 `0x5a363241`，重算 CRC。输出镜像可直接给 qemu-expeed，也可供 `build_package.py --dual` 使用。

### 3.4 签名升级包：`build_package.py`

需要官方 `Z6_2_0170.bin`、`key.json`（解密表 `T1/T2/T3`）和 `sig` JSON（格式 `{"K8":"<16位十六进制>"}`，可选 `self_check` 为 `sha256(K8)` 的十六进制）。`key.json`/`sig*.json` 已被 `.gitignore` 忽略，**不要提交或公开**。

```sh
python3 z62_extensions/tools/build_package.py \
  --stock-package /path/to/Z6_2_0170.bin \
  --key /path/to/key.json \
  --sig artifacts/dual-e6-v1/sig_z6ii.json \
  --dual --output artifacts/dual-e6-v1/Z6_2_0170_dual.bin
```

流程：验证官方包哈希与 K8 → 识别主/副模块 → 编译 host（主端 `dual=True`，副端调用 `build_slave`）→ 重算模块 CRC、包 CRC、K8 签名 → 重新解密回读，校验目录/CRC/签名和只有预期成员改变。输出目录还会写 `eg1850_mas_01700_loader.bin` 和 `.json` 报告；`roundtrip_verified=true` 只代表容器校验通过，不代替真机刷写验证。单端固定生成器是 `tools/build_loader_firmware.py`（见 `python3 tools/build_loader_firmware.py --help`），不读取 K8。

## 4. 固件解密、校验与重打包

```sh
python3 decrypt_firmware.py --key key.json --firmware Z6_2_0170.bin --out /tmp/Z6_2_0170.dec
python3 repack_firmware.py --key key.json --sig sig.json \
  --firmware Z6_2_0170.bin --out artifacts/repacked.bin --patch-module name:0x...:hex
python3 repack_firmware.py --key key.json --sig sig.json --firmware Z6_2_0170.bin --selftest --out ...
```

`decrypt_firmware.py` 使用 NumPy，校验头部、模块 CRC 和包 CRC 后输出 `.dec` 并打印模块目录；`repack_firmware.py` 修改/重签后校验输入签名与自建输出，默认需要新输出路径，已有文件需 `--force`。

## 5. qemu-expeed 模拟器

### 5.1 基本调用

本地副本在 `../nikon-fw-key-tool/other_researches/qemu-expeed`，已构建的 QEMU 在 `.runtime/qemu-9.1.0/build/qemu-system-arm`。入口脚本是 `scripts/emu/run_emulator.sh`：

```sh
cd ../nikon-fw-key-tool/other_researches/qemu-expeed
QEMU="$PWD/.runtime/qemu-9.1.0/build/qemu-system-arm" \
  scripts/emu/run_emulator.sh none out/<测试目录> [drive_poweron.py 参数...]
```

常用环境变量和参数：

- `none`：无窗口运行，运行到虚拟时间终点后退出；`vnc=:N` 或 `gtk` 配合 `--interactive vnc=:N` 打开显示并接收键盘输入（交互模式结束时会打印 `boot completed !`）。
- `CARD=1`（默认）会创建/使用 `OUT/card.img` 并导出 `Z6II_XQD`；`CARD=0` 不挂卡。`SLAVE=1`（默认）加载副核镜像 `OUT/flash_sla.img`。
- `QEMU` 设置 `qemu-system-arm` 路径（脚本默认 `/opt/qemu-9.1.0/build/qemu-system-arm`）。
- `SETTINGS_DUMP`、`NEF`、`HANDOVER`、`VTIME` 等见脚本开头；本机如果已有 `out/default_settings_store.bin`、`out/scene_canoe.bin`，会直接复用。

`drive_poweron.py` 常用参数：`--settle N`（在 `--call-at` 之后继续跑 N 虚拟秒，默认 `--call-at 10`）、`--vtime SHIFT`（icount shift）、`--load-before ADDR:FILE` 与 `--poke-before-at T`（在虚拟时间 T 把文件写入客户机内存）、`--late-call T:FN[,r0...]`（在虚拟时间 T 调用函数并等待返回）、`--snap T:ADDR:SIZE:FILE`（在虚拟时间 T 通过 GDB dump 内存）、`--pid-file`、`--shot-dir` 等。输出日志在 `OUT/run.txt`，应看到 `power-on ran and returned`、`VTIME-END`；出现 `VTIME-ERROR a pause came while the payload at t=... ran` 表示该 payload 在时间窗内没有返回。`boot completed !` 只在交互模式打印，无窗口模式看 `VTIME-END` 与退出码。

### 5.2 通过 RAM 加载测试 Z62APP 模块

`tools/qemu_module_image.py` 会验证 `Z62M` 头、目标、长度和 CRC，按 `--load-address`（默认 `0xd1000000`）重定位并生成 `api.ram`、`module.ram` 和 `loader.json`；输出目录必须**不存在**。每次重新构建后都要重新读取 `loader.json` 的 `entry`、`memory_bytes`、`load_before`，不要复用旧参数。

```sh
# 在 z62fw_patch 根目录
python3 tools/qemu_module_image.py artifacts/<版本>/Z62APP.BIN \
  --output /tmp/z62-qemu-img

# 在 qemu-expeed 目录，按 loader.json 填入 $ENTRY / $MEM_BYTES
cd ../nikon-fw-key-tool/other_researches/qemu-expeed
QEMU="$PWD/.runtime/qemu-9.1.0/build/qemu-system-arm" CARD=0 \
  scripts/emu/run_emulator.sh none out/<测试目录> \
  --poke-before-at 11 \
  --load-before "0xd1000000:/tmp/z62-qemu-img/module.ram" \
  --load-before "0xd0000f00:/tmp/z62-qemu-img/api.ram" \
  --late-call "12:$ENTRY" \
  --snap "20:0xd1000000:$MEM_BYTES:out/<测试目录>/module.bin" \
  --settle 15
```

用 `--settle` 把虚拟窗口留在模块调用之后；例如 `--late-call 12` 与 `--settle 15` 会运行到 25 虚拟秒。模块内钩子对真实传感器/菜单状态的假设、测试边界见[菜单即时刷新 QEMU 实验](menu-refresh-qemu.md)。完整 RAW 引擎曾在旧测试窗口未返回（`VTIME-ERROR`），不要把这种测试窗口限制解释为结论，也不要把只要 QEMU 通过当成真机验收。

### 5.3 直接测试新生成的 host 固件（主+副）

`run_emulator.sh` 固定寻找 `out/eg1850_mas_01700` 和 `out/eg1850_sla_01700`。**不要覆盖这两个原文件**；测试新 host 时，把 `scripts/emu/run_emulator.sh` 复制成临时脚本（例如 `scripts/emu/_dualtest_run.sh`），只替换这两处镜像路径为生成的 `master.bin`/`slave.bin`，运行后删除临时脚本：

```sh
cp scripts/emu/run_emulator.sh scripts/emu/_dualtest_run.sh
# 编辑 _dualtest_run.sh：把 out/eg1850_mas_01700 -> .../master.bin，
# out/eg1850_sla_01700 -> .../slave.bin
QEMU="$PWD/.runtime/qemu-9.1.0/build/qemu-system-arm" CARD=0 \
  scripts/emu/_dualtest_run.sh none out/dual_e6_test --settle 25
rm -f scripts/emu/_dualtest_run.sh
```

带卡验证双端加载：QEMU 的 `Z6II_XQD` 是 4 MiB 分区的 FAT32 镜像（`scripts/emu/make_sd_image.py` 生成），用 mtools 在 `@@4M` 写入卡根文件：

```sh
python3 scripts/emu/make_sd_image.py out/dual_e6_test/card.img
mcopy -o -i "out/dual_e6_test/card.img@@4M" /path/to/Z62APP.BIN ::Z62APP.BIN
mcopy -o -i "out/dual_e6_test/card.img@@4M" /path/to/Z62SLV.BIN ::Z62SLV.BIN
mdir -i "out/dual_e6_test/card.img@@4M" ::

QEMU="$PWD/.runtime/qemu-9.1.0/build/qemu-system-arm" CARD=1 \
  scripts/emu/_dualtest_run.sh none out/dual_e6_test --settle 40 \
  --snap "45:0x41017de0:12:$PWD/out/dual_e6_test/slave_state.bin" \
  --snap "45:0x419d6740:224:$PWD/out/dual_e6_test/slave_image.bin"
```

地址约定（本次双端测试）：

- 主端 RAM 基址 `0xc0000000`；副端本地 RAM 也以 `0xc0000000` 为基址。主端到副端的共享窗口在 `0x40000000..0x4fffffff`，所以 `master_alias(slave_addr) = 0x40000000 + (slave_addr - 0xc0000000)`。例如副端状态 `0xc1017de0` 在主端看是 `0x41017de0`；副端模块区 `0xc19d6740` 看是 `0x419d6740`。
- `--snap` 由驱动脚本的 GDB 通过主核读取，读副端内存必须使用上述别名地址。
- 主端 host 按 B: 再 A: 的顺序查找 `Z62APP.BIN`；A: 对应 CFB/XQD 槽（即 `Z6II_XQD` 卡），B: 对应 SD。副端文件 `Z62SLV.BIN` 会从同一槽位读取。
- 本次（2026-12-15）结果：副端状态 `request=0x42d0b800, status=0 (Z62_SLAVE_LOADED), image=0xc19d6740`；主端传输结构 `result=1 (Z62_TRANSFER_DONE), file_size=196, slot=0, header="Z62S"`；副端 peer 头 `protocol=0x36324550, version=1, bytes=0x40, mailbox=0xc19d67c0`，mailbox 偏移 `+0x80` 为 `0x01700062`、`0x36454b4f`。这些都是本次模拟分配地址，不能硬编码到模块中；输出保存在上述 `out/dual_e6_test/`。

### 5.4 交互模式与 HMP 按键

无窗口交互会结束机器；需要按键时使用 VNC/GTK 交互并在另一个终端发送 HMP 命令：

```sh
cd ../nikon-fw-key-tool/other_researches/qemu-expeed
NK_HMP='tcp:127.0.0.1:4444,server,nowait' \
  QEMU="$PWD/.runtime/qemu-9.1.0/build/qemu-system-arm" \
  scripts/emu/run_emulator.sh vnc=:1 out/menu_refresh_qemu_gdb \
  --interactive vnc=:1 --settle 25 --shot-dir out/menu_refresh_qemu_gdb
# 另一个终端：发送按键 / 截屏（需把 HMP 的 P6 输出转 PNG）
python3 tools/hmp_send.py 4444 "sendkey m"
python3 tools/hmp_send.py 4444 "screendump out/shot.ppm"
```

qemu-expeed 根目录也有自带的 `hmp.py`（`python3 hmp.py sendkey d`）。在该模型中键盘 `d` 映射 DISP、`m` 映射 MENU；`F1` 可看完整映射。HMP `screendump` 在该构建输出 P6/PPM，需要 ffmpeg 等转换。交互结束后关闭窗口或用 `TaskStop` 结束进程；无窗口运行结束则会自动退出。

## 6. Unicorn 模拟验证脚本

`artifacts/dual-e6-v1/check.py` 是双端移植阶段使用的临时验证脚本（位于 gitignore 的 `artifacts/`，不是正式发布工具）：

```sh
python3 -B artifacts/dual-e6-v1/check.py
```

它依赖 `unicorn` 和 `tools/qemu_module_image.py` 的 `convert`，使用两套独立 Unicorn 内存模拟主端 worker 和副端服务入口/加载任务，验证正常 `Z62SLV.BIN` 返回状态 0 并出现 peer 头，以及翻转字节后的模块被 CRC 拒绝（状态 2、image 清零）。脚本内的 mock 地址、文件路径和 patch 偏移会随新版本变化，重新构建后往往需要同步修改；它不能替代 qemu-expeed 或真机测试。

## 7. 通用注意事项

- qemu-expeed 本地工作树已有未提交修改（`qemu/`、`scripts/emu/drive_poweron.py` 等）和用户自己的 `out/` 产物，不要 `git checkout`、清理或改写它们；测试新 host 用临时脚本副本并删除。
- 生成物和清单放 `artifacts/<版本>/`；所有测试命令、输入哈希、QEMU 参数和结论要按[研究记录约定](../AGENTS.md)同步写入 `docs/research-notes.md`。
- 每次构建后先读 manifest 和 `loader.json`，核对 SHA-256、配置和入口；密钥材料只放本地忽略路径。

## 8. 像素位移元数据与电脑端 DNG 合成

`tools/pixel_shift_merge.py` 面向 Z 6II 的 14-bit 未压缩 packed 和 14-bit 无损压缩 NEF：

```sh
# 复制 NEF 后追加 Nikon 0x51/0x56/0x5e 像素位移 MakerNote 标签（不修改原文件）
python3 tools/pixel_shift_merge.py tag DSC_0887.NEF DSC_0888.NEF DSC_0889.NEF DSC_0890.NEF \
  --output-dir tagged/
# 查看分组/帧号、裁切、黑电平和白平衡
python3 tools/pixel_shift_merge.py info tagged/*.NEF
# 自动配准四张（中心→X→X+Y→Y）并合成 6048×4024 16-bit 线性 RGB DNG
python3 tools/pixel_shift_merge.py merge tagged/DSC_0887.NEF tagged/DSC_0888.NEF \
  tagged/DSC_0889.NEF tagged/DSC_0890.NEF --output merged.dng --json shifts.json
# 十六张：按 MakerNote 帧号排序，逐帧仿射配准，合成 12096×8048 16-bit 线性 RGB DNG
python3 tools/pixel_shift_merge.py merge /path/to/DSC_09*.NEF --output merged16.dng --json shifts16.json
# 从一组 4/16 张 NEF 计算每位置 D7 偏移，写入卡根标定文件（保留另一张数档位）
python3 tools/pixel_shift_merge.py calibrate /path/to/DSC_09*.NEF \
  --output "/Volumes/NIKON Z 6_2/Z62PXCAL.BIN" --json calibration.json
```

- `calibrate` 接受 4 或 16 张按拍摄顺序传入的 NEF；16 张要求完整帧号标签。逐帧用原始 Bayer 2×2 平均做亚像素仿射配准，扣除线性序列漂移，拟合 px/D7 响应斜率后计算整数 D7 偏移；16 张按 4 个输出子相位组做整数分配。输出 `Z62PXCAL.BIN` 固定 96 字节（`PXCL`、版本 1、mask、checksum、4 张与 16 张的 int16 dx/dy 偏移），相机从 `B:\Z62PXCAL.BIN`（或 `A:\`）读取并叠加到 `pxs_target()`；删除文件可停用。

- `tag` 在原文件副本末尾追加新的 MakerNote 副本并更新 Exif 的 MakerNote 引用；保留旧 Makernote。默认 group 由所在目录的前导数字和文件编号推导，也可用 `--group`、`--card` 覆盖。
- `merge` 接受 4 或 16 个 NEF。四张路径通过 2×2 Bayer 平均和亚像素仿射配准估计相对中心帧的位移，与名义角点 `(0,0)/(-1,0)/(-1,+1)/(0,+1)` 的残差用于同 Bayer 颜色邻点插值；`--no-align` 跳过配准直接按名义角点合成。十六张路径要求完整的相机标签帧 1/16–16/16（输入顺序任意，按帧号排序），以帧号 1 为参考逐帧做亚像素仿射配准（平移、旋转、缩放、剪切），按 4×4 半像素网格把 16 帧样本累积到 2 倍分辨率的 2×2 子相位；`--translation-only` 忽略旋转/缩放/剪切，`--no-align` 使用名义网格。它不依赖 NX Studio 的名义网格合并。
- 14-bit 无损压缩 strip 由 `tools/nef_lossless.c` 解码：`tools/nef_lossless.py` 首次调用时用 `cc -O3 -shared -fPIC` 编译到系统临时目录并缓存，使用 MakerNote `0x96` 的 `F0` 四相位初始预测值，按 Nikon 14-bit lossless Huffman 表解码。
- DNG 为未压缩 16-bit 线性 RGB、`BlackLevel=4×NEF black`、`WhiteLevel=65532`、`ColorMatrix1` 使用 `tools/z62_canoe_color_profile.json`，`AsShotNeutral` 由 NEF MakerNote 白平衡换算。
- 2026-12-15 用 `DSC_0887–0890` 验证四张：配准残差 `(+0.144,-0.020)/(+0.145,-0.258)/(-0.050,-0.266)` px，生成 146,024,960 字节 DNG；`exiftool -validate` 返回 OK，`sips`/`ffprobe` 识别为 6048×4024 RGB DNG，首带像素与源 RAW 抽样一致。`tag` 后 exiftool 识别 `PixelShiftActive: Yes`，Preview IFD 偏移已随 36 字节增长正确迁移。
- 2026-12-16 用 `DSC_0961–0976` 验证十六张无损压缩：输出 584,093,696 字节（12096×8048、16-bit 线性 RGB）DNG，`exiftool -validate` OK；四个裁切区域测量 2×2 子相位残差约 `0.003–0.009` RAW 像素（同组 NX Studio NEFX 约 `0.014–0.030` px），均值与 NEFX 一致。该验证使用真实 16 张 NEF 的内容配准 DNG 流程，不是 NX Studio 合成。
