# UI组件库

<cite>
**本文档引用的文件**
- [Main.qml](file://FlowRecClient/Main.qml)
- [RegionSelector.qml](file://FlowRecClient/RegionSelector.qml)
- [SettingsDialog.qml](file://FlowRecClient/SettingsDialog.qml)
</cite>

## 目录
1. [简介](#简介)
2. [项目结构](#项目结构)
3. [核心组件](#核心组件)
4. [架构总览](#架构总览)
5. [详细组件分析](#详细组件分析)
6. [依赖关系分析](#依赖关系分析)
7. [性能考虑](#性能考虑)
8. [故障排除指南](#故障排除指南)
9. [结论](#结论)
10. [附录](#附录)

## 简介
本文件为 FlowRec 客户端的 UI 组件库提供系统化、可操作的技术文档。重点覆盖以下核心组件与能力：
- 模式卡片组件 ModeCard：用于首页模式选择，支持图标、标签与点击交互。
- 音频切换组件 AudioToggle：用于系统音频、麦克风、摄像头等设备的开关与菜单选择。
- 圆形按钮 RoundButton：用于返回等场景的圆形导航按钮。
- 属性系统：统一的 iconSource、label、enabled 等通用属性，以及组件特定属性（如 AudioToggle 的 active、useGlyph、glyph、menuItems 等）。
- 事件处理机制：onClicked、onToggled、onActivated 等信号的实现与传播。
- 样式定制：Material 主题适配、颜色变量使用、尺寸规格定义。
- 组件间通信：信号槽连接、数据传递与状态同步。
- 可复用性与扩展性：内联组件与外部组件的协作模式。

## 项目结构
UI 组件主要集中在主界面文件中以内联组件形式定义，并通过 QML 文件进行组织与调用：
- FlowRecClient/Main.qml：主界面与内联组件定义（ModeCard、AudioToggle、VideoListView 等）
- FlowRecClient/RegionSelector.qml：区域选择覆盖层组件
- FlowRecClient/SettingsDialog.qml：设置对话框组件

```mermaid
graph TB
A["Main.qml<br/>主界面与内联组件"] --> B["ModeCard<br/>模式卡片"]
A --> C["AudioToggle<br/>音频切换"]
A --> D["VideoListView<br/>视频列表视图"]
E["RegionSelector.qml<br/>区域选择覆盖层"] --> F["Main.qml<br/>回调与状态同步"]
G["SettingsDialog.qml<br/>设置对话框"] --> A
```

**图表来源**
- [Main.qml](file://FlowRecClient/Main.qml)
- [RegionSelector.qml](file://FlowRecClient/RegionSelector.qml)
- [SettingsDialog.qml](file://FlowRecClient/SettingsDialog.qml)

**章节来源**
- [Main.qml](file://FlowRecClient/Main.qml)
- [RegionSelector.qml](file://FlowRecClient/RegionSelector.qml)
- [SettingsDialog.qml](file://FlowRecClient/SettingsDialog.qml)

## 核心组件
本节概述三大核心组件的职责、属性与事件，便于快速理解与复用。

- ModeCard（模式卡片）
  - 职责：展示模式图标与标签，响应点击事件，支持启用/禁用态。
  - 关键属性：iconSource（图标路径）、label（显示文本）、enabled（启用态）。
  - 关键事件：clicked（点击事件）。
  - 使用位置：首页模式选择区域。

- AudioToggle（音频切换）
  - 职责：提供带图标的开关控件，支持标签文案切换、可选下拉菜单与设备选择。
  - 关键属性：iconOn/iconOff（开启/关闭图标路径）、useGlyph/glyph（字体图标模式）、labelOn/labelOff（开启/关闭标签）、active（当前开关状态）、hasMenu/menuItems（菜单项列表）。
  - 关键事件：toggled（切换事件）、menuPicked（菜单选择事件）。
  - 使用位置：录制页中间行的系统音频、麦克风、摄像头三个开关。

- RoundButton（圆形按钮）
  - 职责：圆形返回按钮，支持启用/禁用与点击事件。
  - 关键属性：text（按钮文本）、font.pixelSize（字号）、implicitWidth/implicitHeight（尺寸）、enabled（启用态）。
  - 关键事件：onClicked（点击事件）。
  - 使用位置：录制页顶部返回到首页。

**章节来源**
- [Main.qml](file://FlowRecClient/Main.qml)

## 架构总览
FlowRec 的 UI 采用“主界面 + 内联组件 + 外部组件”的分层架构：
- 主界面负责全局状态管理（录制计时、倒计时、当前模式、区域参数等），并通过信号槽与各组件通信。
- 内联组件（ModeCard、AudioToggle、VideoListView）封装通用 UI 行为，便于跨页面复用。
- 外部组件（RegionSelector、SettingsDialog）独立存在，通过回调与主界面进行数据交换。

```mermaid
graph TB
subgraph "主界面层"
R["Root Window<br/>状态与逻辑"]
T["Toast 提示"]
O["倒计时覆盖层"]
end
subgraph "内联组件层"
M["ModeCard"]
A["AudioToggle"]
V["VideoListView"]
end
subgraph "外部组件层"
S["RegionSelector"]
D["SettingsDialog"]
end
R --> M
R --> A
R --> V
R --> S
R --> D
S --> R
D --> R
```

**图表来源**
- [Main.qml](file://FlowRecClient/Main.qml)
- [RegionSelector.qml](file://FlowRecClient/RegionSelector.qml)
- [SettingsDialog.qml](file://FlowRecClient/SettingsDialog.qml)

## 详细组件分析

### ModeCard 模式卡片组件
- 设计要点
  - 使用 Rectangle 作为容器，内部包含居中的图标与标签。
  - 通过 MouseArea 接收点击事件并转发给组件的 clicked 信号。
  - 支持 enabled 属性控制透明度与悬停效果。
- 属性系统
  - iconSource：绑定到内部 Image 的 source。
  - label：绑定到内部 Label 的 text。
  - enabled：影响容器透明度与悬停行为。
- 事件处理
  - onClicked：由 MouseArea 触发，内部再发出 modeCard.clicked()。
- 样式定制
  - 使用根节点提供的颜色变量（bodyBg、cardBg、dividerCol）与 Material 主题。
  - 支持悬停动画与圆角边框。
- 应用场景
  - 首页四个模式卡片（全屏、区域、游戏、应用窗口）均复用该组件。

```mermaid
classDiagram
class ModeCard {
+signal clicked()
+property alias iconSource
+property alias label
+property bool enabled
+color
+radius
+border
+opacity
}
class MouseArea {
+anchors.fill
+cursorShape
+onClicked
}
class Image {
+Layout.preferredWidth
+Layout.preferredHeight
+fillMode
+smooth
}
class Label {
+Layout.alignment
+font.pixelSize
}
ModeCard --> MouseArea : "包含"
ModeCard --> Image : "包含"
ModeCard --> Label : "包含"
```

**图表来源**
- [Main.qml](file://FlowRecClient/Main.qml)

**章节来源**
- [Main.qml](file://FlowRecClient/Main.qml)

### AudioToggle 音频切换组件
- 设计要点
  - 图标区支持两种模式：PNG 图标（active/inactive）或字体图标（useGlyph/glyph），并提供斜杠遮罩（inactive 时）。
  - 标签区显示当前状态文案，并在 hasMenu=true 时显示下拉箭头。
  - 下拉菜单基于 Menu/MenuItem，支持 menuItems 列表与 menuPicked 回调。
- 属性系统
  - iconOn/iconOff：PNG 图标路径。
  - useGlyph/glyph：字体图标模式与字符。
  - labelOn/labelOff：开启/关闭标签文本。
  - active：当前开关状态。
  - hasMenu/menuItems：是否显示菜单及菜单项列表。
- 事件处理
  - toggled：点击图标区域触发，用于切换 active 状态。
  - menuPicked(item)：从菜单选择设备后触发，更新 SettingsManager 对应字段。
- 样式定制
  - PNG 模式使用 Image 并根据 active 控制透明度；字体图标模式使用 Label 并按 active 切换颜色。
  - 斜杠遮罩仅在 useGlyph 且 inactive 时可见。
- 应用场景
  - 录制页中间行的系统音频、麦克风、摄像头三个开关。

```mermaid
classDiagram
class AudioToggle {
+signal toggled()
+signal menuPicked(string item)
+property string iconOn
+property string iconOff
+property bool useGlyph
+property string glyph
+property string labelOn
+property string labelOff
+property bool active
+property bool hasMenu
+property var menuItems
+implicitHeight
}
class Image {
+visible
+source
+opacity
}
class Label {
+visible
+text
+color
+font.pixelSize
}
class Menu {
+Repeater
+MenuItem
}
AudioToggle --> Image : "PNG 模式"
AudioToggle --> Label : "字体图标/标签"
AudioToggle --> Menu : "下拉菜单"
```

**图表来源**
- [Main.qml](file://FlowRecClient/Main.qml)

**章节来源**
- [Main.qml](file://FlowRecClient/Main.qml)

### RoundButton 圆形按钮
- 设计要点
  - 直接在主界面中使用，作为返回按钮，具备固定尺寸与文本。
  - 通过 onClicked 事件切换页面栈索引。
- 属性系统
  - text：按钮文本（例如返回箭头）。
  - font.pixelSize：字号。
  - implicitWidth/implicitHeight：尺寸规格。
  - enabled：启用/禁用态。
- 事件处理
  - onClicked：点击后切换到首页（stack.currentIndex = 0）。
- 样式定制
  - 与主界面 Material 主题保持一致，受 isDark 等全局变量影响。
- 应用场景
  - 录制页顶部返回首页。

```mermaid
sequenceDiagram
participant U as "用户"
participant RB as "RoundButton"
participant SL as "StackLayout"
U->>RB : 点击
RB->>SL : 设置 currentIndex = 0
SL-->>U : 显示首页
```

**图表来源**
- [Main.qml](file://FlowRecClient/Main.qml)

**章节来源**
- [Main.qml](file://FlowRecClient/Main.qml)

### RegionSelector 区域选择组件
- 设计要点
  - 全屏覆盖层，支持拖拽选择矩形区域，显示尺寸提示与确认/取消工具栏。
  - 通过 regionSelected(x,y,w,h) 与 cancelled() 两个信号与调用方通信。
- 事件处理
  - regionSelected：确认时将本地坐标转换为虚拟桌面坐标并发出。
  - cancelled：Esc 或取消按钮触发。
- 应用场景
  - 首页“区域”模式开始录制前的区域选择流程。

```mermaid
sequenceDiagram
participant U as "用户"
participant RS as "RegionSelector"
participant R as "Root"
U->>RS : begin()
U->>RS : 拖拽选择区域
U->>RS : 点击“开始录制”
RS-->>R : regionSelected(x,y,w,h)
RS-->>R : 关闭覆盖层
```

**图表来源**
- [RegionSelector.qml](file://FlowRecClient/RegionSelector.qml)
- [Main.qml](file://FlowRecClient/Main.qml)

**章节来源**
- [RegionSelector.qml](file://FlowRecClient/RegionSelector.qml)
- [Main.qml](file://FlowRecClient/Main.qml)

### SettingsDialog 设置对话框
- 设计要点
  - 左侧分类列表 + 右侧面板堆叠布局，支持 General、Video、Audio、Camera 四个类别。
  - 与 SettingsManager 同步，所有修改即时写入配置。
- 事件处理
  - onActivated/onToggled：各类设置项变更时更新 SettingsManager。
- 应用场景
  - 打开设置对话框进行全局参数调整。

**章节来源**
- [SettingsDialog.qml](file://FlowRecClient/SettingsDialog.qml)

## 依赖关系分析
- 组件耦合
  - ModeCard/AudioToggle 与主界面共享颜色变量与 Material 主题，降低耦合度。
  - RegionSelector 与主界面通过信号进行解耦的数据传递。
- 外部依赖
  - SettingsManager：提供主题、设备列表、输出目录等配置。
  - RecordingManager：提供录制状态、计时、错误/警告通知。
  - TrayManager：托盘交互与快捷启动。
  - WindowPicker：虚拟屏幕几何信息与窗口列表。
- 信号槽连接
  - 主界面通过 Connections 监听 RecordingManager、TrayManager、SettingsManager 的状态变化，实现 UI 自动刷新与行为联动。

```mermaid
graph LR
RM["RecordingManager"] --> R["Root"]
SM["SettingsManager"] --> R
TM["TrayManager"] --> R
WP["WindowPicker"] --> RS["RegionSelector"]
RS --> R
SD["SettingsDialog"] --> SM
```

**图表来源**
- [Main.qml](file://FlowRecClient/Main.qml)
- [RegionSelector.qml](file://FlowRecClient/RegionSelector.qml)
- [SettingsDialog.qml](file://FlowRecClient/SettingsDialog.qml)

**章节来源**
- [Main.qml](file://FlowRecClient/Main.qml)

## 性能考虑
- 渲染优化
  - 使用 Behavior 动画（如颜色渐变、缩放）时注意动画时长与频率，避免过度重绘。
  - 图标加载使用 Image.PreserveAspectFit 与 smooth，确保缩放质量与性能平衡。
- 事件处理
  - 在录制进行中跳过关键设置的变更（如音频切换），减少不必要的状态切换。
- 布局与尺寸
  - 使用 implicitWidth/implicitHeight 与 Layout.preferredWidth/Height 精准控制尺寸，避免频繁测量。

## 故障排除指南
- 录制按钮不可用
  - 检查 RecordingManager.isBusy 与 enabled 状态，确认无忙状态。
  - 参考路径：[Main.qml](file://FlowRecClient/Main.qml)
- 麦克风/摄像头未检测到设备
  - 确认 SettingsManager.availableMicrophones()/availableCameras() 返回非空列表，并在 menuPicked 中写回设备名。
  - 参考路径：[Main.qml](file://FlowRecClient/Main.qml)
- 区域选择无效
  - 确认选择宽高至少满足最小值（例如 16x16），并检查虚拟桌面坐标转换逻辑。
  - 参考路径：[RegionSelector.qml](file://FlowRecClient/RegionSelector.qml)
- 设置对话框不生效
  - 确认 onActivated/onToggled 是否正确写入 SettingsManager，必要时手动刷新设备列表。
  - 参考路径：[SettingsDialog.qml](file://FlowRecClient/SettingsDialog.qml)

**章节来源**
- [Main.qml](file://FlowRecClient/Main.qml)
- [RegionSelector.qml](file://FlowRecClient/RegionSelector.qml)
- [SettingsDialog.qml](file://FlowRecClient/SettingsDialog.qml)

## 结论
FlowRec 的 UI 组件库通过内联组件与外部组件的清晰分工，实现了高内聚、低耦合的模块化设计。ModeCard、AudioToggle、RoundButton 等组件具备完善的属性系统与事件机制，配合 Material 主题与颜色变量，既保证了视觉一致性，又便于扩展与维护。通过信号槽连接与状态同步，组件间通信简洁可靠，适合在多页面场景中复用。

## 附录
- 可复用性建议
  - 将常用布局（如 RowLayout/ColumnLayout）抽象为更通用的容器组件，减少重复代码。
  - 将颜色变量集中管理，形成主题常量表，便于全局替换。
- 扩展性建议
  - 为组件增加默认值与只读别名，提升易用性。
  - 引入统一的尺寸规范（如 8dp 基础网格），使组件在不同分辨率下保持一致比例。