# Z6II RAW 录像菜单二级选项页调查

## 目标与当前结论

RAW 录像根菜单项可以显示并响应点击，但二级“是/否”页面没有正常打开。此报告记录 Z6II C1.70 的地址映射、原厂页查找与 setup 切换链，以及 MPD v1 两组真机采样。

目前可以确认原厂有页查找器、索引转换器和带页面生命周期处理的 setup helper；但尚未证明 `0x123F6230` 一带的 ROM descriptor 对应哪一个运行时页，也未确认 RAW 页面应使用的索引、choice header、行表、事件表或回调 ABI。因此不能据此改菜单结构或调用原厂切页 helper。

## 固件与复现环境

- 目标为 Z6II C1.70。`firmware/Z6_2_0170.bin` SHA-256：`5a9640b4c07abe1ecbf5a52655cbec6b893bba045bb2a1a1d21055b9f8f9d06d`。
- 对照为 Z7II C1.70。`firmware/Z7_2_0170.bin` SHA-256：`fc0e94f57500a1f0e287c6b9a036c81a5ffceccb8432a377d645b3fa35a19b6a`。
- 解包后的 Z6II 主模块 `eg1850_mas_01700` SHA-256：`bb83613121f843d65101da936d942acdc513d86dbd3abc26259d0d870d03f5d4`；Z7II 主模块 SHA-256：`478caf02dba41fa9144c0c4b6e1a051dc556d40e51a79a308bdd1169efb9dbbe`。输入镜像位于 `/tmp/z62-stock-unpack/eg1850_mas_01700` 和 `/tmp/z72-eg1840_mas_01700`。
- 地址映射脚本 `z62_extensions/tools/map_addresses.py` 结合代码和 literal-pool 锚点，不采用统一 `B1 → C1` 偏移。定点反汇编命令使用 `arm-none-eabi-objdump -D -b binary -marm -Mforce-thumb --adjust-vma=0x10020000`；Thumb-2 BL 调用点采用受限编码扫描。
- Ghidra 12.2 上游导出脚本因重复 MMIO 区块冲突失败；临时定点脚本没有为未分析 ROM 自动产生全局数据引用。全量 headless 分析运行八分多钟没有有效数据库进展后停止。没有可用的全局 xref 结果；不能把缺少 Ghidra xref 当成无引用。

## Z7II 地址候选及其限制

- 对 Z7II RAM 地址 `0xB18545FC` 做映射时，Z7II 主模块有 literal 引用 `0x1245625C`，Z6II 中没有该地址字面量。邻近锚点候选落在 Z6II `0x116CAD50`（内容为 `1`）和 `0x116CDE60`（内容为 `0`），都没有证据表明是 header 映射。
- Z6II `portrait_menu.c` 与旧 RAW 菜单代码重复使用 `0xB18545FC`，不是两份独立证据。Z7II 竖屏代码检查的后续字段 `0x117CCFE8/0x117D4F34` 与 Z6II 旧代码假设的 `0x117D23AC/0x117DA618` 不同。
- 映射器在 `0x10620CCF`、`0x1063DD8B` 等位置产生的局部字节命中不等于函数入口或 ABI 对应：`0x10623EDE`、`0x1064115E`、`0x1063DD8B` 均落在函数尾段或 dispatcher 内部。其它 `0x1063BB9B`、`0x10637877`、`0x1063941D`、`0x1063DE25` 候选也不能仅凭片段匹配认定语义。

## Z6II C1.70 原厂页查找和 setup 切换

### 页查找与索引转换

- 页查找函数 Thumb 入口为 `0x10620CCF`，指令边界 `0x10620CCE`。它检查 `kind < 8`，从 literal `0x10620E30` 读取 RAM 基表指针 `0xC201BDD8`，并计算 `base[kind] + index * 44`；非法 kind 返回 0。与 Z7II `0x1061DAAF` 的完整函数体匹配。这个结论来自函数边界与完整实现，不是早先误认的尾部字节匹配。
- 原厂 setup 事件处理路径读取对象 `+0x16` 的 byte，调用 `0x1061DC8C` 转换，再以 kind 2 调用页查找器；lookup 返回值保存到对象 `+8`。因此旧代码直接使用 `(2,0)` 未复现完整的原厂索引转换路径。
- `0x1061DC8C` 按输入 byte 从栈上 4 个 32-bit 值中索引，结果是 16-bit 值。常量由 literal `0x1061DDF0` 指向的 RAM `0xC2033520` 提供；等价数据引用也出现在 `0x1061E260` 附近的内嵌指令中。函数所需的是 8 个 halfword（4 个 word），不是 4 个 halfword。固件镜像不能提供该 RAM 的运行时内容。

