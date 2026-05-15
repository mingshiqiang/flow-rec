# FlowRecClient 录屏后端：GDI 与 DXGI

## 当前实现

FlowRecClient 现在提供两个屏幕采集后端：

- GDI：基于 FFmpeg `gdigrab`。
- DXGI：基于 Windows Desktop Duplication API。

设置入口位于：

```text
Settings -> Video -> Screen capture backend
```

设置值通过 `SettingsManager.screenCaptureBackend` 保存到 QSettings：

- `0`：GDI / `gdigrab`
- `1`：DXGI / Desktop Duplication

录制时，QML 会把该设置传给 `RecordingManager.startRecordingEx(...)`，再进入 `Recorder` 和 `ScreenCapture`。GDI 后端继续输出 FFmpeg packet；DXGI 后端输出 BGRA 原始帧，并通过 `Muxer::writeVideoFrame()` 编码。

## GDI 后端

GDI 后端使用 FFmpeg `gdigrab`。

优点：

- 兼容现有 FFmpeg 管线。
- 支持虚拟桌面坐标，区域录制和多显示器场景更简单。
- FFmpeg `gdigrab` 默认可绘制鼠标。

限制：

- 传统 `title=<windowTitle>` 抓窗口方式对 Cursor、VS Code、Chrome 等 GPU/DWM 合成应用容易黑屏。
- 项目已避免直接使用 `title=`，窗口录制会先解析窗口边界，再抓取桌面区域。
- 因为抓的是桌面区域，如果目标窗口被遮挡，遮挡内容也会被录进去。
- 目标窗口移动或缩放后，本次录制不会自动跟随新位置。

## DXGI 后端

DXGI 后端使用 Desktop Duplication：

1. 创建 D3D11 device。
2. 枚举 DXGI output。
3. 选择与目标录制区域重叠面积最大的显示器。
4. `DuplicateOutput()` 获取桌面帧。
5. 将目标区域复制到 staging texture。
6. 映射为 CPU 可读 BGRA 数据。
7. 手动绘制当前鼠标指针。
8. 作为原始 BGRA 帧送入 `Muxer` 编码。

优点：

- 捕获的是 DWM 合成后的显示器输出，对 Cursor/Electron/Chromium 等 GPU 合成窗口更可靠。
- 性能通常好于 GDI 路径，尤其是高分辨率桌面采集。
- 不依赖 FFmpeg `gdigrab` 的窗口标题抓取能力。

限制：

- Desktop Duplication 是“显示器输出采集”，不是真正的 HWND 离屏窗口采集。
- 最小化窗口无法录制，因为它不在桌面合成画面中。
- 被其它窗口遮挡时，会录到遮挡后的画面。
- 目标窗口移动或缩放后，本次录制不会自动跟随新位置。
- 当前实现只选择与录制区域重叠面积最大的单个显示器输出；跨显示器窗口或跨显示器区域会被裁剪到一个显示器内。
- 多显示器全屏录制在当前实现下不是完整虚拟桌面拼接，而是选择一个 DXGI output。
- 当前实现未处理 DXGI 输出旋转，旋转屏幕可能需要后续增加旋转校正。
- 受保护内容、部分 DRM 视频、UAC 安全桌面、锁屏桌面可能仍然黑屏或无法捕获。
- `DuplicateOutput()` 可能因显卡驱动、远程桌面、权限或输出模式失败。

## 选择窗口录制时能否使用 DXGI

可以使用，但含义不是“直接捕获某个窗口句柄”。

选择窗口后，FlowRecClient 会按标题找到目标顶层窗口，读取窗口当前在虚拟桌面上的边界，然后：

- GDI：用 `gdigrab desktop + offset_x/offset_y/video_size` 录制该区域。
- DXGI：在对应显示器的 Desktop Duplication 输出中裁剪该区域。

因此 DXGI 可以解决 Cursor 这类 GPU 合成窗口的黑屏问题，但它依然录制的是屏幕上这块区域，而不是窗口的离屏内容。

## 相关文件

- `FlowRecClient/SettingsDialog.qml`：新增 GDI/DXGI 设置项。
- `FlowRecClient/SettingsManager.h`
- `FlowRecClient/SettingsManager.cpp`
- `FlowRecClient/Main.qml`：录制调用传递采集后端。
- `FlowRecClient/RecordingManager.h`
- `FlowRecClient/RecordingManager.cpp`
- `FlowRecClient/recording/Recorder.h`
- `FlowRecClient/recording/Recorder.cpp`
- `FlowRecClient/recording/ScreenCapture.h`
- `FlowRecClient/recording/ScreenCapture.cpp`
- `FlowRecClient/recording/DxgiCapture.h`
- `FlowRecClient/recording/DxgiCapture.cpp`
- `FlowRecClient/recording/Muxer.h`
- `FlowRecClient/recording/Muxer.cpp`
- `FlowRecClient/CMakeLists.txt`

## 后续可选增强

- 支持跨显示器 DXGI 采集：分别抓多个 output 后拼接。
- 录制中跟踪窗口移动和缩放：定期刷新窗口边界并重建采集区域。
- 增加 Windows Graphics Capture 后端：WGC 能按窗口/显示器创建 capture item，更适合现代 Windows 的窗口级录制。
