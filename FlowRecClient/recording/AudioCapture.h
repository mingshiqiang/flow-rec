#pragma once

#include <QString>
#include <QStringList>

#include "FFmpegUtils.h"

extern "C" {
#include <libavformat/avformat.h>
#include <libavcodec/avcodec.h>
#include <libavutil/samplefmt.h>
#include <libavutil/channel_layout.h>
}

// Wraps a DirectShow audio input. Each instance captures one device; a
// recording that mixes system-audio + microphone instantiates two of these
// and feeds both into the Muxer's amix filter.
class AudioCapture
{
public:
    AudioCapture() = default;
    ~AudioCapture();

    // Enumerate all DirectShow audio input devices (names as FFmpeg sees them).
    // Suitable for populating a microphone picker in the settings dialog.
    // Blocks for a few hundred ms; call off the UI thread.
    static QStringList listInputDevices();

    bool open(const QString &deviceName);
    void close();

    AVFormatContext *ctx() const { return m_fmt.get(); }

    int sampleRate() const { return m_sampleRate; }
    int channels()   const { return m_channels; }
    AVSampleFormat sampleFormat() const { return m_sampleFmt; }
    const AVChannelLayout &channelLayout() const { return m_chLayout; }
    int streamIndex() const { return m_streamIndex; }
    AVRational streamTimeBase() const { return m_timeBase; }
    AVCodecID codecId() const { return m_codecId; }

    QString lastError() const { return m_err; }

private:
    AVFormatInputPtr m_fmt;
    AVChannelLayout  m_chLayout { };
    int m_sampleRate = 0;
    int m_channels = 0;
    AVSampleFormat m_sampleFmt = AV_SAMPLE_FMT_NONE;
    int m_streamIndex = -1;
    AVRational m_timeBase { 0, 1 };
    AVCodecID m_codecId = AV_CODEC_ID_NONE;
    QString m_err;
};
