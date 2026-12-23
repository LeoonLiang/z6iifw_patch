**中文** | [English](README.en.md)

# z6ii-cinematic

![enbyware](https://pride-badges.pony.workers.dev/static/v1?label=enbyware&labelColor=%23555&stripeWidth=8&stripeColors=FCF434%2CFFFFFF%2C9C59D1%2C2C2C2C)

适用于 **Nikon Z 6II、C 固件 1.70** 的原生 SD 模块加载器与扩展模块。项目与尼康官方无关，仅支持这一机型和版本，不要用于其他相机或固件。

**修改固件和运行原生模块存在死机、数据丢失或无法启动的风险。安装前请备份照片和存储卡，并确保相机电量充足。**

## 功能列表

| 功能 | 模块内容 | 使用文档 |
| --- | --- | --- |
| 竖屏 UI | 旋转 LCD 拍摄信息、触控区域和已适配菜单 | [竖屏 UI 使用说明](docs/portrait-ui.md) |
| 解除录像时长限制 | 按存储卡容量计算普通录像可用时长 | [录像时长说明](docs/recording-duration.md) |
| 固化视频方向 | 将开档时的机身姿态写入 MOV/MP4 视频轨元数据 | [视频方向说明](docs/video-orientation.md) |
| 12bit RAW 视频 | 连续 RAW 录制为 ZRV v13；12bit 1080p60 已验证可用，单 ZRV 与同时录制 MOV 均正常（4K 未测试） | [RAW 视频使用说明](docs/raw-video.md) |
| OpenGate 视频 | OpenGate 24p/25p/30p/50p/60p 视频档位，3:2 全画幅预览与 MOV 2016×1344 录制；实测 24p-60p 录制正常，3:2 画幅辅助线与隐藏原厂 16:9 框正常 | [OpenGate 视频说明](docs/opengate.md) |
| 实时亮度波形图 | 在照片和视频模式下，用后屏查看画面各位置的明暗分布 | [波形图使用说明](docs/waveform.md) |
| 曝光指数（EI） | RAW 视频专用 ARRI 风格评级型 EI：ISO100 组 EI 100–400、ISO800 组 EI 800–3200，1/3 挡步进；预览增益、EI 常驻指示与 ZRV `ZEI1` 元数据（DNG 写入 BaselineExposure） | [EI 模式说明](docs/exposure-index.md) |
| 画幅辅助线 | 照片和视频模式后屏实时取景叠加 1:1、4:3、2:1、2.35:1、3:1 构图辅助线 | [画幅辅助线使用说明](docs/framing-guide.md) |
| 电量百分比 | 后屏电池图标旁显示电量百分比，跟随原厂电池图层显隐，可在「设定菜单 → Battery percent」开关 | [电量百分比使用说明](docs/battery-percent.md) |
| 取景网格 | 把原生「取景网格」页改写为样式选择器（Off/4x4/3x3/Golden ratio，可选 2×2）并在实时取景叠加网格线；移植自 z6iifw_patch，真机验证已通过（2026-12-22） | [取景网格使用说明](docs/grid-guide.md) |

## 安装教程

### 准备

1. 一台运行 **C 1.70** 的 Nikon Z 6II。
2. 尼康原厂 `Z6_2_0170.bin` 升级包；项目不附带原厂固件。
3. 一张已备份的存储卡，以及电脑上的 Python 3。

### 第一步：生成 SD 模块加载器固件

在项目根目录执行：

```sh
python3 tools/build_loader_firmware.py /path/to/Z6_2_0170.bin \
  --output release/Z6_2_0170_loader.bin
```

将 `/path/to/Z6_2_0170.bin` 替换为原厂文件的实际路径。脚本会检查原厂包哈希，应用内置的二进制加载器补丁，并验证模块 CRC、包 CRC、签名及解密回读结果。只有全部检查通过才写入输出文件。

当前版本正确输出的 SHA-256 为：

```text
aa5e2e8599f9126e92476c64e7de7c966d662d101e7d9ab19a358d1bb19ceacf
```

macOS 可运行 `shasum -a 256 release/Z6_2_0170_loader.bin` 核对，Linux 使用 `sha256sum`。若输出已存在，确认可以替换后添加 `--force`；脚本不会覆盖输入的原厂固件。

### 第二步：安装加载器

1. 将生成的 `Z6_2_0170_loader.bin` 复制到存储卡根目录。
2. 断开 USB 连接，在相机中选择「设定菜单 → 固件版本 → 升级固件」，确认升级。
3. 升级完成后删除卡上的加载器升级包。

已经安装过相同加载器时，不必重复此步骤。

### 第三步：安装全功能模块

1. 删除存储卡根目录已有的 `Z62APP.BIN`，不要直接依赖覆盖写入。
2. 将最新版 `release/Z62APP.BIN` 文件复制到存储卡根目录，文件名保持不变。
3. 等待存储卡访问结束，关机后重新开机。

### 停用或恢复

- **停用扩展功能**：删除存储卡根目录的 `Z62APP.BIN`，完整关机后重新启动。
- **移除加载器**：刷回尼康原厂 Z6II C 1.70 升级包。
- **模块异常**：关机并取出存储卡后重新启动；不要在相机仍访问存储卡时拔卡。

## 特别感谢

+ [qemu-expeed](https://github.com/abaeyens/qemu-expeed)
+ [z7ii-extensions](https://github.com/JKWTCN/z7ii-extensions)
+ @Cookie-co0

## Star History

[![Star History Chart](https://api.star-history.com/svg?repos=xioi/z6ii-cinematic&type=Date)](https://star-history.com/#xioi/z6ii-cinematic&Date)
