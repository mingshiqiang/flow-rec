# FlowRecClient 窗口录制黑屏问题说明

## 问题现象

在 FlowRecClient 中选择“App Window”录制 Cursor 等应用窗口时，输出视频中窗口内容为黑色，但鼠标仍然可见并正常移动。

## 原因分析

窗口录制原先使用 FFmpeg `gdigrab` 的窗口标题输入：

```text
title=<windowTitle>
```

这会让 `gdigrab` 按窗口句柄/GDI 路径读取目标窗口内容。Cursor、VS Code、Chrome 等 Electron 或 GPU 合成应用的主要画面通常不在传统 GDI window surface 中。结果是：

- `gdigrab` 能打开目标窗口输入。
- `draw_mouse` 仍会绘制鼠标，所以鼠标可见。
- 目标窗口内容由 DWM/GPU 合成，GDI 抓窗拿不到有效画面，因此录制结果黑屏。

这不是窗口选择 UI 的问题，也不是编码器问题，而是窗口采集方式与 GPU 合成窗口不兼容。

## 修复方案

窗口模式不再使用 `gdigrab` 的 `title=` 输入，而是改为：

1. 根据用户选择的窗口标题枚举并找到可见的顶层窗口。
2. 使用 `DwmGetWindowAttribute(DWMWA_EXTENDED_FRAME_BOUNDS)` 获取窗口在虚拟桌面中的实际边界。
3. 将窗口边界裁剪到虚拟屏幕范围内。
4. 使用 `gdigrab` 的桌面输入，并设置：

```text
desktop
offset_x=<windowX>
offset_y=<windowY>
video_size=<windowWidth>x<windowHeight>
```

这样录制的是 DWM 已经合成后的桌面区域，Cursor/Electron 的 GPU 画面会出现在录制结果中。

## 涉及文件

- `FlowRecClient/recording/ScreenCapture.cpp`
  - 新增按窗口标题定位顶层窗口。
  - 新增 DWM 窗口边界读取。
  - 将窗口模式改为桌面区域裁剪采集。
- `FlowRecClient/recording/ScreenCapture.h`
  - 更新窗口模式注释，说明现在会解析为桌面区域采集。
- `FlowRecClient/CMakeLists.txt`
  - 链接 `dwmapi`，用于调用 DWM 窗口边界 API。
- `FlowRecClient/WindowPicker.cpp`
  - 调整 Win32 标题读取缓冲区，避免直接向 `QString::data()` 写入 `len + 1` 字符。

## 行为变化与限制

修复后，“App Window”录制的是目标窗口当前所在的屏幕区域，而不是独立的离屏窗口内容。因此：

- Cursor、Electron、Chrome 等 GPU 合成窗口不再因 GDI 抓窗而黑屏。
- 如果录制过程中目标窗口被其它窗口遮挡，遮挡内容也会被录进去。
- 如果目标窗口移动或改变大小，本次录制仍使用开始录制时的窗口区域。
- 如果目标窗口最小化、关闭或移动到虚拟屏幕外，录制启动会失败并返回错误信息。

## 验证情况

已完成 QML/C++ 静态诊断检查，未发现 linter 报错。

尝试执行 CMake 配置验证时，当前环境未配置 Qt6 6.8 的 CMake 包路径，配置在 `find_package(Qt6 6.8 ...)` 阶段失败。需要在安装 Qt6 开发包后设置 `CMAKE_PREFIX_PATH` 或 `Qt6_DIR` 再执行完整编译验证。
