# 服务端REST API

<cite>
**本文引用的文件**
- [UpdateController.java](file://FlowRecServer/src/main/java/org/example/flowrecserver/controller/UpdateController.java)
- [UpdateService.java](file://FlowRecServer/src/main/java/org/example/flowrecserver/service/UpdateService.java)
- [UpdateCheckResponse.java](file://FlowRecServer/src/main/java/org/example/flowrecserver/dto/UpdateCheckResponse.java)
- [UpdateProperties.java](file://FlowRecServer/src/main/java/org/example/flowrecserver/config/UpdateProperties.java)
- [version.json](file://FlowRecServer/src/main/resources/version.json)
- [application.properties](file://FlowRecServer/src/main/resources/application.properties)
- [FlowRecServerApplication.java](file://FlowRecServer/src/main/java/org/example/flowrecserver/FlowRecServerApplication.java)
</cite>

## 目录
1. [简介](#简介)
2. [项目结构](#项目结构)
3. [核心组件](#核心组件)
4. [架构总览](#架构总览)
5. [详细组件分析](#详细组件分析)
6. [依赖分析](#依赖分析)
7. [性能考量](#性能考量)
8. [故障排查指南](#故障排查指南)
9. [结论](#结论)
10. [附录](#附录)

## 简介
本文件为 FlowRec 服务端 REST API 的接口文档，重点覆盖以下两个接口：
- 版本检查接口：GET /api/v1/update/check
- 安装包下载接口：GET /api/v1/update/download

文档将详细说明 HTTP 规范（方法、路径、查询参数）、请求与响应格式、错误处理与状态码、以及版本配置文件 version.json 的结构与用途。同时提供 curl 命令示例与 JSON 响应示例，并讨论 API 调用限制、缓存策略与安全注意事项。

## 项目结构
后端采用 Spring Boot 应用，主要模块如下：
- 控制器层：负责接收 HTTP 请求并返回响应
- 服务层：负责读取版本配置、解析版本号、生成下载链接
- DTO 层：封装响应数据结构
- 配置层：读取 application.properties 中的更新相关配置
- 资源文件：version.json 存放各平台的版本信息；application.properties 提供基础配置

```mermaid
graph TB
subgraph "应用启动"
A["FlowRecServerApplication<br/>启动入口"]
end
subgraph "控制器"
C["UpdateController<br/>/api/v1/update/*"]
end
subgraph "服务"
S["UpdateService<br/>读取version.json<br/>版本比较"]
end
subgraph "配置"
P["UpdateProperties<br/>update.* 配置"]
end
subgraph "资源"
R["version.json<br/>各平台版本信息"]
AP["application.properties<br/>基础配置"]
end
A --> C
C --> S
S --> R
C --> P
P --> AP
```

图表来源
- [FlowRecServerApplication.java:1-17](file://FlowRecServer/src/main/java/org/example/flowrecserver/FlowRecServerApplication.java#L1-L17)
- [UpdateController.java:1-62](file://FlowRecServer/src/main/java/org/example/flowrecserver/controller/UpdateController.java#L1-L62)
- [UpdateService.java:1-73](file://FlowRecServer/src/main/java/org/example/flowrecserver/service/UpdateService.java#L1-L73)
- [UpdateProperties.java:1-29](file://FlowRecServer/src/main/java/org/example/flowrecserver/config/UpdateProperties.java#L1-L29)
- [version.json:1-22](file://FlowRecServer/src/main/resources/version.json#L1-L22)
- [application.properties:1-11](file://FlowRecServer/src/main/resources/application.properties#L1-L11)

章节来源
- [FlowRecServerApplication.java:1-17](file://FlowRecServer/src/main/java/org/example/flowrecserver/FlowRecServerApplication.java#L1-L17)
- [application.properties:1-11](file://FlowRecServer/src/main/resources/application.properties#L1-L11)

## 核心组件
- UpdateController：提供 /api/v1/update/check 与 /api/v1/update/download 两个端点，负责参数校验、异常捕获与响应构造。
- UpdateService：读取 version.json，按平台选择最新版本信息，进行版本号比较，生成下载链接。
- UpdateCheckResponse：封装版本检查的响应字段。
- UpdateProperties：从 application.properties 绑定 update.* 配置项。
- version.json：存放各平台的版本号、文件名、发布说明与是否强制更新等信息。

章节来源
- [UpdateController.java:1-62](file://FlowRecServer/src/main/java/org/example/flowrecserver/controller/UpdateController.java#L1-L62)
- [UpdateService.java:1-73](file://FlowRecServer/src/main/java/org/example/flowrecserver/service/UpdateService.java#L1-L73)
- [UpdateCheckResponse.java:1-74](file://FlowRecServer/src/main/java/org/example/flowrecserver/dto/UpdateCheckResponse.java#L1-L74)
- [UpdateProperties.java:1-29](file://FlowRecServer/src/main/java/org/example/flowrecserver/config/UpdateProperties.java#L1-L29)
- [version.json:1-22](file://FlowRecServer/src/main/resources/version.json#L1-L22)

## 架构总览
下图展示客户端到服务端的关键交互流程，包括版本检查与安装包下载两个过程。

```mermaid
sequenceDiagram
participant Client as "客户端"
participant Ctrl as "UpdateController"
participant Svc as "UpdateService"
participant FS as "文件系统"
participant Props as "UpdateProperties"
Note over Client : 版本检查
Client->>Ctrl : GET /api/v1/update/check?platform=...&currentVersion=...
Ctrl->>Svc : checkForUpdate(platform, currentVersion)
Svc->>FS : 读取 version.json
FS-->>Svc : 平台节点数据
Svc->>Props : 获取 downloadBaseUrl
Props-->>Svc : 基础下载地址
Svc-->>Ctrl : UpdateCheckResponse
Ctrl-->>Client : 200 OK + JSON
Note over Client : 安装包下载
Client->>Ctrl : GET /api/v1/update/download?platform=...&filename=...
Ctrl->>FS : 解析文件路径并加载资源
FS-->>Ctrl : 文件资源或不存在
alt 文件存在
Ctrl-->>Client : 200 OK + application/octet-stream
else 文件不存在
Ctrl-->>Client : 404 Not Found
end
```

图表来源
- [UpdateController.java:33-59](file://FlowRecServer/src/main/java/org/example/flowrecserver/controller/UpdateController.java#L33-L59)
- [UpdateService.java:27-46](file://FlowRecServer/src/main/java/org/example/flowrecserver/service/UpdateService.java#L27-L46)
- [UpdateProperties.java:8-27](file://FlowRecServer/src/main/java/org/example/flowrecserver/config/UpdateProperties.java#L8-L27)
- [version.json:1-22](file://FlowRecServer/src/main/resources/version.json#L1-L22)

## 详细组件分析

### 接口一：版本检查 /api/v1/update/check
- 方法：GET
- 路径：/api/v1/update/check
- 查询参数：
  - platform：字符串，目标平台标识（支持 windows、linux、macos）
  - currentVersion：字符串，当前客户端版本号（语义化版本字符串）
- 成功响应：200 OK，返回 JSON 对象 UpdateCheckResponse
- 失败响应：
  - 500 Internal Server Error：当读取 version.json 或解析 JSON 出错时，返回错误消息字符串
- 响应体字段（UpdateCheckResponse）：
  - latestVersion：字符串，最新版本号
  - updateAvailable：布尔值，是否存在可用更新
  - downloadUrl：字符串，下载链接（仅在有更新时返回）
  - filename：字符串，对应平台的安装包文件名
  - releaseNotes：字符串，发布说明
  - mandatory：布尔值，是否强制更新

请求示例（curl）
- curl -i "http://YOUR_SERVER_IP:8080/api/v1/update/check?platform=windows&currentVersion=1.0.0"

响应示例（JSON）
- {
  "latestVersion": "1.0.1",
  "updateAvailable": true,
  "downloadUrl": "http://YOUR_SERVER_IP:8080/api/v1/update/download?platform=windows&filename=flow_rec_setup_v1.0.1.exe",
  "filename": "flow_rec_setup_v1.0.1.exe",
  "releaseNotes": "Initial release.",
  "mandatory": false
}

章节来源
- [UpdateController.java:33-43](file://FlowRecServer/src/main/java/org/example/flowrecserver/controller/UpdateController.java#L33-L43)
- [UpdateService.java:27-46](file://FlowRecServer/src/main/java/org/example/flowrecserver/service/UpdateService.java#L27-L46)
- [UpdateCheckResponse.java:3-73](file://FlowRecServer/src/main/java/org/example/flowrecserver/dto/UpdateCheckResponse.java#L3-L73)

### 接口二：安装包下载 /api/v1/update/download
- 方法：GET
- 路径：/api/v1/update/download
- 查询参数：
  - platform：字符串，目标平台标识（支持 windows、linux、macos）
  - filename：字符串，安装包文件名（来自 version.json）
- 成功响应：200 OK，Content-Type: application/octet-stream，响应体为文件流
- 失败响应：
  - 404 Not Found：当指定文件不存在时
  - 500 Internal Server Error：当内部异常发生时（如资源加载失败）

请求示例（curl）
- curl -L -O "http://YOUR_SERVER_IP:8080/api/v1/update/download?platform=windows&filename=flow_rec_setup_v1.0.1.exe"

章节来源
- [UpdateController.java:45-59](file://FlowRecServer/src/main/java/org/example/flowrecserver/controller/UpdateController.java#L45-L59)

### 版本配置文件 version.json
- 位置：由配置项 update.installer-dir 指定目录下的 version.json
- 结构要点：
  - 根对象包含平台键（windows、linux、macos）
  - 每个平台对象包含：
    - version：字符串，版本号
    - filename：字符串，安装包文件名
    - releaseNotes：字符串，发布说明
    - mandatory：布尔值，是否强制更新
- 更新流程：
  - 修改 version.json 中对应平台的 version、filename、releaseNotes、mandatory 字段
  - 客户端通过 /api/v1/update/check 获取最新版本信息
  - 客户端根据 downloadUrl 下载安装包

章节来源
- [version.json:1-22](file://FlowRecServer/src/main/resources/version.json#L1-L22)
- [UpdateService.java:27-46](file://FlowRecServer/src/main/java/org/example/flowrecserver/service/UpdateService.java#L27-L46)

### 错误处理与状态码
- 版本检查接口：
  - 500：读取版本信息失败（IO 异常）
- 下载接口：
  - 404：文件不存在
  - 500：其他内部异常

章节来源
- [UpdateController.java:37-42](file://FlowRecServer/src/main/java/org/example/flowrecserver/controller/UpdateController.java#L37-L42)
- [UpdateController.java:52-54](file://FlowRecServer/src/main/java/org/example/flowrecserver/controller/UpdateController.java#L52-L54)

## 依赖分析
- 控制器依赖服务层与配置属性
- 服务层依赖配置属性与文件系统中的 version.json
- 配置属性绑定 application.properties 中的 update.* 前缀
- 应用启动类启用配置属性绑定

```mermaid
classDiagram
class FlowRecServerApplication
class UpdateController {
+check(platform, currentVersion)
+download(platform, filename)
}
class UpdateService {
+checkForUpdate(platform, currentVersion)
}
class UpdateProperties {
+downloadBaseUrl
+installerDir
}
class UpdateCheckResponse {
+latestVersion
+updateAvailable
+downloadUrl
+filename
+releaseNotes
+mandatory
}
FlowRecServerApplication --> UpdateController : "启动并注册"
UpdateController --> UpdateService : "调用"
UpdateController --> UpdateProperties : "读取配置"
UpdateService --> UpdateProperties : "读取配置"
UpdateService --> UpdateCheckResponse : "构造响应"
```

图表来源
- [FlowRecServerApplication.java:8-16](file://FlowRecServer/src/main/java/org/example/flowrecserver/FlowRecServerApplication.java#L8-L16)
- [UpdateController.java:25-31](file://FlowRecServer/src/main/java/org/example/flowrecserver/controller/UpdateController.java#L25-L31)
- [UpdateService.java:20-25](file://FlowRecServer/src/main/java/org/example/flowrecserver/service/UpdateService.java#L20-L25)
- [UpdateProperties.java:8-27](file://FlowRecServer/src/main/java/org/example/flowrecserver/config/UpdateProperties.java#L8-L27)
- [UpdateCheckResponse.java:3-73](file://FlowRecServer/src/main/java/org/example/flowrecserver/dto/UpdateCheckResponse.java#L3-L73)

章节来源
- [FlowRecServerApplication.java:1-17](file://FlowRecServer/src/main/java/org/example/flowrecserver/FlowRecServerApplication.java#L1-L17)
- [UpdateController.java:1-62](file://FlowRecServer/src/main/java/org/example/flowrecserver/controller/UpdateController.java#L1-L62)
- [UpdateService.java:1-73](file://FlowRecServer/src/main/java/org/example/flowrecserver/service/UpdateService.java#L1-L73)
- [UpdateProperties.java:1-29](file://FlowRecServer/src/main/java/org/example/flowrecserver/config/UpdateProperties.java#L1-L29)

## 性能考量
- 版本检查：
  - 读取与解析 version.json 为本地文件操作，开销较小
  - 版本比较采用整数数组逐段比较，时间复杂度 O(k)，k 为版本号段数量
- 下载接口：
  - 使用 UrlResource 直接返回文件流，避免额外拷贝
  - 建议在反向代理层开启压缩与缓存（见“安全与缓存建议”）
- 缓存策略建议：
  - 客户端可对 /api/v1/update/check 的响应进行短期缓存（例如 5 分钟），以减少重复请求
  - 下载接口不建议缓存，确保每次都能获取最新文件

[本节为通用性能建议，无需特定文件引用]

## 故障排查指南
- 问题：版本检查返回 500
  - 可能原因：version.json 无法读取或 JSON 格式不正确
  - 排查步骤：确认 update.installer-dir 指向的目录包含 version.json，且文件可读
- 问题：下载返回 404
  - 可能原因：filename 与 version.json 中的文件名不一致，或文件未放置于 update.installer-dir
  - 排查步骤：核对 filename 参数与 version.json 中对应平台的 filename 字段一致
- 问题：下载文件损坏或不完整
  - 可能原因：网络中断或代理层截断
  - 排查步骤：使用 curl -L -O 进行下载验证，确认 Content-Length 与实际大小一致

章节来源
- [UpdateController.java:37-42](file://FlowRecServer/src/main/java/org/example/flowrecserver/controller/UpdateController.java#L37-L42)
- [UpdateController.java:52-54](file://FlowRecServer/src/main/java/org/example/flowrecserver/controller/UpdateController.java#L52-L54)

## 结论
本文档系统性地描述了 FlowRec 服务端的版本检查与安装包下载接口，明确了 HTTP 规范、响应结构、错误处理与配置方式。通过合理配置 version.json 与 application.properties，即可实现跨平台的自动更新能力。建议结合缓存与安全策略，进一步提升用户体验与安全性。

[本节为总结性内容，无需特定文件引用]

## 附录

### API 规范汇总
- 版本检查
  - 方法：GET
  - 路径：/api/v1/update/check
  - 查询参数：platform、currentVersion
  - 成功响应：200 OK，JSON（UpdateCheckResponse）
  - 失败响应：500 Internal Server Error（错误消息字符串）
- 安装包下载
  - 方法：GET
  - 路径：/api/v1/update/download
  - 查询参数：platform、filename
  - 成功响应：200 OK，application/octet-stream
  - 失败响应：404 Not Found 或 500 Internal Server Error

章节来源
- [UpdateController.java:33-59](file://FlowRecServer/src/main/java/org/example/flowrecserver/controller/UpdateController.java#L33-L59)

### 配置项说明
- update.download-base-url：用于拼接 downloadUrl 的基础地址
- update.installer-dir：包含 version.json 与安装包的绝对路径

章节来源
- [application.properties:4-10](file://FlowRecServer/src/main/resources/application.properties#L4-L10)
- [UpdateProperties.java:8-27](file://FlowRecServer/src/main/java/org/example/flowrecserver/config/UpdateProperties.java#L8-L27)

### 版本比较算法
- 将版本号按点号分割为整数数组
- 逐段比较，若某段更大则新版本更高
- 若前缀完全相等，则位数多者更高

```mermaid
flowchart TD
Start(["开始"]) --> Parse["解析 latest 与 current 为整数数组"]
Parse --> Compare["逐段比较"]
Compare --> Newer{"latest > current ?"}
Newer --> |是| RetTrue["返回 true有更新"]
Newer --> |否| EqualLen{"长度相等？"}
EqualLen --> |是| RetFalse["返回 false无更新"]
EqualLen --> |否| LenNewer{"latest 长度更大？"}
LenNewer --> |是| RetTrue
LenNewer --> |否| RetFalse
```

图表来源
- [UpdateService.java:56-71](file://FlowRecServer/src/main/java/org/example/flowrecserver/service/UpdateService.java#L56-L71)