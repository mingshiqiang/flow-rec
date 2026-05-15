# FlowRec

FlowRec 是一个桌面录制软件项目，采用“客户端 + 服务端”的架构设计。客户端负责桌面录制、音频采集、摄像头画中画、视频封装与本地交互；服务端负责版本检查、安装包下载与自动更新分发。

项目当前主要面向 Windows 桌面录制场景，客户端基于 C++、Qt 6 和 FFmpeg 开发，服务端基于 Java 21 与 Spring Boot 开发。

## 功能特性

- 支持全屏、区域、窗口等录制模式。
- 支持系统声音、麦克风输入采集与混合。
- 支持摄像头采集与画中画叠加。
- 支持 MP4、MKV 等常见封装格式。
- 支持录制参数配置，包括输出目录、分辨率、帧率、音频开关、设备选择等。
- 支持系统托盘、全局快捷键、最小化到托盘等桌面应用体验。
- 支持客户端版本检查、安装包下载与更新提示。
- 服务端通过 JSON 配置维护多平台版本信息，便于发布新版本。

## 技术栈

### 客户端

- C++17
- Qt 6.8+ / Qt Quick / Qt Quick Controls 2 / Qt Network / Qt Widgets
- CMake 3.16+
- FFmpeg 8.1 shared build
- Windows GDI / DXGI / WASAPI / DirectShow
- Inno Setup 安装包制作

### 服务端

- Java 21
- Spring Boot 4
- Spring Web
- Maven / Maven Wrapper
- Jackson Databind
- REST API

## 项目结构

```text
flow-rec/
├── FlowRecClient/              # 桌面录制客户端
│   ├── recording/              # 录制核心模块：屏幕、音频、摄像头、复用与编码
│   ├── third_part/             # 第三方依赖，主要是 FFmpeg
│   ├── Main.qml                # 主界面
│   ├── SettingsDialog.qml      # 设置界面
│   ├── RegionSelector.qml      # 区域选择界面
│   ├── CMakeLists.txt          # 客户端 CMake 构建配置
│   └── main.cpp                # 客户端入口
├── FlowRecServer/              # 更新服务端
│   ├── src/main/java/          # Spring Boot 源码
│   ├── src/main/resources/     # application.properties 与 version.json
│   ├── pom.xml                 # Maven 配置
│   └── 发布说明.md             # 服务端部署说明
├── docs/                       # 项目设计与开发文档
├── pkg_install/                # 安装包脚本与分发辅助脚本
├── readme-old.md               # 旧版说明
└── README.md                   # 项目说明文档
```

## 环境要求

### 客户端开发环境

- Windows 10 / Windows 11
- Visual Studio 2022，或其他支持 C++17 的 MSVC 工具链
- Qt 6.8 或更高版本
- CMake 3.16 或更高版本
- FFmpeg 8.1 shared build

项目默认从以下目录读取内置 FFmpeg：

```text
FlowRecClient/third_part/ffmpeg-8.1-full_build-shared
```

该目录应包含 `include`、`lib`、`bin` 等子目录。构建时 CMake 会导入 FFmpeg 的头文件、导入库和运行时 DLL，并在构建后将 DLL 复制到客户端可执行文件所在目录。

### 服务端开发环境

- JDK 21
- Maven 3.9+，或直接使用项目内置 Maven Wrapper
- Linux / Windows / macOS 均可运行，生产部署推荐 Linux 服务器

## 快速开始

### 1. 克隆项目

```bash
git clone https://github.com/your-name/flow-rec.git
cd flow-rec
```

### 2. 构建客户端

进入客户端目录：

```bash
cd FlowRecClient
```

使用 CMake 配置并构建：