### Setup dispatcher 与切换 helper

- `0x1063DDA4` 是事件 dispatcher 的函数入口。它将 `0x435–0x43E` 映射为逻辑范围索引，`0x440` 另走特例；其它事件由后续注册表查询/解析处理。它不是 `(kind,page_id)` 页面导航 API。旧调用目标 `0x1063DD8B` 位于另一个处理函数内部，不是有效的可直接调用入口。
- 有效的 setup helper Thumb 入口是 `0x1063D8D3`（指令边界 `0x1063D8D2`）。原厂两个调用点 `0x10596B4C` 和 `0x106A6586` 都先将 `0x440` 交给 dispatcher，再以 `r0=2`、`r1=dispatcher 返回值` 调用 helper。
- helper 内部执行 lookup，替换页面与父/子对象链接，处理多个固定偏移（包括 `+0x0C`、`+0x24`、`+0x28`）并运行初始化、更新、事件和恢复流程。它是原厂完整页面生命周期，不是可从外部回调裸调的简单切页函数。即使把旧地址换成该 helper，也不能证明自制页满足其结构和生命周期要求；误用可能破坏对象或令菜单挂起。
- 索引查表函数 `0x1063F448` 与事件 dispatcher `0x1063DDA4` 职责不同。只找到 lookup 或 dispatcher 的调用点，不足以证明 choice 页的 header、行、event map 与 callbacks。

### ROM descriptor 序列

Z6II 主模块 `0x123F6230` 起存在 32-byte 步长的数据序列。`0x123F6230` 的前六个 word 为 `[0x9008,0x118827BC,0x117D23AC,0x117DA618,0x118173A0,0x00020002]`；下一条真实记录从 `0x123F6250` 起，前六个 word 为 `[0x1008,0x118824DC,0x117D246C,0x117DA650,0x118173A8,0x00040005]`；`0x123F6270` 起记录的前六个 word 为 `[0x9008,0x118824CC,0x117D41CC,0x117DA6DC,0x118173BC,0x00030003]`。`0x123F6260` 是记录内部，不是边界。

这些记录的字段形式相似，但语义和消费者尚未确认。`0x123F6230`/`0x123F6270` 完整地址未在主模块中找到直接字面量引用；字段地址各自仅在记录中出现。由于没有全局分析结果，不能据此断言它们没有消费者，也不能认定 `0x123F6230` 是 Yes/No 模板或运行时应传入的 header。事件字段指向连续数据，不是已证实的“两行指针数组”；旧代码从错误结构假设读出的 `0x117F526C`/`0x117F536C` 不能称为事件映射。

## 旧实现的风险

旧版 `z62_extensions/sdk/module_config.h` 的 choice 流程将 `0xB18545FC` 当成 6-word header，按假设解引用 rows/maps、以 `0x31A` 校验 event map、复制 `0x10969C14` 的 callback，并直接调用 `0x10620CCF(2,0)` 和 `0x1063DD8B(2,0)`。这些地址/结构假设没有由 Z6II 原厂消费者闭环证明。真机曾读到 `S0=0xAAEAAAAA`；它只能说明旧假设地址处读数不符合预期，不能单独判定地址别名、合法 header 或具体故障原因。

## MPD v1 只读诊断与两组真机样本

MPD v1 模块只采样固定 RAM 区 `0xC2033520` 的 8 个 halfword，每秒一次、共 60 次；写出 MPD RST/RSS，不读取页面指针、不调用 lookup/dispatcher/setup helper、不写菜单对象、不触发事件。独立构建选择为 `--menu-page-diag`，真机步骤见 `artifacts/menu-page-diag-v1/README.md`。RST 为 64-byte 小端头加 60 条 32-byte 记录，共 1984 bytes；RSS 为四个 32-bit word。

