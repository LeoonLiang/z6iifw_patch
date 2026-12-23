**中文** | [English](#english) | [返回首页](../README.md)

# 电量百分比

Z6II C 1.70 实验功能。取景后屏左下角显示透明底电池框与百分比。仅在原厂电池图层可见且有有效读数时显示。照片、视频待机和录制共用开关。

## 使用与检查

1. 已有兼容加载器时，备份卡上的 Z62APP.BIN 和 Z62MOD.CFG。写卡完成后关机并取出电池，再换入测试模块。请勿把模块当成固件升级包。
2. 打开「设定菜单 → Battery percent → On」。默认 Off。该项与 RAW、EI 等共用 Z62MOD.CFG，保存失败时保持原值。菜单使用英文。
3. 返回后屏取景，与原厂电池信息页对照。可见期间约每秒采样一次，供电槽标志改变时重新采样。读数超过 100 或手柄槽无效时停止显示。切到 Off 后检查原厂显示是否恢复。
4. 分别检查半按对焦、切换 DISP、横竖旋转、菜单、回放、取景器、录像启停和重启。确认低电量警告仍可见。如出现残影或异常，关闭功能或断电后换回备份。

原厂电池图标因按下录像键或切换 DISP 而消失时，百分比也应消失。若图标在录像中仍可见，百分比应继续显示。原厂文字或矩形重绘时，模块在同一绘制列表中更新数字。

模拟器已验证原厂图层持续隐藏时不会单独出现百分比。模拟控件测试覆盖回调、显隐切换和解绑。用户已反馈同步版在 Z6II 真机测试通过。未提供逐项测试记录，竖屏、手柄 A/B、低电量警告和配置持久化的覆盖范围尚未确认。

## 构建

在项目根目录运行。第一条生成单项测试版，第二条沿用当前发布清单的其余编译选项。

```sh
python3 z62_extensions/tools/build.py --battery-percent --output artifacts/battery-sync-lcd/Z62APP.BIN
python3 z62_extensions/tools/build.py --battery-percent --portrait-live-invalidate-probe-hook --movie --video-rotation --waveform --raw12-video --raw12-video-source-trace --raw12-video-queue-trace --raw12-video-direct-write --raw12-video-advance2 --raw12-video-mxic-test --raw12-video-mxic-window --opengate --opengate-mov --raw12-hook-priority 8 --raw12-card-priority 10 --raw12-card-core 2 --output artifacts/battery-sync-full/Z62APP.BIN
```

[验证记录](research-notes.md#battery-sync-c170)

# English

[中文](#电量百分比) | **English** | [Back to home](../README.en.md)

# Battery percentage

Experimental Z6II C 1.70 rear LCD overlay for photo and movie live view. The percentage follows native battery layer visibility in photo, movie standby and recording. Starting a recording hides the percentage only if the camera hides its battery icon. Native text and rectangle redraws schedule a repaint of the percentage.

Use the build commands above with a compatible loader. Back up Z62APP.BIN and Z62MOD.CFG. Wait for writes to finish, switch off and remove the battery before swapping modules. Select **Setup menu → Battery percent → On**. The default is Off. Settings share Z62MOD.CFG. A failed save leaves the previous state in effect.

Compare the reading with Battery info. Sampling runs roughly once per second and on supply slot changes. Invalid readings hide the overlay. Check focus, DISP, rotation, menus, playback, EVF, recording, reboot and low battery warnings. QEMU verified that an inactive native icon stays hidden through recording transitions. Mock controls covered callback chaining, visibility changes and restoration. The tester reported a successful Z6II hardware test of the synchronized overlay. Coverage of grip labels, rotation, low battery warnings and card persistence was not reported. Choose Off or restore the backup if anything looks wrong. Avoid critical shoots with this build.

[Verification notes](research-notes.md#battery-sync-c170)
