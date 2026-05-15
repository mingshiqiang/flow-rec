#pragma once

#include <QString>
#include <memory>

extern "C" {
#include <libavutil/error.h>
#include <libavformat/avformat.h>
#include <libavcodec/avcodec.h>
#include <libswscale/swscale.h>
#include <libswresample/swresample.h>
#include <libavutil/audio_fifo.h>
#include <libavutil/frame.h>
}

// Convert an FFmpeg error code into a human-readable QString.
QString ffErr(int code);

// Install an av_log callback that forwards FFmpeg messages to qDebug/qWarning.
// Safe to call multiple times; only the first call has effect.
void installFFmpegLogCallback();

// ── RAII deleters ────────────────────────────────────────────────────────────
//
// Each pointer alias wraps one of the "resource" types FFmpeg uses. They make
// error paths in the Open() / Close() functions trivial: on scope exit the
// deleter runs and no manual cleanup is needed.

struct AVFormatInputDeleter {
    void operator()(AVFormatContext *c) const;
};
using AVFormatInputPtr = std::unique_ptr<AVFormatContext, AVFormatInputDeleter>;

struct AVFormatOutputDeleter {
    void operator()(AVFormatContext *c) const;
};
using AVFormatOutputPtr = std::unique_ptr<AVFormatContext, AVFormatOutputDeleter>;

struct AVCodecCtxDeleter {
    void operator()(AVCodecContext *c) const;
};
using AVCodecCtxPtr = std::unique_ptr<AVCodecContext, AVCodecCtxDeleter>;

struct SwsCtxDeleter {
    void operator()(SwsContext *c) const;
};
using SwsCtxPtr = std::unique_ptr<SwsContext, SwsCtxDeleter>;

struct SwrCtxDeleter {
    void operator()(SwrContext *c) const;
};
using SwrCtxPtr = std::unique_ptr<SwrContext, SwrCtxDeleter>;

struct AVFrameDeleter {
    void operator()(AVFrame *f) const;
};
using AVFramePtr = std::unique_ptr<AVFrame, AVFrameDeleter>;

struct AVPacketDeleter {
    void operator()(AVPacket *p) const;
};
using AVPacketPtr = std::unique_ptr<AVPacket, AVPacketDeleter>;

struct AVAudioFifoDeleter {
    void operator()(AVAudioFifo *f) const;
};
using AVAudioFifoPtr = std::unique_ptr<AVAudioFifo, AVAudioFifoDeleter>;
