**中文** | [English](#english) | [返回首页](../README.md)

# 固化视频方向

适用于 Nikon Z 6II C 1.70。普通内录 MOV/MP4 在打开新文件时读取并锁定当时的机身姿态，将方向写入视频轨显示矩阵。

## 功能说明

- 录像开始或原厂分段打开新文件时，模块采样当前机身姿态并锁定到该文件的视频轨方向元数据。
- 录制期间旋转相机不会改变当前已打开文件的方向；原厂分段打开下一个文件时重新读取姿态。
- 模块不重编码视频，也不旋转实际像素；播放方向依赖播放器读取视频轨方向元数据。
- 方向信息写入 MOV/MP4 视频轨显示矩阵，兼容支持该元数据的播放器和媒体工具。

## 使用步骤

1. 安装[全功能模块](../README.md#第三步安装全功能模块)。
2. 保持相机为横屏或竖屏姿态，开始录制普通 MOV/MP4 视频。
3. 停止录制，在电脑播放器或媒体分析工具（如 `ffprobe`）中检查显示方向。
4. 如需验证分段：录制跨分段的片段，分别检查每个分段文件的方向。
5. 如需验证旋转行为：录制中旋转相机，当前文件方向应保持不变，下一个分段文件按新姿态记录。

## 使用范围与排查

- 仅作用于普通内录 MOV/MP4 的视频轨方向元数据；不重编码、不旋转像素。
- 部分播放器或转码软件不读取轨道方向元数据，可能仍显示为横向；请使用支持轨道方向信息的播放器/工具确认。
- 若方向不符合预期，确认是文件打开时的相机姿态，而不是录制结束时的姿态；分段文件需逐个检查。
- RAW 视频（ZRV）和 OpenGate 视频的几何由各自功能处理；本功能主要针对普通 MOV/MP4 方向元数据。

自行构建时启用 `--video-rotation`。详见[构建说明](building.md)。

---

# English

[中文](#固化视频方向) | **English** | [Back to home](../README.en.md)

# Video orientation metadata

For Nikon Z 6II C 1.70. Normal internal MOV/MP4 recording samples and latches camera orientation when a new file opens, writing it into the video track display matrix.

## What it does

- When recording starts or native file splitting opens a new file, the module samples and latches the current camera orientation into that file's video track orientation metadata.
- Rotating the camera during recording does not change the current file's orientation. Native splitting samples orientation again for the next file.
- The module does not re-encode video or rotate pixels. Playback orientation depends on the player reading video track orientation metadata.
- Orientation is written into the MOV/MP4 track display matrix and works with players and media tools that honor that metadata.

## Usage

1. Install the [full-feature module](../README.en.md#step-3-install-the-full-feature-module).
2. Hold the camera in landscape or portrait orientation and start recording a normal MOV/MP4 clip.
3. Stop recording and inspect the display orientation in a computer player or a media analysis tool such as `ffprobe`.
4. To check file splitting, record across a split and inspect each split file individually.
5. To check rotation behavior, rotate the camera during recording: the current file should keep its original orientation, and the next split file should capture the new orientation.

## Scope and troubleshooting

- This feature applies to normal internal MOV/MP4 video track orientation metadata; pixels are not re-encoded or rotated.
- Some players or transcode tools ignore track orientation metadata and may show landscape. Confirm with a player/tool that supports track orientation.
- If orientation is unexpected, check the camera orientation when the file was opened, not when recording ended. Check split files individually.
- RAW video (ZRV) and OpenGate geometry are handled by their own features; this feature targets normal MOV/MP4 orientation metadata.

For custom builds, enable `--video-rotation`. See the [build guide](building.md) (Chinese).
