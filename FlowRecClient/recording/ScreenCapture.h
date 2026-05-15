#pragma once

#include <QString>
#include <memory>

#include "FFmpegUtils.h"

extern "C" {
#include <libavformat/avformat.h>
#include <libavutil/frame.h>
#include <libavutil/pixfmt.h>
}

// What the screen input should capture. Kept local to the capture module so
// callers outside the capture pipeline don't need to depend on Recorder.h.
enum class ScreenCaptureMode { Desktop = 0, Region = 1, Window = 2 };
enum class ScreenCaptureBackend { Gdi = 0, Dxgi = 1 };

class DxgiCapture;

struct ScreenCaptureSpec
{
    ScreenCaptureMode mode = ScreenCaptureMode::Desktop;
    ScreenCaptureBackend backend = ScreenCaptureBackend::Gdi;
    int framerate = 30;

    // Region mode (virtual desktop coordinates, pixels).
    int regionX = 0;
    int regionY = 0;
    int regionW = 0;
    int regionH = 0;

    // Window mode target title. The capture module resolves it to the current
    // desktop rectangle and captures that rectangle from the composed desktop.
    QString windowTitle;
};

// Wraps screen capture. GDI mode uses FFmpeg gdigrab; DXGI mode uses Windows
// Desktop Duplication and returns raw BGRA frames.
// Source size and pixel format are whatever the OS / target window reports;
// scaling to the user-selected output size is the Muxer's responsibility.
class ScreenCapture
{
public:
    ScreenCapture();
    ~ScreenCapture();

    // Spec-based variant. gdigrab paces av_read_frame to roughly spec.framerate
    // by blocking.
    bool open(const ScreenCaptureSpec &spec);
    // Backwards-compatible overload: desktop capture at the given framerate.
    bool open(int framerate);
    void close();

    AVFormatContext *ctx() const { return m_fmt.get(); }
    bool isRawFrameBackend() const { return m_backend == ScreenCaptureBackend::Dxgi; }
    int readRawFrame(AVFrame *frame);

    int sourceWidth()  const { return m_w; }
    int sourceHeight() const { return m_h; }
    AVPixelFormat sourcePixelFormat() const { return m_pix; }
    int videoStreamIndex() const { return m_streamIndex; }
    AVRational sourceTimeBase() const { return m_timeBase; }

    QString lastError() const { return m_err; }

private:
    AVFormatInputPtr m_fmt;
    std::unique_ptr<DxgiCapture> m_dxgi;
    ScreenCaptureBackend m_backend = ScreenCaptureBackend::Gdi;
    int m_w = 0;
    int m_h = 0;
    AVPixelFormat m_pix = AV_PIX_FMT_BGRA;
    int m_streamIndex = -1;
    AVRational m_timeBase { 0, 1 };
    QString m_err;
};