```bash
cmake -B build -S . -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

构建完成后运行生成的 `appFlowRecClient.exe`。

如果程序启动时提示缺少 Qt 运行时依赖，可使用 Qt 自带的 `windeployqt` 部署依赖：

```bash
windeployqt --qmldir . path\to\appFlowRecClient.exe
```

### 3. 构建服务端

进入服务端目录：

```bash
cd FlowRecServer
```

Windows 下可以使用：

```bash
mvnw.cmd clean package
```

Linux / macOS 下可以使用：

```bash
./mvnw clean package
```

构建完成后，JAR 文件位于：

```text
FlowRecServer/target/FlowRecServer-0.0.1-SNAPSHOT.jar
```

启动服务：

```bash
java -jar target/FlowRecServer-0.0.1-SNAPSHOT.jar
```

默认监听端口为 `8080`。

## 服务端配置

服务端主要配置位于：

```text
FlowRecServer/src/main/resources/application.properties
```

核心配置如下：

```properties
server.port=8080
spring.datasource.url=jdbc:mysql://localhost:3306/flowrec?useUnicode=true&characterEncoding=utf8&serverTimezone=Asia/Shanghai
spring.datasource.username=flowrec
spring.datasource.password=flowrec
update.download-base-url=http://YOUR_SERVER_IP:8080/api/v1/update/download
update.installer-dir=/opt/flowrec/installers
auth.jwt.secret=CHANGE_ME_TO_A_LONG_RANDOM_SECRET_AT_LEAST_32_BYTES
auth.jwt.access-token-ttl=86400
wechat.app-id=YOUR_WECHAT_OPEN_PLATFORM_APP_ID
wechat.app-secret=YOUR_WECHAT_OPEN_PLATFORM_APP_SECRET
wechat.redirect-uri=http://YOUR_SERVER_IP:8080/api/v1/auth/wechat/callback
```

配置说明：

- `server.port`：服务端 HTTP 端口。
- `spring.datasource.*`：MySQL 连接配置，首次运行前需要先创建 `flowrec` 数据库和对应账号。
- `update.download-base-url`：返回给客户端的安装包下载接口基础地址。
- `update.installer-dir`：存放 `version.json` 与安装包文件的目录。
- `auth.jwt.secret`：JWT 签名密钥，生产环境必须替换为足够长的随机字符串。
- `auth.jwt.access-token-ttl`：登录令牌有效期，单位为秒。
- `wechat.app-id` / `wechat.app-secret`：微信开放平台网站应用配置。
- `wechat.redirect-uri`：微信扫码登录回调地址，必须与微信开放平台配置的授权回调域名匹配。

生产部署时，也可以在 JAR 同级目录放置外部 `application.properties`，用于覆盖 JAR 内默认配置。

## 版本更新配置

版本信息通过 `version.json` 管理。该文件应放在 `update.installer-dir` 指向的目录中。

示例：

```json
{
  "windows": {
    "version": "1.0.1",
    "filename": "flow_rec_setup_v1.0.1.exe",
    "releaseNotes": "Initial release.",
    "mandatory": false
  },
  "linux": {
    "version": "1.0.1",
    "filename": "FlowRec-linux.AppImage",
    "releaseNotes": "Initial release.",
    "mandatory": false
  },
  "macos": {
    "version": "1.0.1",
    "filename": "FlowRec-macos.dmg",
    "releaseNotes": "Initial release.",
    "mandatory": false
  }
}
```

发布新版本时，需要同步更新：

- `FlowRecClient/CMakeLists.txt` 中的客户端版本号。
- `pkg_install/flowrec_install.iss` 中的安装包版本号。
- 服务端安装包目录中的 `version.json`。
- 实际上传到服务器的安装包文件名。

## REST API

### 注册

```http
POST /api/v1/auth/register
Content-Type: application/json

{
  "username": "demo",
  "password": "123456"
}
```

成功后返回 JWT 与用户信息。

### 登录

```http
POST /api/v1/auth/login
Content-Type: application/json