两组用户提供的文件均完整：

| 样本 | RSS words | RST | 表值 | 计数器跨度 |
|---|---|---|---|---|
| 第一次 `MPD000` | `[0x3144504D,0,0,0x7C0]` | 1984 bytes，magic/version/count/address 正确 | 60/60 条记录的 8 项全为 0，无变化 | `2,845,172,691 ticks`，约 59.274 秒 |
| 第二次 `MPD000` | `[0x3144504D,0,0,0x7C0]` | 1984 bytes，magic/version/count/address 正确 | 60/60 条记录的 8 项全为 0，无变化 | `2,837,599,538 ticks`，约 59.117 秒 |

两组 RSS 都记录 write result=0、close result=0、预期长度 `0x7C0`；采样间隔约 1 秒，RST 长度和记录可完整解析。两组样本共同证明：**各自约一分钟的后台采样窗口中，该 RAM 区读为零且稳定**。附件未包含“采样时是否始终处于某个原厂 Yes/No 页面”的操作记录，故不能把样本解释成页面活动状态。即便第二次确实在该页停留，零值也只表示页面进入没有改写该区；不能据此断言页面不经过该转换函数或该 RAM 区语义无效。

不要继续只为等待该表值变化而重复采样。下一步应追 `0x1061DC8C` 的输入来源和返回索引如何用于 lookup、RAM 区的初始化/写入路径，以及原厂 Yes/No 页实际的运行时对象。未经确认的页面指针不能由模块猜测并解引用。

**实际应用与 worker 返回问题（2026-12-15）：** MPD v1 曾实际构建并在真机上运行两次，得到上表两份完整的 `MPD000.RST/.RSS`，因此它属于已实际使用过的诊断模块；但它不在默认 `release/Z62APP.BIN` 中（manifest `menu_page_diag=false`），当前本地 `artifacts/` 也没有保留 `menu-page-diag-v1` 产物。`mpd_worker` 写完文件后原本直接 `return`；与常驻模块的 `for(;;)` worker 不同，T-Kernel 任务入口直接返回属于未验证风险。已改为写入 `mpd_done=1` 后进入 `for(;;) sleep(1000)` 常驻循环，采样格式不变，修改后的模块尚未重新真机验证。

## Z7II 多页菜单调用链定点对照（2026-12-04）

输入仍为上述两份主模块镜像，SHA-256 分别为 `478caf02dba41fa9144c0c4b6e1a051dc556d40e51a79a308bdd1169efb9dbbe`、`bb83613121f843d65101da936d942acdc513d86dbd3abc26259d0d870d03f5d4`。以仓库 `z62_extensions/tools/map_addresses.py` 的 `code_matches`/`normalized_matches` 做候选搜索（环境 `/Users/floweylyu/Projects/nikon-fw-key-tool/.venv/bin/python`，capstone 5.0.7），再用 `arm-none-eabi-objdump -D -b binary -marm -Mforce-thumb --adjust-vma=0x10020000 --start-address=... --stop-address=...` 核对函数边界。系统 `python3` 未安装 capstone，直接导入映射脚本失败；改用已有虚拟环境，不变更依赖。

- Z7II RAW 菜单在 `other_researches/z7ii-extensions/plugins/movie_raw/movie_raw_native_menu.h:250` 调用 `0x1063ab75(2,1088)`。反汇编显示 `0x1063ab74` 是 wrapper：先 BL `0x1063a7a6`，若返回非零再调用提示路径；Z6II `0x1063dd8a` 是结构相似的 wrapper，先 BL `0x1063d9be`，再根据返回走提示路径。映射器对 wrapper `0x1063ab74` 本身没有找到前缀/归一化命中；不能仅凭结构相似宣布 ABI 或语义完全相同。内部函数 Z7II `0x1063a7a6` → Z6II `0x1063d9be` 有 12 字节唯一前缀匹配，Z6II 内部又通过 `0x1063f4c6` 查当前页、`0x10620cce(kind,index)` 查目标页，并在条件分支调用 `0x1063d8d2`。这说明 wrapper 不是简单的 `(kind,index)` 页面替换 API，也不能用 Z7II 页号 `1088` 代替 Z6II 页号。
- Z7II `0x1061daaf` → Z6II `0x10620ccf` 有 64 字节前缀匹配，后者查页表；Z7II `0x10638983` → Z6II `0x1063bb9b` 有 48 字节前缀匹配；Z7II `0x1063ac0d` → Z6II `0x1063de25` 有 32 字节前缀匹配；Z7II `0x1063bf77` → Z6II `0x1063f18f` 只有归一化候选。字节对应仅支持定位候选，不能证明这些初始化/选中项函数适合模块裸调，尤其未确认传入对象生命周期。
- 对 Z7II `0xB18545FC`，映射脚本只找到 Z7II 主模块中的 literal `0x1245625C`，Z6II 无有效投票；Z7II `0xB2BC2D0C` 在镜像里没有直接 literal 引用。布局候选 `0x1187C500` 出现多个归一化命中，并非唯一映射。原厂 `0x1061DC8C` 的 RAM 转换表仍是 8 halfword 的运行时数据，已采集的后台零值不能确定正在显示的页号。

