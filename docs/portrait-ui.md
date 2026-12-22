**中文** | [English](#english) | [返回首页](../README.md)

# 竖屏 UI

适用于 Nikon Z 6II C 1.70。相机转为竖拍方向后，模块会旋转后屏拍摄信息和已适配的菜单，并同步部分拍摄界面的触控区域。

## 功能说明

- 根据机身方向旋转后屏的拍摄信息（快门、光圈、ISO、曝光标尺、电量等）。
- 旋转已适配的菜单，包括设定根菜单及部分二级页面、i 菜单（支持 4×3 布局）。
- 同步部分拍摄界面的触控区域，使触控选择与旋转后的布局一致。
- 场景图像本身保持原方向；实体 MENU、回放页面及尚未适配的覆盖层仍保持原厂布局。
- 只保留一份共享配置存储与配置 API，不创建第二个根菜单发布任务，避免竖屏菜单与其他模块配置竞争。

## 使用步骤

1. 安装[全功能模块](../README.md#第三步安装全功能模块)。已安装相同加载器时只需更新卡根目录的 `Z62APP.BIN`。
2. 开机后把相机转为竖拍方向（左转或右转均可），等待后屏刷新。
3. 检查拍摄信息、曝光参数调整、方向键/触控选择以及 i 菜单是否随方向旋转。
4. 转回横拍方向，确认界面恢复原厂横向布局。

## 使用范围与排查

- 该功能作用于后屏（LCD）的拍摄界面和已适配菜单；EVF、回放及未适配页面保持原厂布局。
- **某个页面或覆盖层没有旋转**：这属于尚未适配的页面，原厂布局仍然可用；先退出该页面并确认基础拍摄操作正常，不要据此判断相机状态异常。
- **旋转后触控位置不对**：确认使用的是已适配的拍摄页面或 i 菜单；未适配页面的触控仍按原厂布局工作。
- 若竖拍时画面异常，先转回横拍确认模块加载正常，再分别测试左转和右转。

自行构建时启用 `--portrait`；已验证的发布构建使用 `--portrait --portrait-live-invalidate-probe-hook` 路径。详见[构建说明](building.md)。

---

# English

[中文](#竖屏-ui) | **English** | [Back to home](../README.en.md)

# Portrait UI

For Nikon Z 6II C 1.70. When the camera is turned to portrait orientation, the module rotates rear-LCD shooting information and supported menus, and updates touch regions on supported shooting screens.

## What it does

- Rotates rear-LCD shooting information (shutter speed, aperture, ISO, exposure scale, battery, and similar indicators) with camera orientation.
- Rotates supported menus, including the Setup root menu, some secondary pages, and the i menu (4×3 layout).
- Maps supported shooting touch regions so selection matches the rotated layout.
- The scene image itself keeps its original orientation. The physical MENU, playback pages, and unsupported overlays retain their native layout.
- Uses one shared configuration store and API without creating a second root-menu publishing task, avoiding conflicts with other module configuration menus.

## Usage

1. Install the [full-feature module](../README.en.md#step-3-install-the-full-feature-module). If the same loader is already installed, only update `Z62APP.BIN` in the card root.
2. Turn the camera on, rotate it to portrait orientation (either left or right), and wait for the rear LCD to refresh.
3. Check that shooting information, exposure adjustments, the multi-selector/touch selection, and the i menu rotate with orientation.
4. Return to landscape orientation and confirm the native landscape layout is restored.

## Scope and troubleshooting

- This feature covers the rear LCD shooting interface and supported menus. The EVF, playback, and unsupported pages keep the native layout.
- **A page or overlay is not rotated**: it is not adapted yet and the native layout remains usable. Exit that page and confirm basic shooting controls before assuming anything is wrong with the camera.
- **Touch positions seem wrong after rotation**: make sure you are on a supported shooting page or the i menu. Unsupported pages retain native touch mapping.
- If the portrait screen looks wrong, first return to landscape to confirm normal module loading, then test left and right portrait orientations separately.

For custom builds, enable `--portrait`; the validated release build uses the `--portrait --portrait-live-invalidate-probe-hook` path. See the [build guide](building.md) (Chinese).