{
  "username": "demo",
  "password": "123456"
}
```

响应示例：

```json
{
  "token": "jwt-token",
  "tokenType": "Bearer",
  "expiresIn": 86400,
  "user": {
    "id": 1,
    "username": "demo",
    "displayName": "demo",
    "avatarUrl": null,
    "wechatBound": false
  }
}
```

### 微信扫码登录

```http
POST /api/v1/auth/wechat/qrcode
```

服务端返回扫码会话 `state` 和二维码图片地址。客户端展示二维码后，轮询：

```http
GET /api/v1/auth/wechat/status?state=STATE
```

微信开放平台回调地址：

```http
GET /api/v1/auth/wechat/callback?code=CODE&state=STATE
```

扫码成功后，状态接口会返回与普通登录一致的 JWT 和用户信息。

### 检查更新

```http
GET /api/v1/update/check?platform=windows&currentVersion=1.0.0
```

参数说明：

- `platform`：平台标识，支持 `windows`、`linux`、`macos`。
- `currentVersion`：当前客户端版本号。

响应示例：

```json
{
  "latestVersion": "1.0.1",
  "updateAvailable": true,
  "downloadUrl": "http://YOUR_SERVER_IP:8080/api/v1/update/download?platform=windows&filename=flow_rec_setup_v1.0.1.exe",
  "filename": "flow_rec_setup_v1.0.1.exe",
  "releaseNotes": "Initial release.",
  "mandatory": false
}
```

### 下载安装包

```http
GET /api/v1/update/download?platform=windows&filename=flow_rec_setup_v1.0.1.exe
```

接口返回安装包文件流。如果文件不存在，将返回 `404 Not Found`。

## 客户端核心模块

- `RecordingManager`：面向 QML 暴露录制控制能力，负责启动、暂停、恢复、停止录制。
- `Recorder`：录制核心调度器，负责协调屏幕、音频、摄像头采集线程。
- `ScreenCapture` / `DxgiCapture`：屏幕采集模块，覆盖 GDI 与 DXGI 相关录制能力。
- `AudioCapture` / `WasapiCapture`：麦克风与系统音频采集模块。
- `CameraCapture`：摄像头采集模块。
- `Muxer`：音视频编码、混合、封装与输出模块。
- `SettingsManager`：录制配置与应用设置管理。
- `UpdateManager`：客户端更新检查、下载与安装流程管理。
- `TrayManager` / `GlobalShortcut`：系统托盘与全局快捷键支持。

## 服务端核心模块

- `FlowRecServerApplication`：Spring Boot 启动入口。
- `UpdateController`：提供版本检查和安装包下载接口。
- `UpdateService`：读取 `version.json`，比较版本号并生成下载地址。
- `UpdateProperties`：绑定 `update.*` 配置项。
- `UpdateCheckResponse`：封装更新检查响应数据。

## 打包与发布流程

### 客户端发布

1. 修改 `FlowRecClient/CMakeLists.txt` 中的项目版本号。
2. 使用 CMake 重新构建 Release 版本。
3. 使用 `windeployqt` 补齐 Qt 运行时依赖。
4. 确认 FFmpeg DLL 已随可执行文件一起复制。
5. 使用 Inno Setup 和 `pkg_install/flowrec_install.iss` 生成安装包。
6. 将安装包上传到服务端 `update.installer-dir` 指定目录。

### 服务端发布

1. 在 `FlowRecServer` 目录执行：

```bash
mvn clean package -DskipTests
```

2. 将生成的 JAR 上传到服务器。
3. 准备安装包目录，例如：

```bash
/workspace/java_project/flowrec/installers
```

4. 将 `version.json` 与客户端安装包放入安装包目录。
5. 在 JAR 同级目录配置 `application.properties`：

```properties
server.port=8080
update.download-base-url=http://你的服务器IP:8080/api/v1/update/download
update.installer-dir=/workspace/java_project/flowrec/installers
```

6. 启动服务：

```bash
java -jar FlowRecServer-0.0.1-SNAPSHOT.jar
```

## GitHub 上传建议

上传到 GitHub 前建议检查以下事项：

- 不要提交本地构建产物，例如 `build/`、`target/`、`.exe`、`.dll`、`.pdb`、`.obj`、安装包等。
- 如果希望仓库克隆后即可构建客户端，需要确认 FFmpeg 的 `include`、`lib`、`bin` 是否完整提交，或在 README 中提供单独下载方式。
- 当前项目依赖较大的 FFmpeg 预编译包，如果文件体积过大，建议使用 Git LFS 或改为文档说明下载地址。
- 不要提交真实服务器 IP、账号、密钥、证书等敏感信息。
- 建议补充开源许可证文件，例如 `LICENSE`。

## 常见问题

### CMake 找不到 Qt6

确认已安装 Qt 6.8+，并在配置 CMake 时指定 Qt 的 CMake 路径，例如：

```bash
cmake -B build -S . -DCMAKE_PREFIX_PATH="C:/Qt/6.8.3/msvc2022_64"
```

### FFmpeg 未找到

确认以下路径存在：

```text
FlowRecClient/third_part/ffmpeg-8.1-full_build-shared/include/libavcodec/avcodec.h
```

并确认 `bin` 目录下存在 FFmpeg 运行时 DLL，`lib` 目录下存在对应导入库。

### 服务端检查更新返回 500

通常是服务端无法读取 `version.json`，请检查：

- `update.installer-dir` 是否配置正确。
- `version.json` 是否位于该目录中。
- JSON 格式是否正确。
- 服务进程是否有文件读取权限。

### 下载接口返回 404

确认请求参数中的 `filename` 与 `version.json` 中对应平台的 `filename` 完全一致，并确认安装包文件确实存在于 `update.installer-dir` 目录。

## 文档

更多设计与实现细节可查看 `docs/` 目录，包括：

- 项目概述
- 快速开始
- 客户端架构设计
- 录制引擎技术
- 服务端架构设计
- API 参考文档
- 构建与部署说明

## 许可证

当前仓库尚未提供明确的开源许可证。上传到 GitHub 前，建议根据项目计划选择合适的许可证，例如 MIT、Apache-2.0 或 GPL 系列。

请注意：FFmpeg 及其依赖组件有独立的许可证要求，发布客户端安装包时应一并核对 FFmpeg 构建选项和许可证合规要求。
