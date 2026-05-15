# API参考文档

<cite>
**本文档引用的文件**
- [UpdateController.java](file://FlowRecServer/src/main/java/org/example/flowrecserver/controller/UpdateController.java)
- [UpdateService.java](file://FlowRecServer/src/main/java/org/example/flowrecserver/service/UpdateService.java)
- [UpdateCheckResponse.java](file://FlowRecServer/src/main/java/org/example/flowrecserver/dto/UpdateCheckResponse.java)
- [UpdateProperties.java](file://FlowRecServer/src/main/java/org/example/flowrecserver/config/UpdateProperties.java)
- [version.json](file://FlowRecServer/src/main/resources/version.json)
- [application.properties](file://FlowRecServer/src/main/resources/application.properties)
- [UpdateManager.cpp](file://FlowRecClient/UpdateManager.cpp)
- [UpdateManager.h](file://FlowRecClient/UpdateManager.h)
- [Main.qml](file://FlowRecClient/Main.qml)
- [pom.xml](file://FlowRecServer/pom.xml)
- [发布说明.md](file://FlowRecServer/发布说明.md)
- [readme.md](file://FlowRecClient/readme.md)
- [readme.md](file://readme.md)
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
本文件为FlowRec项目的API参考文档，涵盖服务端RESTful API与客户端JavaScript接口（QML单例）的完整说明。重点包括：
- 服务端版本检查接口与安装包下载接口的HTTP方法、URL模式、请求参数、响应格式
- 认证机制与错误码说明
- 客户端内部暴露的JavaScript接口（QML单例组件）方法调用、参数传递与返回值处理
- API版本管理与向后兼容性策略

## 项目结构
FlowRec采用前后端分离架构：
- 服务端：基于Spring Boot的Java应用，提供版本检查与下载服务
- 客户端：基于Qt6.8.3与QtQuick的桌面应用，通过QML单例组件与服务端交互

```mermaid
graph TB
subgraph "客户端"
QML["Main.qml"]
UMH["UpdateManager.h"]
UMC["UpdateManager.cpp"]
end
subgraph "服务端"
AC["UpdateController.java"]
AS["UpdateService.java"]
DTO["UpdateCheckResponse.java"]
CFG["UpdateProperties.java"]
RES["version.json"]
APP["application.properties"]
end
QML --> UMH
QML --> UMC
UMC --> AC
AC --> AS
AS --> DTO
AS --> CFG
AS --> RES
AC --> APP
```

**图表来源**
- [UpdateController.java:21-60](file://FlowRecServer/src/main/java/org/example/flowrecserver/controller/UpdateController.java#L21-L60)
- [UpdateService.java:15-72](file://FlowRecServer/src/main/java/org/example/flowrecserver/service/UpdateService.java#L15-L72)
- [UpdateCheckResponse.java:1-74](file://FlowRecServer/src/main/java/org/example/flowrecserver/dto/UpdateCheckResponse.java#L1-L74)
- [UpdateProperties.java:1-29](file://FlowRecServer/src/main/java/org/example/flowrecserver/config/UpdateProperties.java#L1-L29)
- [version.json:1-22](file://FlowRecServer/src/main/resources/version.json#L1-L22)
- [application.properties:1-11](file://FlowRecServer/src/main/resources/application.properties#L1-L11)

**章节来源**
- [UpdateController.java:21-60](file://FlowRecServer/src/main/java/org/example/flowrecserver/controller/UpdateController.java#L21-L60)
- [UpdateService.java:15-72](file://FlowRecServer/src/main/java/org/example/flowrecserver/service/UpdateService.java#L15-L72)
- [UpdateProperties.java:1-29](file://FlowRecServer/src/main/java/org/example/flowrecserver/config/UpdateProperties.java#L1-L29)
- [version.json:1-22](file://FlowRecServer/src/main/resources/version.json#L1-L22)
- [application.properties:1-11](file://FlowRecServer/src/main/resources/application.properties#L1-L11)

## 核心组件
- 服务端控制器：负责接收HTTP请求并返回JSON响应
- 服务端业务层：解析version.json，计算版本比较与下载链接
- 数据传输对象：封装版本检查响应字段
- 配置类：读取下载基础URL与安装包目录
- 客户端单例：封装网络请求、下载与安装逻辑，并在QML中暴露属性与方法

**章节来源**
- [UpdateController.java:21-60](file://FlowRecServer/src/main/java/org/example/flowrecserver/controller/UpdateController.java#L21-L60)
- [UpdateService.java:15-72](file://FlowRecServer/src/main/java/org/example/flowrecserver/service/UpdateService.java#L15-L72)
- [UpdateCheckResponse.java:1-74](file://FlowRecServer/src/main/java/org/example/flowrecserver/dto/UpdateCheckResponse.java#L1-L74)
- [UpdateProperties.java:1-29](file://FlowRecServer/src/main/java/org/example/flowrecserver/config/UpdateProperties.java#L1-L29)
- [UpdateManager.h:10-95](file://FlowRecClient/UpdateManager.h#L10-L95)
- [UpdateManager.cpp:15-248](file://FlowRecClient/UpdateManager.cpp#L15-L248)

## 架构总览
服务端通过Spring MVC提供REST接口，客户端通过QNetworkAccessManager发起HTTP请求，服务端返回JSON数据，客户端解析并驱动UI交互。

```mermaid
sequenceDiagram
participant Client as "客户端"
participant Controller as "UpdateController"
participant Service as "UpdateService"
participant FS as "文件系统"
Client->>Controller : "GET /api/v1/update/check?platform=&currentVersion="
Controller->>Service : "checkForUpdate(platform, currentVersion)"
Service->>FS : "读取version.json"
FS-->>Service : "版本信息"
Service-->>Controller : "UpdateCheckResponse"
Controller-->>Client : "200 OK + JSON"
Client->>Controller : "GET /api/v1/update/download?platform=&filename="
Controller->>FS : "校验文件存在"
FS-->>Controller : "资源"
Controller-->>Client : "200 OK + 文件流"
```

**图表来源**
- [UpdateController.java:33-59](file://FlowRecServer/src/main/java/org/example/flowrecserver/controller/UpdateController.java#L33-L59)
- [UpdateService.java:27-46](file://FlowRecServer/src/main/java/org/example/flowrecserver/service/UpdateService.java#L27-L46)
- [version.json:1-22](file://FlowRecServer/src/main/resources/version.json#L1-L22)

**章节来源**
- [UpdateController.java:33-59](file://FlowRecServer/src/main/java/org/example/flowrecserver/controller/UpdateController.java#L33-L59)
- [UpdateService.java:27-46](file://FlowRecServer/src/main/java/org/example/flowrecserver/service/UpdateService.java#L27-L46)

## 详细组件分析

### 服务端REST API规范

#### 接口概览
- 基础路径：/api/v1/update
- 版本检查接口：GET /api/v1/update/check
- 安装包下载接口：GET /api/v1/update/download

**章节来源**
- [UpdateController.java:22-59](file://FlowRecServer/src/main/java/org/example/flowrecserver/controller/UpdateController.java#L22-L59)

#### 版本检查接口
- 方法：GET
- 路径：/api/v1/update/check
- 查询参数：
  - platform：字符串，支持 windows、linux、macos（大小写不敏感）
  - currentVersion：字符串，当前客户端版本（语义化版本）
- 成功响应：200 OK，JSON对象
- 失败响应：500 Internal Server Error，文本错误信息

响应字段（JSON）：
- latestVersion：最新版本号（字符串）
- updateAvailable：是否存在可用更新（布尔）
- downloadUrl：下载地址（字符串；不存在时为null）
- filename：安装包文件名（字符串；不存在时为null）
- releaseNotes：更新说明（字符串）
- mandatory：是否强制更新（布尔）

**章节来源**
- [UpdateController.java:33-43](file://FlowRecServer/src/main/java/org/example/flowrecserver/controller/UpdateController.java#L33-L43)
- [UpdateService.java:27-46](file://FlowRecServer/src/main/java/org/example/flowrecserver/service/UpdateService.java#L27-L46)
- [UpdateCheckResponse.java:3-24](file://FlowRecServer/src/main/java/org/example/flowrecserver/dto/UpdateCheckResponse.java#L3-L24)
- [version.json:1-22](file://FlowRecServer/src/main/resources/version.json#L1-L22)

#### 安装包下载接口
- 方法：GET
- 路径：/api/v1/update/download
- 查询参数：
  - platform：字符串，目标平台（用于规范化）
  - filename：字符串，安装包文件名
- 成功响应：200 OK，application/octet-stream，Content-Disposition头设置为附件下载
- 失败响应：
  - 404 Not Found：文件不存在
  - 500 Internal Server Error：IO异常

**章节来源**
- [UpdateController.java:45-59](file://FlowRecServer/src/main/java/org/example/flowrecserver/controller/UpdateController.java#L45-L59)
- [application.properties:4-10](file://FlowRecServer/src/main/resources/application.properties#L4-L10)

#### 认证机制
- 当前实现未包含任何认证或授权逻辑
- 建议在生产环境中启用HTTPS与访问控制策略

**章节来源**
- [UpdateController.java:1-60](file://FlowRecServer/src/main/java/org/example/flowrecserver/controller/UpdateController.java#L1-L60)

#### 错误码与状态码
- 200 OK：请求成功
- 404 Not Found：下载接口找不到文件
- 500 Internal Server Error：服务端读取版本信息失败或IO异常

**章节来源**
- [UpdateController.java:40-42](file://FlowRecServer/src/main/java/org/example/flowrecserver/controller/UpdateController.java#L40-L42)
- [UpdateController.java:52-54](file://FlowRecServer/src/main/java/org/example/flowrecserver/controller/UpdateController.java#L52-L54)

#### 请求与响应示例
- 请求示例（版本检查）：
  - GET /api/v1/update/check?platform=windows&currentVersion=0.1.0
- 正常响应示例（摘自发布说明）：
  - {
    - "latestVersion": "1.0.1",
    - "updateAvailable": true,
    - "downloadUrl": "http://123.456.789.012:8080/api/v1/update/download?platform=windows&filename=flow_rec_setup_v1.0.1.exe",
    - "filename": "flow_rec_setup_v1.0.1.exe",
    - "releaseNotes": "Initial release.",
    - "mandatory": false
  - }

**章节来源**
- [发布说明.md:104-118](file://FlowRecServer/发布说明.md#L104-L118)

### 客户端JavaScript接口（QML单例）

#### 单例声明与导出
- 类型：UpdateManager（QML单例）
- 导出方式：QML_ELEMENT + QML_SINGLETON
- 属性（只读）：
  - updateAvailable：是否有可用更新（布尔）
  - downloadInProgress：下载进行中（布尔）
  - downloadComplete：下载完成（布尔）
  - downloadProgress：下载进度百分比（整数）
  - newVersion：新版本号（字符串）
  - releaseNotes：更新说明（字符串）
  - appVersion：当前应用版本（字符串，只读）
- 方法（可从QML调用）：
  - checkForUpdates()：手动检查更新
  - startDownload()：开始下载（需先收到更新通知）
  - installUpdate()：启动安装程序并退出应用

**章节来源**
- [UpdateManager.h:10-95](file://FlowRecClient/UpdateManager.h#L10-L95)

#### 内部实现要点
- 启动时延时3秒自动检查更新（静默下载）
- 手动检查时弹出对话框提示用户
- 下载完成后显示安装按钮
- 安装流程根据平台调用不同命令（Windows使用Inno Setup参数，Linux赋予可执行权限，macOS使用open）

**章节来源**
- [UpdateManager.cpp:26-30](file://FlowRecClient/UpdateManager.cpp#L26-L30)
- [UpdateManager.cpp:39-42](file://FlowRecClient/UpdateManager.cpp#L39-L42)
- [UpdateManager.cpp:184-205](file://FlowRecClient/UpdateManager.cpp#L184-L205)

#### QML集成示例
- 在Main.qml中通过Import导入模块后直接使用UpdateManager
- 使用属性绑定显示下载进度与更新状态
- 通过信号驱动UI交互（如点击“安装新版本”）

**章节来源**
- [Main.qml:1-10](file://FlowRecClient/Main.qml#L1-L10)
- [Main.qml:375-410](file://FlowRecClient/Main.qml#L375-L410)

### 数据模型与版本管理

#### 服务端数据模型
- UpdateCheckResponse：封装版本检查结果字段
- version.json：按平台分组存储版本信息（version、filename、releaseNotes、mandatory）

```mermaid
classDiagram
class UpdateCheckResponse {
+string latestVersion
+boolean updateAvailable
+string downloadUrl
+string filename
+string releaseNotes
+boolean mandatory
}
class UpdateService {
+checkForUpdate(platform, currentVersion) UpdateCheckResponse
-normalizePlatform(platform) string
-isNewer(latest, current) boolean
-parseVersion(v) int[]
}
UpdateService --> UpdateCheckResponse : "返回"
```

**图表来源**
- [UpdateCheckResponse.java:3-73](file://FlowRecServer/src/main/java/org/example/flowrecserver/dto/UpdateCheckResponse.java#L3-L73)
- [UpdateService.java:27-71](file://FlowRecServer/src/main/java/org/example/flowrecserver/service/UpdateService.java#L27-L71)

**章节来源**
- [UpdateCheckResponse.java:1-74](file://FlowRecServer/src/main/java/org/example/flowrecserver/dto/UpdateCheckResponse.java#L1-L74)
- [UpdateService.java:15-72](file://FlowRecServer/src/main/java/org/example/flowrecserver/service/UpdateService.java#L15-L72)
- [version.json:1-22](file://FlowRecServer/src/main/resources/version.json#L1-L22)

#### 版本管理与向后兼容
- 客户端内置currentVersion，服务端通过version.json中的latestVersion进行比较
- 仅当latest > current时才视为可用更新
- 服务端返回downloadUrl与filename，客户端据此下载与安装
- 项目说明指出：只要本地版本>=服务端version.json中的版本，就不会触发更新

**章节来源**
- [UpdateManager.cpp:207-214](file://FlowRecClient/UpdateManager.cpp#L207-L214)
- [UpdateManager.cpp:216-228](file://FlowRecClient/UpdateManager.cpp#L216-L228)
- [UpdateService.java:56-65](file://FlowRecServer/src/main/java/org/example/flowrecserver/service/UpdateService.java#L56-L65)
- [readme.md:6-13](file://readme.md#L6-L13)

## 依赖关系分析

```mermaid
graph LR
POM["pom.xml 依赖"] --> SB["spring-boot-starter-web"]
POM --> JACKSON["jackson-databind"]
AC["UpdateController"] --> AS["UpdateService"]
AS --> DTO["UpdateCheckResponse"]
AS --> CFG["UpdateProperties"]
AS --> RES["version.json"]
AC --> APP["application.properties"]
```

**图表来源**
- [pom.xml:32-49](file://FlowRecServer/pom.xml#L32-L49)
- [UpdateController.java:1-20](file://FlowRecServer/src/main/java/org/example/flowrecserver/controller/UpdateController.java#L1-L20)
- [UpdateService.java:1-25](file://FlowRecServer/src/main/java/org/example/flowrecserver/service/UpdateService.java#L1-L25)
- [UpdateCheckResponse.java:1-10](file://FlowRecServer/src/main/java/org/example/flowrecserver/dto/UpdateCheckResponse.java#L1-L10)
- [UpdateProperties.java:1-12](file://FlowRecServer/src/main/java/org/example/flowrecserver/config/UpdateProperties.java#L1-L12)
- [version.json:1-22](file://FlowRecServer/src/main/resources/version.json#L1-L22)
- [application.properties:1-11](file://FlowRecServer/src/main/resources/application.properties#L1-L11)

**章节来源**
- [pom.xml:32-49](file://FlowRecServer/pom.xml#L32-L49)

## 性能考虑
- 版本检查接口仅读取version.json，I/O开销极小
- 下载接口直接以流形式返回文件，避免内存峰值
- 客户端下载采用异步网络请求与进度回调，UI保持流畅
- 建议在服务端启用压缩与缓存策略以提升下载性能（可选）

## 故障排除指南
- 服务端无法读取version.json
  - 检查update.installer-dir配置是否正确指向包含version.json的目录
  - 确认文件权限允许进程读取
- 下载接口返回404
  - 确认filename参数与version.json中的文件名一致
  - 确认文件确实存在于安装包目录
- 版本检查未触发更新
  - 确认currentVersion格式符合语义化版本
  - 确认latestVersion大于currentVersion
- 客户端无法连接服务端
  - 检查update.downloadBaseUrl与serverBaseUrl配置
  - 确认防火墙放行端口

**章节来源**
- [application.properties:4-10](file://FlowRecServer/src/main/resources/application.properties#L4-L10)
- [UpdateController.java:45-59](file://FlowRecServer/src/main/java/org/example/flowrecserver/controller/UpdateController.java#L45-L59)
- [UpdateManager.cpp:243-247](file://FlowRecClient/UpdateManager.cpp#L243-L247)

## 结论
本文档提供了FlowRec项目服务端REST API与客户端QML单例接口的完整参考，包括接口定义、数据模型、错误处理与集成建议。建议在生产环境中补充认证与安全策略，并确保version.json与安装包目录的同步维护。

## 附录

### SDK使用指南（客户端）
- 在QML中导入模块后即可使用UpdateManager单例
- 常见用法：
  - 调用checkForUpdates()触发手动检查
  - 监听updateAvailable与downloadProgress属性变化更新UI
  - 下载完成后调用installUpdate()启动安装

**章节来源**
- [UpdateManager.h:24-47](file://FlowRecClient/UpdateManager.h#L24-L47)
- [Main.qml:375-410](file://FlowRecClient/Main.qml#L375-L410)

### 配置项速查
- 服务端配置（application.properties）
  - server.port：监听端口
  - update.download-base-url：下载接口基础URL
  - update.installer-dir：安装包与version.json所在目录

**章节来源**
- [application.properties:1-11](file://FlowRecServer/src/main/resources/application.properties#L1-L11)