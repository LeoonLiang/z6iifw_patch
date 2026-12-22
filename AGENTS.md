# 项目协作约定

## 版本管理

- 对多步或持续时间较长的工作，在一个可构建、可验证的阶段完成后及时创建本地 checkpoint commit，不要等到整个研究目标全部结束才提交。
- commit 前运行 `git status --short` 和 `git diff --check`，检查 staged diff；只提交本任务相关文件。工作区可能包含用户已有修改，禁止顺手纳入、覆盖、回退或清理无关改动。
- 构建产物若被 `.gitignore` 忽略，只有当它是任务交付物且需要版本化时才用 `git add -f` 明确加入；同时纳入对应 manifest 和测试说明。
- 默认只创建本地 commit。未经用户明确要求，不执行 `git push`、创建/移动 tag、合并或重写历史。
- 保留用户的 SSH commit 签名配置（`commit.gpgsign=true`、`gpg.format=ssh`）；不要用 `git -c commit.gpgsign=false commit` 绕过签名。签名因 key/passphrase 不可用而失败时，停下来告知用户，不要关闭签名提交。
- commit 后核对 `git log -1 --format='%h %G? %s'`（签名状态应为 `G`）、`git show --stat --summary HEAD` 和 `git status --short`，在交付说明中报告 commit ID、签名状态、构建/测试状态和仍未提交的工作。

## RAW 视频诊断工具

在仓库根目录运行以下命令。

构建 ZRV v13、四槽 source trace、停录后写速基准及录像期写入队列关联诊断模块：

```sh
python3 z62_extensions/tools/build.py \
  --raw12-video \
  --raw12-video-source-trace \
  --raw12-video-write-bench \
  --raw12-video-queue-trace \
  --output artifacts/<版本目录>/Z62APP.BIN
```

`--raw12-video` 默认启用 ZRV v13、音频、preview-ring、十槽（仅复制裁剪区）和内存 source trace，输入/输出槽默认从原厂 class pool 分配（可用 `--raw12-video-generic-pool` 改回通用池）；source trace 的采集默认开启，只有 `--raw12-video-source-trace` 才将其导出为 RST。ZRV v13 文件头和有效帧头还可带可选 `ZWB1` 记录：开录采样作为初始值，十槽采集时采样到的有效增益变化随对应 NEF 帧写出。转码器据此设置各 DNG 的 `AsShotNeutral`；没有该扩展的文件继续使用色彩 profile fallback。增益寄存器含义与真机 AWB 跟踪须在 `docs/research-notes.md` 中明确注明证据等级。`--raw12-video-write-bench` 与 `--raw12-video-queue-trace` 要求开启 RST 导出，结果写入 RST，不写入 ZRV。上机前查看对应版本目录中的 README，特别是基准测试会在停录后写入测试文件及所需卡空间。

只解析 RST（包括 RST v7 写速 WBEN 与 v8/v9 写入队列跟踪）：

```sh
python3 tools/analyze_zrv_source.py /path/to/Z62Vxxx.RST
```

配对分析 ZRV 与 RST：

```sh
python3 tools/analyze_zrv_source.py /path/to/Z62Vxxx.ZRV /path/to/Z62Vxxx.RST
```

解析器输出可较大；只需总结指标时，可从 Python 导入 `analyze` 和 `read_trace` 并选取字段打印，避免直接倾倒所有逐帧记录。

Rust 转换器可在 `zrv_converter` 目录运行 `cargo run --release --bin zrv-converter -- /path/to/Z62Vxxx.ZRV --probe`，无需 Python 或 RST。转换时自动生成同样的源载荷分析；`probe` 为全片统计，`converted_probe` 为本次转换到的时间轴前缀（达到输出帧数上限时截至最后输出帧号）。GUI 和 CLI 完成摘要分别显示丢帧、补帧、跳过和源数据重复数；重复载荷不能直接认定为传感器丢帧。RST 配对诊断继续使用 Python 工具。修改转换器后在该目录运行 `cargo test --locked --features gui` 和 `cargo build --locked --release --features gui --bins`。

## 逆向地址与工具调用研究记录

- 进行固件地址映射、函数入口/调用约定、内存布局或新增/修改工具调用相关研究时，必须将已验证证据、推断边界、失败尝试和未解决问题同步写入 `docs/research-notes.md`；较长或独立课题另建 `docs/` 下的专题报告并从总研究记录引用。
- 记录需区分直接静态证据、映射候选和语义推断；不得将字节片段相似、未确认函数边界或未实机验证的结果写成已确认行为。保留固件版本、输入哈希、工具版本/命令和输出位置等可复现信息。
- 在研究过程中及时维护记录，不等到最终交付才补写。

## 菜单静态快照诊断

