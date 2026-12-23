**中文** | [English](#english) | [返回首页](../README.md)

# 取景网格

把相机原生的「取景网格」设置页（原厂只有开/关两行）改写为样式选择器，并按所选样式在实时取景上叠加网格线。适用于 Nikon Z 6II C 1.70。本功能自 z6iifw_patch 项目移植；QEMU 已验证页面改写、标签与描述符转换，**真机验证已于 2026-12-22 通过（Z6II C 1.70，见[研究笔记](research-notes.md)）**。注意 qemu-expeed 不合成网格叠加层，模拟器里看不到网格线属正常现象。

本功能与[画幅辅助线](framing-guide.md)（`--waveform` 的 Framing guide）相互独立：画幅辅助线自绘裁切参考框，取景网格改写原厂页面与原生画线通道；两者可同时使用。取景网格**不裁切照片、MOV/MP4 或 ZRV RAW 文件，也不改变文件的画幅或元数据**。

## 菜单与使用步骤

1. 安装含 `--grid` 的模块。已安装相同加载器的相机只需更新卡根目录的 `Z62APP.BIN`。
2. 打开 MENU，进入原厂的取景网格设置页（即原本只有「开/关」两行的那一页）。该页已被改写为样式列表：
   - 默认 4 行：`Off`、`4x4`、`3x3`、`Golden ratio`；
   - `--grid-2x2` 构建为 5 行：`Off`、`2x2`、`3x3`、`4x4`、`Golden ratio`。
3. 选中样式按 OK 保存，返回实时取景查看叠加效果。

行标签为英文 ASCII（`Off`/`4x4`/`3x3`/`Golden ratio`/`2x2`），不随相机菜单语言变化；这是移植版在非本地化构建下的回退行为。

## 样式含义

- `Off`：关闭网格（调用原厂关闭桩，网格属性 0x112d 写 0）。
- `4x4`：3+3 条等分线。
- `3x3`：三分法构图线。
- `Golden ratio`：黄金分割构图线。
- `2x2`（仅 `--grid-2x2` 构建）：四等分线。

几何改写由 `grid_geometry.h` 的 `grid_transform` 完成：拦截显示任务的网格绘制包，重写其 48 字节线描述符；该变换幂等，重复调用不改变字节。

## 持久化与开机恢复

- 所选样式通过模块配置写入 `Z62MOD.CFG`（与竖屏 UI 等设置同一机制）。
- 开机时读取相机原生网格开关：原生为「关」时从 `Off` 启动；原生为「开」且存在有效的已存样式时恢复该样式，否则默认 `4x4`。
- `--no-module-config` 或 `--grid-qemu-test` 构建不访问卡上配置服务，样式仅保存在内存，重启不保留。

## 已知限制

- **真机验证已通过（2026-12-22，用户确认）。** 源项目的 QEMU 回归只覆盖门禁、页面/header 改写、分发 hook、标签池与描述符转换；qemu-expeed 的画面输出不合成网格叠加层（源项目运行 #14 的决定性结论），因此模拟器无法验证本功能，真机结论以 2026-12-22 的验证记录为准（见[研究笔记](research-notes.md)）。
- 移植自 Z7II 移植的阶段 1：未包含 CUSTOM_DISP 显示跟随路径与卡端轨迹导出。
- 原生页对象或 header 形状与 C 1.70 不符时，模块返回 5 并放弃安装，不改动任何内存；不要在其他机型或固件版本上使用。

## 排查

- 页面没有被改写：确认构建包含 `--grid`，且固件为 Z6II C 1.70。
- 模块返回 5：`grid_ready`/`z62_grid_menu_ready` 门禁未通过（分发槽或页面形状不匹配）。
- 模拟器里看不到网格线属正常现象：qemu-expeed 不合成叠加层；真机请先确认样式不是 `Off` 且处于实时取景。

## 构建参数

| 参数 | 说明 |
| --- | --- |
| `--grid` | 启用取景网格功能 |
| `--grid-2x2` | 追加 2×2 第五行（需 `--grid`） |
| `--grid-qemu-test` | QEMU 隔离测试：跳过卡配置 I/O，仅内存（需 `--grid`） |
| `--grid-probe` | QEMU 采集路径诊断计数（需 `--grid`） |
| `--grid-direct-test` | 绕过菜单直接开启原生网格的诊断（需 `--grid --grid-probe`） |
| `--grid-direct-off` | 强制关闭原生网格的诊断基线，与 `--grid-direct-test` 互斥（需 `--grid --grid-probe`） |
| `--grid-direct-style N` | `--grid-direct-test` 强制的样式（0=off 1=4x4 2=3x3 3=golden 4=2x2；需 `--grid-direct-test`） |

详见[构建说明](building.md)。

---

# English

[中文](#取景网格) | **English** | [Back to home](../README.en.md)

# Framing grid

Rewrites the camera's native framing-grid setup page (stock: only On/Off) into a style selector and overlays grid lines on live view for the selected style. For the Nikon Z 6II C 1.70. Ported from the z6iifw_patch project; QEMU verified the page rewrite, labels, and descriptor transforms, and **the feature was verified on camera on 2026-12-22 (Z6II C 1.70; see [research notes](research-notes.md))**. Note that qemu-expeed does not composite the grid overlay layer, so no grid lines appear in the emulator — that is expected.

This feature is independent of the [framing guides](framing-guide.md) (`--waveform` Framing guide): framing guides draw custom crop reference lines while the framing grid rewrites the stock page and the native line-drawing channel; both can be used together. The framing grid **does not crop photos, MOV/MP4, or ZRV RAW files and does not change recorded dimensions or metadata**.

## Menu and usage

1. Install a module built with `--grid`. If the same loader is already installed, only update `Z62APP.BIN` in the card root.
2. Open MENU and enter the stock framing-grid setup page (the page that originally had only On/Off). It has been rewritten into a style list:
   - 4 rows by default: `Off`, `4x4`, `3x3`, `Golden ratio`;
   - a 5-row build with `--grid-2x2`: `Off`, `2x2`, `3x3`, `4x4`, `Golden ratio`.
3. Select a style and press OK, then return to live view to see the overlay.

Row labels are English ASCII (`Off`/`4x4`/`3x3`/`Golden ratio`/`2x2`) and do not follow the camera menu language; this is the fallback behavior of the ported non-localized build.

## Style meanings

- `Off`: disables the grid (calls the stock OFF stub, writes 0 to grid property 0x112d).
- `4x4`: three plus three equally spaced lines.
- `3x3`: rule-of-thirds composition lines.
- `Golden ratio`: golden-ratio composition lines.
- `2x2` (`--grid-2x2` builds only): quarter lines.

The geometry rewrite is performed by `grid_transform` in `grid_geometry.h`: it intercepts grid-drawing packets on the display task and rewrites their 48-byte line descriptors. The transform is idempotent; repeated calls change no bytes.

## Persistence and startup restore

- The selected style is written to `Z62MOD.CFG` through the module configuration (the same mechanism as the portrait UI and other settings).
- At startup the camera's native grid switch is read: when the native switch is Off the grid starts from `Off`; when it is On and a valid saved style exists that style is restored, otherwise the default is `4x4`.
- Builds with `--no-module-config` or `--grid-qemu-test` never touch the card configuration service; the style stays in memory only and is not preserved across restarts.

## Known limitations

- **Verified on camera (2026-12-22, user confirmation).** The source project's QEMU regression only covers the gating, page/header rewrite, dispatch hooks, label pool, and descriptor transforms; qemu-expeed does not composite the grid overlay layer (the decisive conclusion of source run #14), so the feature cannot be validated in the emulator — the camera result of 2026-12-22 is the reference (see [research notes](research-notes.md)).
- Ported from phase 1 of the Z7II port: the CUSTOM_DISP display-follow path and the card trace export are not included.
- If the native page object or header layout does not match C 1.70, the module returns 5 and aborts the install without changing any memory; do not use it on other camera models or firmware versions.

## Troubleshooting

- The page is not rewritten: confirm the build includes `--grid` and the firmware is Z6II C 1.70.
- The module returns 5: the `grid_ready`/`z62_grid_menu_ready` gate failed (dispatch slot or page layout mismatch).
- Not seeing grid lines in the emulator is expected: qemu-expeed does not composite the overlay layer. On camera, first confirm the style is not `Off` and you are in live view.

## Build parameters

| Parameter | Description |
| --- | --- |
| `--grid` | Enable the framing-grid feature |
| `--grid-2x2` | Add the 2x2 fifth row (requires `--grid`) |
| `--grid-qemu-test` | Isolated QEMU test: skip card config I/O, memory only (requires `--grid`) |
| `--grid-probe` | QEMU capture-path diagnostic counters (requires `--grid`) |
| `--grid-direct-test` | Diagnostic that bypasses the menu and enables the native grid directly (requires `--grid --grid-probe`) |
| `--grid-direct-off` | Diagnostic baseline forcing the native grid OFF, mutually exclusive with `--grid-direct-test` (requires `--grid --grid-probe`) |
| `--grid-direct-style N` | Style forced by `--grid-direct-test` (0=off 1=4x4 2=3x3 3=golden 4=2x2; requires `--grid-direct-test`) |

See the [building guide](building.md) for details.