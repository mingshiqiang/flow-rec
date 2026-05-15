# FFmpeg集成方案

<cite>
**本文档引用的文件**
- [FFmpegUtils.h](file://FlowRecClient/recording/FFmpegUtils.h)
- [FFmpegUtils.cpp](file://FlowRecClient/recording/FFmpegUtils.cpp)
- [Muxer.h](file://FlowRecClient/recording/Muxer.h)
- [Muxer.cpp](file://FlowRecClient/recording/Muxer.cpp)
- [Recorder.h](file://FlowRecClient/recording/Recorder.h)
- [Recorder.cpp](file://FlowRecClient/recording/Recorder.cpp)
- [ScreenCapture.h](file://FlowRecClient/recording/ScreenCapture.h)
- [ScreenCapture.cpp](file://FlowRecClient/recording/ScreenCapture.cpp)
- [CameraCapture.h](file://FlowRecClient/recording/CameraCapture.h)
- [AudioCapture.h](file://FlowRecClient/recording/AudioCapture.h)
- [WasapiCapture.h](file://FlowRecClient/recording/WasapiCapture.h)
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

## 简介
本文件系统性阐述FlowRec客户端中的FFmpeg集成方案，重点围绕FFmpegUtils工具类的设计与实现，以及Muxer录制器的完整数据通路。内容涵盖：
- FFmpeg库的初始化与日志桥接
- 上下文生命周期管理（输入/输出、编解码器、滤镜图）
- 像素格式转换（RGB/BGRA到YUV420P）与色彩空间处理
- 编码器配置与选择（视频：H.264硬件加速优先；音频：AAC）
- 错误处理机制、性能监控与内存泄漏防护策略
- 多线程录制流水线（屏幕/摄像头/音频输入）与时间基同步

## 项目结构
该项目采用“功能模块化 + 资源RAII封装”的组织方式：
- 录制控制层：Recorder负责启动/停止录制、多线程调度与设备管理
- 输入采集层：ScreenCapture、CameraCapture、AudioCapture、WasapiCapture分别封装不同来源的输入
- 编解码与复用层：Muxer统一管理编码器、滤镜图、像素/采样格式转换，并写入容器
- 工具与适配层：FFmpegUtils提供错误字符串转换、日志桥接与各类RAII删除器

```mermaid
graph TB
subgraph "应用层"
UI["界面/设置"]
RM["录制管理器"]
end
subgraph "录制控制层"
REC["Recorder<br/>录制控制器"]
end
subgraph "输入采集层"
SCR["ScreenCapture<br/>屏幕采集(gdigrab)"]
CAM["CameraCapture<br/>摄像头(dshow)"]
MIC["AudioCapture<br/>麦克风(dshow)"]
WAS["WasapiCapture<br/>系统音频(loopback)"]
end
subgraph "编解码与复用层"
MUX["Muxer<br/>视频/音频编码+复用"]
FFMU["FFmpegUtils<br/>日志/错误/RAII"]
end
UI --> RM --> REC
REC --> SCR
REC --> CAM
REC --> MIC
REC --> WAS
REC --> MUX
MUX --> FFMU
```

**图表来源**
- [Recorder.h:73-125](file://FlowRecClient/recording/Recorder.h#L73-L125)
- [Recorder.cpp:37-266](file://FlowRecClient/recording/Recorder.cpp#L37-L266)
- [Muxer.h:77-242](file://FlowRecClient/recording/Muxer.h#L77-L242)
- [FFmpegUtils.h:16-68](file://FlowRecClient/recording/FFmpegUtils.h#L16-L68)

**章节来源**
- [Recorder.h:1-125](file://FlowRecClient/recording/Recorder.h#L1-L125)
- [Recorder.cpp:1-457](file://FlowRecClient/recording/Recorder.cpp#L1-L457)
- [Muxer.h:1-242](file://FlowRecClient/recording/Muxer.h#L1-L242)
- [FFmpegUtils.h:1-68](file://FlowRecClient/recording/FFmpegUtils.h#L1-L68)

## 核心组件
- FFmpegUtils：提供错误字符串转换、FFmpeg日志回调安装、各类RAII删除器（AVFormatContext、AVCodecContext、Sws/SwrContext、AVFrame、AVPacket、AVAudioFifo），确保异常路径自动释放资源。
- Muxer：录制器核心，负责：
  - 视频：BMP解码（屏幕）→缩放→编码（H.264/H.264硬件加速）→写入容器
  - 音频：多路输入（DirectShow/DShow + WASAPI）→解码→滤镜图（amix混合/aformat标准化）→AAC编码→写入容器
  - 时间基归一与暂停补偿、PiP叠加、相机帧缓存
- Recorder：多线程协调器，将各输入源的数据送入Muxer，负责生命周期管理与错误上报。

**章节来源**
- [FFmpegUtils.h:16-68](file://FlowRecClient/recording/FFmpegUtils.h#L16-L68)
- [FFmpegUtils.cpp:12-123](file://FlowRecClient/recording/FFmpegUtils.cpp#L12-L123)
- [Muxer.h:77-242](file://FlowRecClient/recording/Muxer.h#L77-L242)
- [Muxer.cpp:82-170](file://FlowRecClient/recording/Muxer.cpp#L82-L170)
- [Recorder.h:73-125](file://FlowRecClient/recording/Recorder.h#L73-L125)
- [Recorder.cpp:19-266](file://FlowRecClient/recording/Recorder.cpp#L19-L266)

## 架构总览
整体流程从Recorder启动，打开各输入设备，构建Muxer的编码器与滤镜图，随后在独立线程中读取输入数据，经Muxer进行解码/转换/编码，最终写入容器文件。

```mermaid
sequenceDiagram
participant UI as "界面"
participant REC as "Recorder"
participant SCR as "ScreenCapture"
participant CAM as "CameraCapture"
participant MIC as "AudioCapture"
participant WAS as "WasapiCapture"
participant MUX as "Muxer"
participant FFMU as "FFmpegUtils"
UI->>REC : "开始录制(参数)"
REC->>FFMU : "installFFmpegLogCallback()"
REC->>SCR : "open(spec)"
REC->>CAM : "open(device,fps)"
REC->>MIC : "open(device)"
REC->>WAS : "open()"
REC->>MUX : "open(options)"
Note over REC,MUX : "构建视频/音频编码器、滤镜图、缩放器"
par "视频线程"
SCR-->>REC : "av_read_frame() 返回视频包"
REC->>MUX : "writeVideoPacket(pkt)"
MUX->>MUX : "BMP解码→缩放到YUV420P"
MUX->>MUX : "编码H.264/H.264硬件加速"
MUX->>REC : "写入容器成功"
and "摄像头线程(PiP)"
CAM-->>REC : "av_read_frame() 返回相机包"
REC->>MUX : "writeCameraPacket(pkt)"
MUX->>MUX : "相机解码→缩放→叠加到主画面"
and "音频线程(系统音频)"
WAS-->>REC : "readFrame(frame)"
REC->>MUX : "writeAudioFrame(index,frame)"
MUX->>MUX : "滤镜(amix/aformat)→AAC编码"
and "音频线程(麦克风)"
MIC-->>REC : "av_read_frame() 返回音频包"
REC->>MUX : "writeAudioPacket(index,pkt)"
MUX->>MUX : "解码→滤镜→AAC编码"
end
UI->>REC : "停止录制"
REC->>MUX : "flushAndClose()"
MUX->>MUX : "刷新滤镜/编码器→写入尾部→释放资源"
```

**图表来源**
- [Recorder.cpp:37-266](file://FlowRecClient/recording/Recorder.cpp#L37-L266)
- [Muxer.cpp:82-170](file://FlowRecClient/recording/Muxer.cpp#L82-L170)
- [Muxer.cpp:834-866](file://FlowRecClient/recording/Muxer.cpp#L834-L866)
- [Muxer.cpp:868-949](file://FlowRecClient/recording/Muxer.cpp#L868-L949)
- [Muxer.cpp:1052-1103](file://FlowRecClient/recording/Muxer.cpp#L1052-L1103)

## 详细组件分析

### FFmpegUtils工具类
- 错误字符串转换：将FFmpeg错误码转换为可读QString，便于日志与UI提示。
- 日志桥接：安装回调函数，将FFmpeg日志转发至Qt日志系统，过滤冗余信息，区分错误/警告/调试级别。
- RAII删除器：为AVFormatContext、AVCodecContext、SwsContext、SwrContext、AVFrame、AVPacket、AVAudioFifo提供析构器，保证异常路径自动释放，避免资源泄漏。

```mermaid
classDiagram
class FFmpegUtils {
+ffErr(code) QString
+installFFmpegLogCallback() void
}
class AVFormatInputDeleter {
+operator()(AVFormatContext*) void
}
class AVFormatOutputDeleter {
+operator()(AVFormatContext*) void
}
class AVCodecCtxDeleter {
+operator()(AVCodecContext*) void
}
class SwsCtxDeleter {
+operator()(SwsContext*) void
}
class SwrCtxDeleter {
+operator()(SwrContext*) void
}
class AVFrameDeleter {
+operator()(AVFrame*) void
}
class AVPacketDeleter {
+operator()(AVPacket*) void
}
class AVAudioFifoDeleter {
+operator()(AVAudioFifo*) void
}
FFmpegUtils --> AVFormatInputDeleter : "使用"
FFmpegUtils --> AVFormatOutputDeleter : "使用"
FFmpegUtils --> AVCodecCtxDeleter : "使用"
FFmpegUtils --> SwsCtxDeleter : "使用"
FFmpegUtils --> SwrCtxDeleter : "使用"
FFmpegUtils --> AVFrameDeleter : "使用"
FFmpegUtils --> AVPacketDeleter : "使用"
FFmpegUtils --> AVAudioFifoDeleter : "使用"
```

**图表来源**
- [FFmpegUtils.h:29-67](file://FlowRecClient/recording/FFmpegUtils.h#L29-L67)
- [FFmpegUtils.cpp:12-123](file://FlowRecClient/recording/FFmpegUtils.cpp#L12-L123)

**章节来源**
- [FFmpegUtils.h:16-68](file://FlowRecClient/recording/FFmpegUtils.h#L16-L68)
- [FFmpegUtils.cpp:12-123](file://FlowRecClient/recording/FFmpegUtils.cpp#L12-L123)

### Muxer组件
- 视频路径：根据模式选择屏幕或摄像头作为源，BMP解码→sws缩放到YUV420P→编码器编码→容器写入。
- 音频路径：多路输入通过滤镜图混合与重采样/重格式化，最终AAC编码写入。
- 时间基与暂停补偿：记录首帧PTS并归一化，暂停时计算偏移量，恢复后保持连续时间轴。
- PiP支持：相机帧解码/缩放后叠加到主画面指定角落，偶数对齐以满足YUV420P要求。
- 编码器选择：优先硬件编码器（NVENC/QSV/AMF），失败则回退到libx264；根据像素吞吐动态选择预设。

```mermaid
flowchart TD
Start(["进入Muxer::open"]) --> CheckMode{"视频源模式?"}
CheckMode --> |ScreenOnly/PiP| OpenVDec["打开BMP视频解码器"]
CheckMode --> |CameraOnly| OpenCamDec["打开相机解码器"]
OpenVDec --> OpenVEnc["选择并打开视频编码器(H.264/H.264硬件)"]
OpenCamDec --> OpenVEnc
OpenVEnc --> OpenScaler["创建缩放器(sws)"]
OpenScaler --> OpenAEnc{"有音频输入?"}
OpenAEnc --> |否| WriteHeader["写入容器头"]
OpenAEnc --> |是| OpenADec["打开音频解码器(按需)"]
OpenADec --> OpenAFilt["构建滤镜图(amix/aformat)"]
OpenAFilt --> OpenAEnc2["打开AAC编码器"]
OpenAEnc2 --> WriteHeader
WriteHeader --> AllocYUV["预分配YUV缓冲帧"]
AllocYUV --> End(["完成"])
```

**图表来源**
- [Muxer.cpp:82-170](file://FlowRecClient/recording/Muxer.cpp#L82-L170)
- [Muxer.cpp:229-290](file://FlowRecClient/recording/Muxer.cpp#L229-L290)
- [Muxer.cpp:292-317](file://FlowRecClient/recording/Muxer.cpp#L292-L317)
- [Muxer.cpp:321-364](file://FlowRecClient/recording/Muxer.cpp#L321-L364)
- [Muxer.cpp:366-420](file://FlowRecClient/recording/Muxer.cpp#L366-L420)
- [Muxer.cpp:434-562](file://FlowRecClient/recording/Muxer.cpp#L434-L562)

**章节来源**
- [Muxer.h:77-242](file://FlowRecClient/recording/Muxer.h#L77-L242)
- [Muxer.cpp:82-170](file://FlowRecClient/recording/Muxer.cpp#L82-L170)
- [Muxer.cpp:229-290](file://FlowRecClient/recording/Muxer.cpp#L229-L290)
- [Muxer.cpp:292-317](file://FlowRecClient/recording/Muxer.cpp#L292-L317)
- [Muxer.cpp:321-364](file://FlowRecClient/recording/Muxer.cpp#L321-L364)
- [Muxer.cpp:366-420](file://FlowRecClient/recording/Muxer.cpp#L366-L420)
- [Muxer.cpp:434-562](file://FlowRecClient/recording/Muxer.cpp#L434-L562)

### 录制控制器 Recorder
- 初始化：安装FFmpeg日志回调，打开各输入设备，构建Muxer选项，启动音频/摄像头线程。
- 多线程模型：视频线程读取屏幕/相机数据；音频线程读取DShow麦克风与WASAPI系统音频；相机线程在PiP模式下缓存相机帧。
- 生命周期：录制结束后通知线程退出，调用Muxer::flushAndClose，顺序释放资源。

```mermaid
sequenceDiagram
participant REC as "Recorder"
participant SCR as "ScreenCapture"
participant CAM as "CameraCapture"
participant MIC as "AudioCapture"
participant WAS as "WasapiCapture"
participant MUX as "Muxer"
REC->>REC : "installFFmpegLogCallback()"
REC->>SCR : "open(spec)"
REC->>CAM : "open(device,fps)"
REC->>MIC : "open(device)"
REC->>WAS : "open()"
REC->>MUX : "open(options)"
par "视频线程"
loop "直到停止"
SCR-->>REC : "av_read_frame()→writeVideoPacket"
end
and "相机线程(PiP)"
loop "直到停止"
CAM-->>REC : "av_read_frame()→writeCameraPacket"
end
and "麦克风线程"
loop "直到停止"
MIC-->>REC : "av_read_frame()→writeAudioPacket"
end
and "系统音频线程"
loop "直到停止"
WAS-->>REC : "readFrame()→writeAudioFrame"
end
end
REC->>MUX : "flushAndClose()"
```

**图表来源**
- [Recorder.cpp:37-266](file://FlowRecClient/recording/Recorder.cpp#L37-L266)
- [Recorder.cpp:268-457](file://FlowRecClient/recording/Recorder.cpp#L268-L457)

**章节来源**
- [Recorder.h:73-125](file://FlowRecClient/recording/Recorder.h#L73-L125)
- [Recorder.cpp:19-266](file://FlowRecClient/recording/Recorder.cpp#L19-L266)
- [Recorder.cpp:268-457](file://FlowRecClient/recording/Recorder.cpp#L268-L457)

### 输入采集组件
- ScreenCapture：基于gdigrab封装，支持桌面/区域/窗口三种捕获模式，返回视频流索引、尺寸、像素格式与时间基。
- CameraCapture：基于dshow封装，枚举摄像头设备，返回视频流索引、尺寸、像素格式、时间基与实际编解码器ID。
- AudioCapture：基于dshow封装，枚举音频输入设备，返回采样率、声道布局、采样格式、流索引与时间基。
- WasapiCapture：基于Windows WASAPI loopback，无需“立体声混音”，直接捕获系统音频，返回PCM帧并维护样本计数用于PTS生成。

**章节来源**
- [ScreenCapture.h:31-67](file://FlowRecClient/recording/ScreenCapture.h#L31-L67)
- [ScreenCapture.cpp:23-101](file://FlowRecClient/recording/ScreenCapture.cpp#L23-L101)
- [CameraCapture.h:14-53](file://FlowRecClient/recording/CameraCapture.h#L14-L53)
- [AudioCapture.h:15-55](file://FlowRecClient/recording/AudioCapture.h#L15-L55)
- [WasapiCapture.h:18-92](file://FlowRecClient/recording/WasapiCapture.h#L18-L92)

## 依赖关系分析
- 组件耦合：
  - Recorder依赖Muxer与各采集器，负责线程调度与生命周期管理。
  - Muxer内部依赖FFmpegUtils提供的RAII与日志工具。
  - 各采集器仅依赖FFmpeg输入上下文，不直接参与编码逻辑。
- 外部依赖：
  - FFmpeg库（avformat、avcodec、avfilter、avutil、swscale、swresample、avdevice）。
  - Qt框架（QThread、QMutex、QString等）。
- 潜在循环依赖：无直接循环，通过接口与指针传递避免。

```mermaid
graph LR
REC["Recorder"] --> SCR["ScreenCapture"]
REC --> CAM["CameraCapture"]
REC --> MIC["AudioCapture"]
REC --> WAS["WasapiCapture"]
REC --> MUX["Muxer"]
MUX --> FFMU["FFmpegUtils"]
SCR --> FFMU
CAM --> FFMU
MIC --> FFMU
WAS --> FFMU
```

**图表来源**
- [Recorder.h:11-14](file://FlowRecClient/recording/Recorder.h#L11-L14)
- [Muxer.h:9-23](file://FlowRecClient/recording/Muxer.h#L9-L23)
- [FFmpegUtils.h:3-14](file://FlowRecClient/recording/FFmpegUtils.h#L3-L14)

**章节来源**
- [Recorder.h:11-14](file://FlowRecClient/recording/Recorder.h#L11-L14)
- [Muxer.h:9-23](file://FlowRecClient/recording/Muxer.h#L9-L23)
- [FFmpegUtils.h:3-14](file://FlowRecClient/recording/FFmpegUtils.h#L3-L14)

## 性能考虑
- 编码器选择与自适应：
  - 优先尝试h264_nvenc/h264_qsv/h264_amf，失败回退libx264。
  - libx264根据像素吞吐量动态选择预设（veryfast/superfast/ultrafast），兼顾CPU占用与延迟。
- 缩放与格式转换：
  - 使用sws_scale进行RGB/BGRA到YUV420P的高效转换，目标尺寸按偶数对齐。
- 并发与锁粒度：
  - 视频/音频编码并行执行，仅在容器写入阶段持有互斥锁，减少阻塞。
  - 音频滤镜图与AAC编码共享，使用单独互斥锁串行化写入。
- 时间基与PTS：
  - 屏幕/摄像头/音频分别归一到零点时间基，暂停时累计偏移，保证输出连续性。
- 内存与资源：
  - 所有FFmpeg对象均通过RAII删除器管理，异常路径自动释放，避免泄漏。

**章节来源**
- [Muxer.cpp:29-73](file://FlowRecClient/recording/Muxer.cpp#L29-L73)
- [Muxer.cpp:229-290](file://FlowRecClient/recording/Muxer.cpp#L229-L290)
- [Muxer.cpp:292-317](file://FlowRecClient/recording/Muxer.cpp#L292-L317)
- [Muxer.cpp:853-864](file://FlowRecClient/recording/Muxer.cpp#L853-L864)
- [Muxer.cpp:1035-1047](file://FlowRecClient/recording/Muxer.cpp#L1035-L1047)
- [FFmpegUtils.cpp:66-123](file://FlowRecClient/recording/FFmpegUtils.cpp#L66-L123)

## 故障排除指南
- 常见错误来源与处理：
  - 设备打开失败：检查设备名称/权限，确认驱动可用；日志中包含ffErr返回的详细原因。
  - 容器头写入失败：检查输出路径可写、容器格式支持。
  - 编码器打开失败：确认硬件编码器驱动安装，必要时回退到软件编码器。
  - 解码/编码接收失败：检查输入数据完整性与时间基一致性，必要时调整滤镜参数。
- 日志与诊断：
  - 通过installFFmpegLogCallback将FFmpeg日志桥接到Qt日志系统，便于定位问题。
  - 首帧信息打印（音频/视频）有助于确认时间基与格式匹配情况。
- 资源泄漏防护：
  - 所有上下文均通过RAII删除器管理，确保异常路径释放；关闭流程中显式重置所有指针并释放滤镜图与缩放器。

**章节来源**
- [FFmpegUtils.cpp:12-62](file://FlowRecClient/recording/FFmpegUtils.cpp#L12-L62)
- [Muxer.cpp:144-149](file://FlowRecClient/recording/Muxer.cpp#L144-L149)
- [Muxer.cpp:272-276](file://FlowRecClient/recording/Muxer.cpp#L272-L276)
- [Muxer.cpp:837-840](file://FlowRecClient/recording/Muxer.cpp#L837-L840)
- [Muxer.cpp:1052-1103](file://FlowRecClient/recording/Muxer.cpp#L1052-L1103)

## 结论
该FFmpeg集成方案通过清晰的分层设计与完善的RAII资源管理，实现了稳定高效的屏幕/摄像头/音频录制能力。Muxer作为核心枢纽，统一了多路输入的解码、转换与编码流程，并提供了灵活的时间基归一与暂停补偿机制。配合Recorder的多线程调度与FFmpegUtils的日志/错误工具，系统在易用性、可维护性与性能之间取得了良好平衡。建议在生产环境中持续关注硬件编码器兼容性与系统日志监控，以进一步提升稳定性与可观测性。