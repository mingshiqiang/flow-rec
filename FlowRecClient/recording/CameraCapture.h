#pragma once

#include <QString>
#include <QStringList>

#include "FFmpegUtils.h"

extern "C" {
#include <libavformat/avformat.h>
#include <libavcodec/avcodec.h>
#include <libavutil/pixfmt.h>
}

// Wraps an FFmpeg dshow video input that captures a single camera device on
// Windows.  Mirrors the ScreenCapture API so the Recorder / Muxer can treat
// both sources uniformly.
class CameraCapture
{
public:
    CameraCapture() = default;
    ~CameraCapture();

    // Enumerate all DirectShow video input devices (camera names as FFmpeg
    // sees them).  Blocks for a few hundred ms; call off the UI thread.
    static QStringList listVideoDevices();

    // Open the named camera device via dshow.  `framerate` is a hint; the
    // driver may clamp to the closest supported value.
    bool open(const QString &deviceName, int framerate = 30);
    void close();

    AVFormatContext *ctx() const { return m_fmt.get(); }

    int sourceWidth()  const { return m_w; }
    int sourceHeight() const { return m_h; }
    AVPixelFormat sourcePixelFormat() const { return m_pix; }
    int videoStreamIndex() const { return m_streamIndex; }
    AVRational sourceTimeBase() const { return m_timeBase; }
    AVCodecID codecId() const { return m_codecId; }

    QString lastError() const { return m_err; }

private:
    AVFormatInputPtr m_fmt;
    int m_w = 0;
    int m_h = 0;
    AVPixelFormat m_pix = AV_PIX_FMT_YUV420P;
    int m_streamIndex = -1;
    AVRational m_timeBase { 0, 1 };
    AVCodecID m_codecId = AV_CODEC_ID_NONE;
    QString m_err;
};
