# 客户端JavaScript接口

<cite>
**本文引用的文件列表**
- [UpdateManager.h](file://FlowRecClient/UpdateManager.h)
- [UpdateManager.cpp](file://FlowRecClient/UpdateManager.cpp)
- [Main.qml](file://FlowRecClient/Main.qml)
- [CMakeLists.txt](file://FlowRecClient/CMakeLists.txt)
</cite>

## 目录
1. [简介](#简介)
2. [项目结构](#项目结构)
3. [核心组件](#核心组件)
4. [架构总览](#架构总览)
5. [详细组件分析](#详细组件分析)
6. [依赖关系分析](#依赖关系分析)
7. [性能与内存优化](#性能与内存优化)
8. [故障排查指南](#故障排查指南)
9. [结论](#结论)
10. [附录：常见使用场景与最佳实践](#附录常见使用场景与最佳实践)

## 简介
本文件面向FlowRec客户端的QML/JavaScript使用者，系统性地文档化UpdateManager单例组件的JavaScript接口与QML集成模式。内容涵盖：
- 单例组件暴露的JavaScript方法（checkForUpdates、startDownload、installUpdate）及其调用方式、参数与返回值语义
- QML中对UpdateManager属性与方法的绑定与调用
- 异步处理机制与错误回调策略
- 生命周期管理、内存管理与性能优化建议
- 常见使用场景的完整流程图与参考路径

## 项目结构
UpdateManager位于FlowRecClient模块内，通过CMake注册为QML单例模块FlowRecClient，供Main.qml等界面直接访问。

```mermaid
graph TB
subgraph "FlowRecClient 模块"
UM["UpdateManager<br/>单例组件"]
RM["RecordingManager<br/>单例组件"]
SM["SettingsManager<br/>单例组件"]
VM["VideoLibrary<br/>单例组件"]
TM["TrayManager<br/>单例组件"]
GS["GlobalShortcut<br/>单例组件"]
end
subgraph "QML 层"
Main["Main.qml<br/>应用主窗口"]
Settings["SettingsDialog.qml"]
Region["RegionSelector.qml"]
end
Main --> UM
Main --> RM
Main --> SM
Main --> VM
Main --> TM
Main --> GS
Settings --> UM
Region --> UM
```

图表来源
- [CMakeLists.txt:79-113](file://FlowRecClient/CMakeLists.txt#L79-L113)
- [UpdateManager.h:10-22](file://FlowRecClient/UpdateManager.h#L10-L22)
- [Main.qml:1-10](file://FlowRecClient/Main.qml#L1-L10)

章节来源
- [CMakeLists.txt:1-165](file://FlowRecClient/CMakeLists.txt#L1-L165)
- [UpdateManager.h:10-22](file://FlowRecClient/UpdateManager.h#L10-L22)

## 核心组件
UpdateManager是一个QML单例组件，提供版本检查、下载与安装能力，并通过信号与属性驱动QML界面状态变化。其关键特性：
- 单例注册：QML_SINGLETON，全局唯一实例
- 属性通知：updateAvailable、downloadInProgress、downloadComplete、downloadProgress、newVersion、releaseNotes、appVersion
- 方法入口：checkForUpdates（手动检查）、startDownload（开始下载）、installUpdate（安装并退出）
- 内部行为：启动时延时3秒进行静默检查；手动检查时发出updateCheckFinished以驱动对话框

章节来源
- [UpdateManager.h:10-57](file://FlowRecClient/UpdateManager.h#L10-L57)
- [UpdateManager.cpp:22-32](file://FlowRecClient/UpdateManager.cpp#L22-L32)

## 架构总览
UpdateManager在C++侧负责网络请求、JSON解析、文件下载与进程启动，在QML侧通过属性与信号驱动UI交互。

```mermaid
sequenceDiagram
participant UI as "QML界面(Main.qml)"
participant UM as "UpdateManager"
participant Net as "QNetworkAccessManager"
participant FS as "本地文件系统"
participant Proc as "QProcess"
UI->>UM : 调用 checkForUpdates()
UM->>Net : GET /api/v1/update/check?platform=currentVersion
Net-->>UM : 返回JSON响应
UM->>UM : 解析JSON并校验版本
alt 有可用更新
UM-->>UI : 触发 updateCheckFinished(true)
UI->>UM : 用户点击“开始下载”
UM->>FS : 打开临时目录文件
UM->>Net : 下载安装包
Net-->>UM : readyRead/progress/finished
UM-->>UI : 更新 downloadProgress/downloadComplete
UI->>UM : 用户点击“安装”
UM->>Proc : 启动安装器并退出
else 无可用更新
UM-->>UI : 触发 updateCheckFinished(false)
end
```

图表来源
- [UpdateManager.cpp:39-108](file://FlowRecClient/UpdateManager.cpp#L39-L108)
- [UpdateManager.cpp:110-182](file://FlowRecClient/UpdateManager.cpp#L110-L182)
- [UpdateManager.cpp:184-205](file://FlowRecClient/UpdateManager.cpp#L184-L205)

## 详细组件分析

### UpdateManager类与接口
- 单例工厂：create(QQmlEngine*, QJSEngine*)用于QML加载
- 属性与信号：通过Q_PROPERTY与Q_SIGNALS暴露状态与事件
- 方法：
  - checkForUpdates()：手动触发检查，完成后通过updateCheckFinished(bool)通知QML
  - startDownload()：开始下载，内部打开临时文件并发起网络请求
  - installUpdate()：启动安装器并退出应用

```mermaid
classDiagram
class UpdateManager {
+bool updateAvailable
+bool downloadInProgress
+bool downloadComplete
+int downloadProgress
+string newVersion
+string releaseNotes
+string appVersion
+checkForUpdates() void
+startDownload() void
+installUpdate() void
-sendCheckRequest(isManual) void
-parseCheckResponse(data,isManual) void
-startDownload() void
-onDownloadReadyRead() void
-onDownloadProgress(received,total) void
-onDownloadFinished() void
-isNewerVersion(latest,current) bool
-platformString() string
-serverBaseUrl() string
-currentVersion() string
}
```

图表来源
- [UpdateManager.h:10-57](file://FlowRecClient/UpdateManager.h#L10-L57)
- [UpdateManager.cpp:15-205](file://FlowRecClient/UpdateManager.cpp#L15-L205)

章节来源
- [UpdateManager.h:10-57](file://FlowRecClient/UpdateManager.h#L10-L57)
- [UpdateManager.cpp:15-205](file://FlowRecClient/UpdateManager.cpp#L15-L205)

### QML中的JavaScript集成模式
- 导入模块：import FlowRecClient
- 访问单例：UpdateManager.xxx
- 绑定属性：visible/文本/进度条等直接绑定UpdateManager的属性
- 调用方法：onClicked等触发UpdateManager的方法
- 异步处理：通过信号驱动UI状态切换（如updateCheckFinished）

```mermaid
flowchart TD
Start(["用户操作"]) --> Check["调用 UpdateManager.checkForUpdates()"]
Check --> NetReq["发送HTTP请求"]
NetReq --> Resp{"响应有效且有新版本？"}
Resp --> |否| Finish["updateCheckFinished(false)"]
Resp --> |是| ShowDlg["updateCheckFinished(true)<br/>显示确认对话框"]
ShowDlg --> DL["用户点击“开始下载”"]
DL --> StartDL["UpdateManager.startDownload()"]
StartDL --> Progress["downloadProgress 变化"]
Progress --> Complete{"下载完成？"}
Complete --> |否| Progress
Complete --> |是| Install["用户点击“安装”"]
Install --> Launch["UpdateManager.installUpdate()"]
Launch --> Quit["应用退出"]
```

图表来源
- [Main.qml:375-409](file://FlowRecClient/Main.qml#L375-L409)
- [UpdateManager.cpp:39-108](file://FlowRecClient/UpdateManager.cpp#L39-L108)
- [UpdateManager.cpp:110-182](file://FlowRecClient/UpdateManager.cpp#L110-L182)

章节来源
- [Main.qml:375-409](file://FlowRecClient/Main.qml#L375-L409)

### 方法调用与参数说明
- checkForUpdates()
  - 作用：手动触发版本检查
  - 参数：无
  - 返回：无（通过updateCheckFinished信号异步通知）
  - QML调用：按钮onClick事件绑定
- startDownload()
  - 作用：开始下载安装包
  - 参数：无
  - 返回：无（通过downloadProgressChanged/downloadCompleteChanged驱动UI）
  - QML调用：确认对话框或工具栏按钮
- installUpdate()
  - 作用：启动安装器并退出应用
  - 参数：无
  - 返回：无（应用退出）
  - QML调用：下载完成后可见的安装按钮

章节来源
- [UpdateManager.h:39-46](file://FlowRecClient/UpdateManager.h#L39-L46)
- [UpdateManager.cpp:39-205](file://FlowRecClient/UpdateManager.cpp#L39-L205)

### 属性与信号说明
- 属性
  - updateAvailable：是否有可用更新
  - downloadInProgress：是否正在下载
  - downloadComplete：下载是否完成
  - downloadProgress：下载进度百分比
  - newVersion：服务器返回的新版本号
  - releaseNotes：服务器返回的发布说明
  - appVersion：当前应用版本（编译期宏注入）
- 信号
  - updateCheckFinished(hasUpdate)：手动检查结束，驱动对话框
  - downloadProgressChanged()/downloadCompleteChanged()/downloadInProgressChanged()/newVersionChanged()/releaseNotesChanged()/updateAvailableChanged()：用于UI状态同步

章节来源
- [UpdateManager.h:16-57](file://FlowRecClient/UpdateManager.h#L16-L57)
- [UpdateManager.cpp:54-108](file://FlowRecClient/UpdateManager.cpp#L54-L108)

## 依赖关系分析
- C++层依赖Qt6 Quick、Network、Widgets等模块
- CMake将UpdateManager注册为FlowRecClient模块的一部分，供QML导入
- UpdateManager内部依赖QNetworkAccessManager进行HTTP请求，QFile/QStandardPaths进行文件写入，QProcess进行安装器启动

```mermaid
graph LR
CMake["CMakeLists.txt<br/>注册FlowRecClient模块"] --> QMLMod["QML模块 FlowRecClient"]
QMLMod --> Main["Main.qml"]
Main --> UM["UpdateManager 单例"]
UM --> Net["QNetworkAccessManager"]
UM --> FS["QFile/QStandardPaths"]
UM --> Proc["QProcess"]
```

图表来源
- [CMakeLists.txt:79-113](file://FlowRecClient/CMakeLists.txt#L79-L113)
- [UpdateManager.cpp:1-14](file://FlowRecClient/UpdateManager.cpp#L1-L14)

章节来源
- [CMakeLists.txt:79-113](file://FlowRecClient/CMakeLists.txt#L79-L113)
- [UpdateManager.cpp:1-14](file://FlowRecClient/UpdateManager.cpp#L1-L14)

## 性能与内存优化
- 网络请求与文件写入
  - 使用QNetworkReply的readyRead/finished回调分块写入，避免一次性读取大文件导致内存峰值
  - 下载完成后及时关闭文件句柄并释放QNetworkReply
- UI刷新频率
  - 进度计算仅在数值变化时触发downloadProgressChanged，减少不必要的重绘
- 启动检查延迟
  - 应用启动3秒后执行静默检查，避免阻塞UI加载
- 版本比较
  - 采用逐段整数比较，时间复杂度O(n)，空间复杂度O(1)，避免正则表达式等高开销方案

章节来源
- [UpdateManager.cpp:135-151](file://FlowRecClient/UpdateManager.cpp#L135-L151)
- [UpdateManager.cpp:27-29](file://FlowRecClient/UpdateManager.cpp#L27-L29)
- [UpdateManager.cpp:216-228](file://FlowRecClient/UpdateManager.cpp#L216-L228)

## 故障排查指南
- 检查失败
  - 现象：updateCheckFinished(false)被触发
  - 可能原因：网络异常、JSON解析失败、服务器未返回有效字段
  - 处理：检查网络连通性、确认服务器返回格式正确
- 下载失败
  - 现象：下载过程中断、无法关闭文件
  - 可能原因：权限不足、磁盘空间不足、网络中断
  - 处理：确保临时目录可写、清理磁盘空间、重试下载
- 安装失败
  - 现象：installUpdate()后应用未退出或安装器未启动
  - 可能原因：安装器路径不存在、平台不支持
  - 处理：确认安装器存在且具备执行权限，检查平台分支逻辑

章节来源
- [UpdateManager.cpp:54-61](file://FlowRecClient/UpdateManager.cpp#L54-L61)
- [UpdateManager.cpp:159-167](file://FlowRecClient/UpdateManager.cpp#L159-L167)
- [UpdateManager.cpp:186-205](file://FlowRecClient/UpdateManager.cpp#L186-L205)

## 结论
UpdateManager以单例形式向QML提供了简洁而强大的更新能力：手动检查、静默下载与安装。通过属性与信号的配合，QML可以实时反映更新状态并引导用户完成升级。遵循本文的调用规范、异步处理与性能优化建议，可在保证用户体验的同时提升系统的稳定性与可维护性。

## 附录：常见使用场景与最佳实践

### 自动更新检查（启动时静默）
- 流程要点
  - 应用启动3秒后触发startupCheck
  - 若发现新版本，自动开始下载，无需用户确认
- 参考路径
  - [UpdateManager.cpp:27-29](file://FlowRecClient/UpdateManager.cpp#L27-L29)
  - [UpdateManager.cpp:34-37](file://FlowRecClient/UpdateManager.cpp#L34-L37)

### 手动更新触发（用户主动检查）
- 流程要点
  - 用户点击“检查更新”，调用checkForUpdates
  - 服务器返回有更新时，触发updateCheckFinished(true)，由QML弹出确认对话框
- 参考路径
  - [UpdateManager.cpp:39-42](file://FlowRecClient/UpdateManager.cpp#L39-L42)
  - [UpdateManager.cpp:104-107](file://FlowRecClient/UpdateManager.cpp#L104-L107)
  - [Main.qml:375-409](file://FlowRecClient/Main.qml#L375-L409)

### 下载进度监控与完成提示
- 流程要点
  - startDownload后，downloadInProgress与downloadProgress持续更新
  - 下载完成后downloadComplete为true，显示“安装”按钮
- 参考路径
  - [UpdateManager.cpp:110-133](file://FlowRecClient/UpdateManager.cpp#L110-L133)
  - [UpdateManager.cpp:142-151](file://FlowRecClient/UpdateManager.cpp#L142-L151)
  - [UpdateManager.cpp:153-182](file://FlowRecClient/UpdateManager.cpp#L153-L182)
  - [Main.qml:375-409](file://FlowRecClient/Main.qml#L375-L409)

### 安装并退出（跨平台）
- 流程要点
  - Windows：使用Inno Setup参数静默安装并关闭应用
  - Linux：赋予执行权限后启动安装器
  - macOS：使用open命令打开安装器
- 参考路径
  - [UpdateManager.cpp:184-205](file://FlowRecClient/UpdateManager.cpp#L184-L205)