- 构建独立、只读的 Z6II C1.70 原厂页面固定地址采样模块：`python3 z62_extensions/tools/build.py --menu-snapshot-diag --no-module-config --output artifacts/menu-snapshot-diag-v1/Z62APP.BIN`。上机操作与 `MSDxxx.RST`/`.RSS` 格式见 `artifacts/menu-snapshot-diag-v1/README.md`。不与其它 UI/录像/诊断功能组合；它不打开自定义页面，也不解引用采集到的指针。未真机验证前不要宣称页面绑定可用。

## 通用原生菜单 SDK 与 QEMU 测试

- `z62_extensions/sdk/native_menu.h` 提供 Z6II C1.70 的两项/三项原生二级页构造、选择与返回绑定；`menu.h` 继续负责原厂设定根菜单行。插件只提供文本 ID、行 ID 和业务回调。当前自定义标题可传 0 以使用空白标题；不要把行用动态 ASCII ID 直接当作原生标题。实测根菜单打开事件为右键 `0x258`、OK `0x27E`；不要覆盖返回后左键也会经过的 `0x257`，也不要凭 Z7II 编号覆盖 `0x270/0x271`。
- 独立 SDK 测试：`python3 z62_extensions/tools/build.py --menu-sdk-test --no-module-config --output artifacts/menu-sdk-qemu-v1/Z62APP.BIN`。RAW 菜单隔离测试：`python3 z62_extensions/tools/build.py --raw-menu-test --no-loaded-indicator --output artifacts/raw-menu-only-qemu-v1/Z62APP.BIN`；后者使用内存状态，不访问卡配置后端、不安装 RAW 采集 hooks，不能证明持久化或录像功能。
- `tools/qemu_module_image.py` 将 Z62APP 转成 qemu-expeed 的可重定位 RAM 镜像；使用现有 `run_emulator.sh` 的加载/调用入口，不修改原厂固件镜像。原厂调用链与测试边界见 `docs/menu-refresh-qemu.md`。QEMU 通过不等于真机验证。

## 工具与模拟器用法

- 构建、地址映射、固件解密/签名、qemu-expeed 调用和 Unicorn 验证等常用工具的用法、来源及注意事项见 `docs/TOOLS.md`。进行地址映射、升级包构建或 QEMU 测试前先查阅该文档；其中区分了本项目工具、移植自 `JKWTCN/z7ii-extensions`（MIT）的代码和第三方 `abaeyens/qemu-expeed`（GPL-2.0-or-later）模拟器。

## 修改后的基本验证

- Python 工具修改后运行 `python3 -m py_compile <修改的.py文件>`。
- C 模块修改后使用对应 `z62_extensions/tools/build.py` 选项实际构建，不以静态检查代替构建。
- 运行 `git diff --check`；如果项目存在覆盖本次代码的自动化测试，再运行相应测试。
- 构建成功不等同于真机验证。没有真机结果时明确注明待测，不声称已验证相机稳定性或性能提升。

## 文档撰写指南

- **README.md 与 README.en.md**：`README.md` 由用户维护，未经明确要求不要改动正文；仅允许在用户授权时修改功能表中的使用文档链接。`README.en.md` 必须忠实翻译当前 `README.md`（结构、功能表、安装步骤、命令与风险提示保持一致），不增删用户未写的承诺；README.md 更新后同步重译。
- **每个功能一个独立文档**：放在 `docs/<feature>.md`（当前：`portrait-ui.md`、`recording-duration.md`、`video-orientation.md`、`raw-video.md`、`opengate.md`、`waveform.md`、`exposure-index.md`、`framing-guide.md`）。不要把多个功能合并回单篇大文档；`docs/module-usage.md` 已不再使用。
- **中英文放在同一文件**：中文在前，英文放在同一文件下方并以 `# English` 标题分隔；文件顶部使用 `**中文** | [English](#english) | [返回首页](../README.md)`，英文部分顶部使用 `[中文](#<中文标题锚点>) | **English** | [Back to home](../README.en.md)`。不再创建单独的 `.en.md` 文件。
- **功能文档基本结构**：功能说明/行为、适用条件与范围、菜单路径与使用步骤、参数或行为细节、已知限制、排查、对应构建参数与相关文档链接。只写当前代码和发布包实际支持的行为；未真机验证或实验性内容必须明确标注，不得把推测写成已确认结论。
- **链接与锚点**：README 功能表的每个链接必须指向实际存在且可解析的文件/锚点；修改文档文件名或标题时同步更新链接，避免破坏用户已有链接；新增或删除功能时同步更新 README 功能表（正文需授权）、独立文档、README.en.md 翻译以及索引/交叉链接。
- **内容一致性**：菜单名称、按钮、命令、路径、构建参数、文件名、发布哈希和已验证状态必须与当前源码/发布包/manifest 一致；功能行为变更后检查并更新相关文档。
- **历史记录**：`docs/research-notes.md` 作为研究与真机验证历史保留，不因文档重构删除其中的历史证据；新的重要结论仍需追加记录。
- **完成后检查**：运行 `git diff --check`，检查本地 Markdown 链接/锚点可解析，只提交本次文档重构相关文件；若包含用户未提交的 README 改写，需在交付说明中明确说明。