**界限**：以上是静态函数入口和控制流证据，不是 Z6II 自制页面结构、空闲页号、事件表、显示回调 ABI 的闭环验证；不据此发布切页绑定或真机测试固件。下一步需要原厂 Yes/No 页活动时的运行时对象/页号快照与菜单回调现场，再成对检查结构和生命周期。

## MSD v1 固定地址只读快照模块（2026-12-04）

新增独立 `--menu-snapshot-diag --no-module-config` 构建组合，源码 `z62_extensions/sdk/menu_snapshot_diag.h`，交付物 `artifacts/menu-snapshot-diag-v1/Z62APP.BIN`、同名 JSON manifest 和同目录 README。静态依据：`0x1063F4C6` 先从 literal `0x1063F540` 取得 `0xC181C598` 并读取其中的 word，再调用 `0x1047442E`；目前只可称为当前页查找路径使用的全局槽候选，并不保证槽值就是直接页指针。固定读地址还包括旧代码中的 setup 页 `0xB2BBC6C8`（11 words）、setup header `0xC1853E24`（6 words）、索引 RAM 表 `0xC2033520`（8 halfword）。这些地址来自 Z6II C1.70 静态镜像/旧代码，不由采样结果推断页面语义；模块不调用查页/切页函数，不解引用采到的指针、不写菜单内存、不安装菜单，唯一文件写入是卡上的 RST/RSS。RST v1 结构与操作时间线见同目录 README。首次编译因局部零初始化引入未提供的 `__aeabi_memclr8` 而链接失败，改为显式循环初始化后以指定 build.py 选项成功构建；仅构建成功，尚未真机验证。下一步需提供原厂 Yes/No 页明确进入/退出时刻以及 RST/RSS，才可比较页活动前后的固定槽变化；不得将只读采样解释成自定义菜单已显示。

**实际应用状态（2026-12-15）：** MSD v1 只有构建成功记录，文档中没有真机 RST/RSS 样本，当前 `artifacts/` 也未保留 `menu-snapshot-diag-v1` 目录；默认发布 manifest 中 `menu_snapshot_diag=false`，因此 MSD 尚未实际用于真机采集。`msd_worker` 同样原本直接 `return`，已改为报告写完后 `for(;;) sleep(1000)` 常驻；尚未重新真机验证。

## 当前结论与下一步

1. 不把 `0xB18545FC` 改成 `0xC18545FC`，不放宽旧校验，也不把 `0x1063DD8B` 或 `0x1063D8D3` 当作可裸调用的跳页 API。
2. 对转换函数继续做静态反向追踪：识别调用者传入的 byte 来自哪个对象字段/事件，并追 RAM `0xC2033520` 的初始化与写入者；用受限地址范围/调用点扫描，不重启长时间无进展的全量 Ghidra 分析。
3. 若静态路径仍不足，使用已有 HMP/调试器能力获取原厂 Yes/No 页活动时的对象与 descriptor 指针。先验证映射区间和读取时机，再做只读快照；需要把原厂页快照和 RAW 根菜单 callback 现场成对记录。
4. 只有确认 descriptor 消费者、页索引、row/event/callback 布局及返回生命周期后，才改 choice 页实现并构建专门测试固件。当前 MPD v1 可交付用于固定表采样，但没有证明或修复二级页流程。
