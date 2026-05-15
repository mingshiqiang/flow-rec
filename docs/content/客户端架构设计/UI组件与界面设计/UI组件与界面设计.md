# UI组件与界面设计

<cite>
**本文引用的文件**
- [Main.qml](file://FlowRecClient/Main.qml)
- [RegionSelector.qml](file://FlowRecClient/RegionSelector.qml)
- [SettingsDialog.qml](file://FlowRecClient/SettingsDialog.qml)
- [WindowPicker.cpp](file://FlowRecClient/WindowPicker.cpp)
- [WindowPicker.h](file://FlowRecClient/WindowPicker.h)
- [SettingsManager.cpp](file://FlowRecClient/SettingsManager.cpp)
- [SettingsManager.h](file://FlowRecClient/SettingsManager.h)
- [RecordingManager.cpp](file://FlowRecClient/RecordingManager.cpp)
- [RecordingManager.h](file://FlowRecClient/RecordingManager.h)
- [TrayManager.cpp](file://FlowRecClient/TrayManager.cpp)
- [TrayManager.h](file://FlowRecClient/TrayManager.h)
- [main.cpp](file://FlowRecClient/main.cpp)
</cite>

## 目录
1. [简介](#简介)
2. [项目结构](#项目结构)
3. [核心组件](#核心组件)
4. [架构总览](#架构总览)
5. [详细组件分析](#详细组件分析)
6. [依赖关系分析](#依赖关系分析)
7. [性能考量](#性能考量)
8. [故障排查指南](#故障排查指南)
9. [结论](#结论)
10. [附录](#附录)

## 简介
本文件聚焦FlowRec客户端的UI组件与界面设计，围绕以下目标展开：  
- 主界面Main.qml的设计理念、布局结构、控件组织与用户交互流程  
- 区域选择器RegionSelector的鼠标交互、拖拽选择与实时预览  
- 设置对话框SettingsDialog的参数配置界面、验证机制与即时反馈  
- 窗口选择器WindowPicker的工作原理（窗口枚举、选择高亮、目标窗口获取）  
- UI组件间通信机制（信号槽连接、数据传递、状态同步）  
- 界面响应式设计与主题适配的实现细节  

## 项目结构
FlowRecClient采用“QML前端 + C++后端”的分层架构：  
- QML负责界面与交互（Main.qml、RegionSelector.qml、SettingsDialog.qml等）  
- C++负责系统能力封装与业务逻辑（WindowPicker、SettingsManager、RecordingManager、TrayManager等）  
- main.cpp作为应用入口，加载FlowRecClient模块的Main.qml

```mermaid
graph TB
A["main.cpp<br/>应用入口"] --> B["Main.qml<br/>主界面"]
B --> C["RegionSelector.qml<br/>区域选择器"]
B --> D["SettingsDialog.qml<br/>设置对话框"]
B --> E["RecordingManager<br/>录制管理(C++)"]
B --> F["WindowPicker<br/>窗口选择(C++)"]
B --> G["SettingsManager<br/>设置管理(C++)"]
B --> H["TrayManager<br/>托盘管理(C++)"]
```

图表来源
- [main.cpp:6-25](file://FlowRecClient/main.cpp#L6-L25)
- [Main.qml:8-1607](file://FlowRecClient/Main.qml#L8-L1607)
- [RegionSelector.qml:19-200](file://FlowRecClient/RegionSelector.qml#L19-L200)
- [SettingsDialog.qml:11-491](file://FlowRecClient/SettingsDialog.qml#L11-L491)
- [WindowPicker.h:22-44](file://FlowRecClient/WindowPicker.h#L22-L44)
- [SettingsManager.h:14-119](file://FlowRecClient/SettingsManager.h#L14-L119)
- [RecordingManager.h:16-108](file://FlowRecClient/RecordingManager.h#L16-L108)
- [TrayManager.h:11-51](file://FlowRecClient/TrayManager.h#L11-L51)

章节来源
- [main.cpp:6-25](file://FlowRecClient/main.cpp#L6-L25)
- [Main.qml:8-1607](file://FlowRecClient/Main.qml#L8-L1607)

## 核心组件
- 主界面（Main.qml）
  - 应用窗口、标题栏、页面栈、计时器、倒计时覆盖层、吐司提示、模式切换与录制控制
  - 通过信号槽与RecordingManager、WindowPicker、SettingsManager、TrayManager协作
- 区域选择器（RegionSelector.qml）
  - 全屏半透明覆盖、鼠标拖拽绘制矩形、尺寸读出、确认/取消
- 设置对话框（SettingsDialog.qml）
  - 左侧分类列表 + 右侧面板堆叠布局；通用/视频/音频/摄像头四类设置
- 窗口选择器（WindowPicker）
  - Windows枚举可见顶层窗口、前台窗口标题、虚拟桌面几何
- 设置管理（SettingsManager）
  - QSettings持久化、属性暴露给QML、设备探测（麦克风/摄像头）
- 录制管理（RecordingManager）
  - 主线程对外接口、工作线程与Recorder协作、状态通知
- 托盘管理（TrayManager）
  - 系统托盘图标、菜单、状态切换

章节来源
- [Main.qml:8-1607](file://FlowRecClient/Main.qml#L8-L1607)
- [RegionSelector.qml:19-200](file://FlowRecClient/RegionSelector.qml#L19-L200)
- [SettingsDialog.qml:11-491](file://FlowRecClient/SettingsDialog.qml#L11-L491)
- [WindowPicker.h:22-44](file://FlowRecClient/WindowPicker.h#L22-L44)
- [SettingsManager.h:14-119](file://FlowRecClient/SettingsManager.h#L14-L119)
- [RecordingManager.h:16-108](file://FlowRecClient/RecordingManager.h#L16-L108)
- [TrayManager.h:11-51](file://FlowRecClient/TrayManager.h#L11-L51)

## 架构总览
下图展示UI与后端组件的交互关系与职责划分：

```mermaid
graph TB
subgraph "UI层"
M["Main.qml"]
RS["RegionSelector.qml"]
SD["SettingsDialog.qml"]
end
subgraph "后端层"
WM["WindowPicker(C++)"]
SM["SettingsManager(C++)"]
RM["RecordingManager(C++)"]
TM["TrayManager(C++)"]
end
M --> RM
M --> WM
M --> SM
M --> TM
RS --> WM
SD --> SM
RM --> |"状态信号"| M
SM --> |"属性变化"| M
WM --> |"枚举/前景窗口"| M
```

图表来源
- [Main.qml:8-1607](file://FlowRecClient/Main.qml#L8-L1607)
- [RegionSelector.qml:19-200](file://FlowRecClient/RegionSelector.qml#L19-L200)
- [SettingsDialog.qml:11-491](file://FlowRecClient/SettingsDialog.qml#L11-L491)
- [WindowPicker.h:22-44](file://FlowRecClient/WindowPicker.h#L22-L44)
- [SettingsManager.h:14-119](file://FlowRecClient/SettingsManager.h#L14-L119)
- [RecordingManager.h:16-108](file://FlowRecClient/RecordingManager.h#L16-L108)
- [TrayManager.h:11-51](file://FlowRecClient/TrayManager.h#L11-L51)

## 详细组件分析

### 主界面（Main.qml）设计理念与交互流程
- 设计理念
  - 使用Material主题与深色/浅色跟随系统或手动切换
  - 分层布局：标题栏（可拖拽）、页面栈（首页/录制页）、状态栏、倒计时覆盖层、吐司提示
  - 统一计时器显示录制时长，统一倒计时逻辑，跨模式复用
- 布局结构
  - ApplicationWindow根容器，ColumnLayout承载标题栏、StackLayout页面栈、状态栏
  - 标题栏内含Logo、标题、更新进度/按钮、设置按钮、最小化/关闭按钮
  - 页面栈包含首页模式卡牌与录制页顶部工具条、中部开关与大红录制按钮
- 控件组织
  - 模式卡片：全屏、区域、游戏、应用窗口
  - 录制页：模式下拉、区域重选/几何标签、窗口选择/标题标签、计时与暂停/恢复、音频/麦克风/摄像头开关
  - 倒计时覆盖层：独立全屏窗口，居中显示倒计时数字与模式提示
  - 吐司提示：底部居中，自动隐藏
- 用户交互流程
  - 首页点击模式 → 进入录制页；区域模式未选区则触发RegionSelector
  - 点击开始 → 触发倒计时覆盖层 → 倒计时结束 → 调用RecordingManager对应启动函数
  - 录制过程中支持暂停/恢复、右上角托盘状态同步

```mermaid
sequenceDiagram
participant U as "用户"
participant MW as "Main.qml"
participant RS as "RegionSelector.qml"
participant RM as "RecordingManager(C++)"
U->>MW : "点击模式卡片"
MW->>MW : "切换currentMode/进入录制页"
U->>MW : "点击开始"
alt "区域模式且未选区"
MW->>RS : "begin()"
RS-->>MW : "regionSelected(x,y,w,h)"
else "非区域模式"
MW->>MW : "startCountdown()"
end
MW->>RM : "startRecordingEx(...)"
RM-->>MW : "recordingStarted/Stopped/Error"
```

图表来源
- [Main.qml:92-214](file://FlowRecClient/Main.qml#L92-L214)
- [RegionSelector.qml:43-56](file://FlowRecClient/RegionSelector.qml#L43-L56)
- [RecordingManager.h:49-65](file://FlowRecClient/RecordingManager.h#L49-L65)

章节来源
- [Main.qml:8-1607](file://FlowRecClient/Main.qml#L8-L1607)

### 区域选择器（RegionSelector.qml）实现
- 功能概述
  - 全屏半透明覆盖，捕获鼠标拖拽，绘制选区矩形，实时显示尺寸，Esc/取消按钮，确认后返回虚拟桌面坐标
- 鼠标交互
  - MouseArea捕获按下/移动/释放事件，记录press位置与当前selX/Y/W/H
  - 拖拽过程中动态计算矩形范围，仅在宽高均大于阈值时显示选区与工具栏
- 实时预览
  - 选区内边框红色，尺寸读出位于选区上方背景板
  - 无选区时显示提示文本与底部工具条
- 坐标转换与约束
  - 选区坐标从覆盖层本地坐标转为虚拟桌面坐标
  - 宽高按偶数对齐（& ~1），确保编码兼容性
- 与主界面通信
  - 通过regionSelected信号向Main.qml回传坐标；cancelled信号用于取消

```mermaid
flowchart TD
Start(["开始拖拽"]) --> Press["记录按下位置与初始点"]
Press --> Move{"鼠标移动?"}
Move --> |是| Update["更新selX/Y/W/H"]
Update --> Visible{"宽高>阈值?"}
Visible --> |否| Move
Visible --> |是| ShowSel["显示选区与尺寸读出"]
Move --> Release{"鼠标释放?"}
Release --> |否| Move
Release --> |是| Confirm{"确认?"}
Confirm --> |是| Round["偶数对齐宽高"]
Round --> Translate["转换为虚拟桌面坐标"]
Translate --> Emit["发出regionSelected(x,y,w,h)"]
Confirm --> |否| Cancel["发出cancelled()并关闭"]
```

图表来源
- [RegionSelector.qml:66-189](file://FlowRecClient/RegionSelector.qml#L66-L189)

章节来源
- [RegionSelector.qml:19-200](file://FlowRecClient/RegionSelector.qml#L19-L200)

### 设置对话框（SettingsDialog.qml）设计
- 界面结构
  - 左侧分类列表（通用/视频/音频/摄像头），右侧StackLayout按类别切换面板
  - 通用：输出目录（TextField + Browse）、主题（ComboBox）
  - 视频：容器格式（ComboBox）、分辨率（ComboBox）、帧率（ComboBox）、摄像头/PiP模式（ComboBox）
  - 音频：系统音频开关、麦克风开关与设备选择（ComboBox + Refresh）
  - 摄像头：摄像头设备选择（ComboBox + Refresh）
- 参数配置与验证
  - 文本输入在编辑完成时写回SettingsManager
  - 下拉框变更直接写入SettingsManager
  - 设备列表通过SettingsManager探测并刷新
- 即时反馈
  - 列表项高亮指示当前分类
  - 设备下拉框禁用时通过enabled=false提示不可用
  - 打开对话框时重置当前分类索引，保证绑定一致性

```mermaid
sequenceDiagram
participant U as "用户"
participant SD as "SettingsDialog.qml"
participant SM as "SettingsManager(C++)"
U->>SD : "修改通用/视频/音频/摄像头设置"
SD->>SM : "写入属性如outputDir/videoFormat/fps等"
SM-->>SD : "属性变化信号通知绑定更新"
U->>SD : "点击Refresh刷新设备列表"
SD->>SM : "调用availableMicrophones()/availableCameras()"
SM-->>SD : "返回设备列表"
```

图表来源
- [SettingsDialog.qml:107-118](file://FlowRecClient/SettingsDialog.qml#L107-L118)
- [SettingsDialog.qml:185-191](file://FlowRecClient/SettingsDialog.qml#L185-L191)
- [SettingsDialog.qml:237-241](file://FlowRecClient/SettingsDialog.qml#L237-L241)
- [SettingsDialog.qml:267-268](file://FlowRecClient/SettingsDialog.qml#L267-L268)
- [SettingsDialog.qml:375-386](file://FlowRecClient/SettingsDialog.qml#L375-L386)
- [SettingsDialog.qml:456-459](file://FlowRecClient/SettingsDialog.qml#L456-L459)
- [SettingsManager.h:79-85](file://FlowRecClient/SettingsManager.h#L79-L85)

章节来源
- [SettingsDialog.qml:11-491](file://FlowRecClient/SettingsDialog.qml#L11-L491)
- [SettingsManager.cpp:177-185](file://FlowRecClient/SettingsManager.cpp#L177-L185)

### 窗口选择器（WindowPicker）工作原理
- 窗口枚举
  - 使用Win32 EnumWindows遍历顶层窗口，过滤不可见、拥有者窗口、工具窗口与无标题窗口
  - 收集每个窗口的标题与类名，排序后返回给QML
- 选择高亮
  - 在QML中以ListView展示窗口列表，当前项高亮
- 目标窗口获取
  - 提供前台窗口标题查询，用于游戏模式倒计时阶段快速定位目标
  - 提供虚拟桌面几何，用于RegionSelector覆盖层尺寸匹配

```mermaid
classDiagram
class WindowPicker {
+listWindows() QVariantList
+foregroundWindowTitle() QString
+virtualScreenGeometry() QRect
}
```

图表来源
- [WindowPicker.h:22-44](file://FlowRecClient/WindowPicker.h#L22-L44)
- [WindowPicker.cpp:77-95](file://FlowRecClient/WindowPicker.cpp#L77-L95)

章节来源
- [WindowPicker.h:11-44](file://FlowRecClient/WindowPicker.h#L11-L44)
- [WindowPicker.cpp:13-105](file://FlowRecClient/WindowPicker.cpp#L13-L105)

### UI组件间通信机制
- 信号槽连接
  - Main.qml与RecordingManager：recordingStarted/Stopped/Error信号驱动界面状态更新
  - Main.qml与RegionSelector：regionSelected/cancelled信号驱动区域选择结果处理
  - SettingsManager属性变化信号驱动SettingsDialog/QML绑定刷新
- 数据传递
  - Main.qml将当前模式、区域参数、窗口标题、设置参数打包为startRecordingEx调用
  - RegionSelector将虚拟桌面坐标回传给Main.qml
- 状态同步
  - 录制状态（isRecording/isPaused/isBusy）通过属性变化通知UI
  - 托盘图标根据状态切换，菜单项随状态变化

```mermaid
sequenceDiagram
participant M as "Main.qml"
participant RS as "RegionSelector.qml"
participant RM as "RecordingManager(C++)"
participant SM as "SettingsManager(C++)"
M->>RS : "onRegionSelected(x,y,w,h)"
RS-->>M : "regionSelected(x,y,w,h)"
M->>RM : "startRecordingEx(..., captureMode=1, x,y,w,h, ...)"
M->>SM : "读取/写入设置属性"
RM-->>M : "isRecordingChanged/isPausedChanged"
```

图表来源
- [Main.qml:218-231](file://FlowRecClient/Main.qml#L218-L231)
- [RecordingManager.h:49-65](file://FlowRecClient/RecordingManager.h#L49-L65)
- [SettingsManager.h:20-31](file://FlowRecClient/SettingsManager.h#L20-L31)

章节来源
- [Main.qml:8-1607](file://FlowRecClient/Main.qml#L8-L1607)
- [RecordingManager.h:16-108](file://FlowRecClient/RecordingManager.h#L16-L108)
- [SettingsManager.h:14-119](file://FlowRecClient/SettingsManager.h#L14-L119)

### 界面响应式设计与主题适配
- 响应式布局
  - 使用Layouts（ColumnLayout/RowLayout/StackLayout）自适应窗口尺寸变化
  - 标题栏、模式卡片、录制页工具条均使用Layouts进行间距与填充控制
- 主题适配
  - 通过SettingsManager.themeMode与Qt.styleHints.colorScheme决定Material主题（跟随系统/浅色/深色）
  - 使用只读颜色属性（bodyBg/cardBg/subtleBg/dividerCol/textDim/startRed）统一主题色彩
  - 标题栏、按钮、标签、分割线等元素的颜色基于上述主题变量

章节来源
- [Main.qml:16-31](file://FlowRecClient/Main.qml#L16-L31)
- [Main.qml:330-455](file://FlowRecClient/Main.qml#L330-L455)

## 依赖关系分析
- 组件耦合
  - Main.qml对RecordingManager、WindowPicker、SettingsManager、TrayManager存在直接依赖
  - RegionSelector与WindowPicker存在间接依赖（通过virtualScreenGeometry）
  - SettingsDialog与SettingsManager双向绑定
- 外部依赖
  - Windows API（EnumWindows/GetWindowTextW/GetForegroundWindow/虚拟桌面度量）
  - Qt Quick Controls与Material主题
  - QSettings持久化

```mermaid
graph LR
M["Main.qml"] --> RM["RecordingManager"]
M --> WM["WindowPicker"]
M --> SM["SettingsManager"]
M --> TM["TrayManager"]
RS["RegionSelector.qml"] --> WM
SD["SettingsDialog.qml"] --> SM
```

图表来源
- [Main.qml:8-1607](file://FlowRecClient/Main.qml#L8-L1607)
- [RegionSelector.qml:19-200](file://FlowRecClient/RegionSelector.qml#L19-L200)
- [SettingsDialog.qml:11-491](file://FlowRecClient/SettingsDialog.qml#L11-L491)
- [WindowPicker.h:22-44](file://FlowRecClient/WindowPicker.h#L22-L44)
- [SettingsManager.h:14-119](file://FlowRecClient/SettingsManager.h#L14-L119)
- [RecordingManager.h:16-108](file://FlowRecClient/RecordingManager.h#L16-L108)
- [TrayManager.h:11-51](file://FlowRecClient/TrayManager.h#L11-L51)

章节来源
- [Main.qml:8-1607](file://FlowRecClient/Main.qml#L8-L1607)
- [WindowPicker.cpp:13-105](file://FlowRecClient/WindowPicker.cpp#L13-L105)

## 性能考量
- 渲染与动画
  - 倒计时覆盖层使用纯色半透明矩形与简单Label，避免复杂绘制
  - 吐司提示使用NumberAnimation进行淡入淡出，时长较短，降低CPU占用
- 事件处理
  - RegionSelector仅在拖拽阶段更新选区，释放后停止更新，减少无效重绘
- 线程模型
  - RecordingManager在工作线程执行实际录制，主线程仅做状态与信号转发，避免UI阻塞

## 故障排查指南
- 录制无法开始
  - 检查RecordingManager状态属性（isRecording/isBusy），查看errorMessage
  - 确认已满足前置条件（区域模式需先选区；应用窗口模式需先选择窗口）
- 区域选择无效
  - 确认选区宽高均≥阈值才显示工具栏；偶数对齐可能改变尺寸
  - 检查虚拟桌面坐标是否正确转换
- 设备列表为空
  - 在SettingsDialog中点击Refresh；确认SettingsManager探测到的设备列表
- 托盘无响应
  - 平台不支持系统托盘时会打印警告；检查托盘图标与菜单重建逻辑

章节来源
- [RecordingManager.cpp:186-210](file://FlowRecClient/RecordingManager.cpp#L186-L210)
- [RegionSelector.qml:176-189](file://FlowRecClient/RegionSelector.qml#L176-L189)
- [SettingsDialog.qml:382-386](file://FlowRecClient/SettingsDialog.qml#L382-L386)
- [TrayManager.cpp:17-42](file://FlowRecClient/TrayManager.cpp#L17-L42)

## 结论
本UI体系以清晰的分层与职责分离为基础：QML负责直观的交互与布局，C++提供系统能力与业务状态管理。RegionSelector与SettingsDialog分别覆盖关键交互场景与参数配置，配合RecordingManager与TrayManager实现完整的录制生命周期与系统集成。主题与布局策略确保了良好的视觉一致性与跨平台适配。

## 附录
- 关键路径参考
  - 主界面入口：[main.cpp:22](file://FlowRecClient/main.cpp#L22)
  - 主界面定义：[Main.qml:8-1607](file://FlowRecClient/Main.qml#L8-L1607)
  - 区域选择器：[RegionSelector.qml:19-200](file://FlowRecClient/RegionSelector.qml#L19-L200)
  - 设置对话框：[SettingsDialog.qml:11-491](file://FlowRecClient/SettingsDialog.qml#L11-L491)
  - 窗口选择器声明：[WindowPicker.h:22-44](file://FlowRecClient/WindowPicker.h#L22-L44)
  - 窗口选择器实现：[WindowPicker.cpp:77-95](file://FlowRecClient/WindowPicker.cpp#L77-L95)
  - 设置管理器声明：[SettingsManager.h:14-119](file://FlowRecClient/SettingsManager.h#L14-L119)
  - 设置管理器实现：[SettingsManager.cpp:40-67](file://FlowRecClient/SettingsManager.cpp#L40-L67)
  - 录制管理器声明：[RecordingManager.h:16-108](file://FlowRecClient/RecordingManager.h#L16-L108)
  - 录制管理器实现：[RecordingManager.cpp:40-68](file://FlowRecClient/RecordingManager.cpp#L40-L68)
  - 托盘管理器声明：[TrayManager.h:11-51](file://FlowRecClient/TrayManager.h#L11-L51)
  - 托盘管理器实现：[TrayManager.cpp:14-42](file://FlowRecClient/TrayManager.cpp#L14-L42)