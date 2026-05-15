#include "FFmpegUtils.h"

#include <QDebug>
#include <QMutex>
#include <cstdarg>
#include <cstdio>

extern "C" {
#include <libavutil/log.h>
}

QString ffErr(int code)
{
    char buf[AV_ERROR_MAX_STRING_SIZE] = {0};
    av_strerror(code, buf, sizeof(buf));
    return QString::fromLocal8Bit(buf);
}

// ── Log bridge ──────────────────────────────────────────────────────────────
namespace {

void ffmpegLogCallback(void *avcl, int level, const char *fmt, va_list vl)
{
    // Filter out very chatty TRACE/DEBUG noise; keep INFO and worse.
    if (level > AV_LOG_INFO) {
        return;
    }

    char line[1024];
    int prefix = 1;
    av_log_format_line(avcl, level, fmt, vl, line, sizeof(line), &prefix);

    // Strip a trailing newline so Qt's logging adds its own cleanly.
    size_t n = qstrlen(line);
    while (n > 0 && (line[n - 1] == '\n' || line[n - 1] == '\r')) {
        line[--n] = '\0';
    }

    if (level <= AV_LOG_ERROR) {
        qWarning("[ffmpeg] %s", line);
    } else if (level <= AV_LOG_WARNING) {
        qInfo("[ffmpeg] %s", line);
    } else {
        qDebug("[ffmpeg] %s", line);
    }
}

QMutex s_installMutex;
bool s_installed = false;

}  // namespace

void installFFmpegLogCallback()
{
    QMutexLocker lock(&s_installMutex);
    if (s_installed) {
        return;
    }
    av_log_set_level(AV_LOG_INFO);
    av_log_set_callback(ffmpegLogCallback);
    s_installed = true;
}

// ── RAII deleters ───────────────────────────────────────────────────────────

void AVFormatInputDeleter::operator()(AVFormatContext *c) const
{
    if (c) {
        avformat_close_input(&c);
    }
}

void AVFormatOutputDeleter::operator()(AVFormatContext *c) const
{
    if (!c) return;
    if (c->pb && !(c->oformat->flags & AVFMT_NOFILE)) {
        avio_closep(&c->pb);
    }
    avformat_free_context(c);
}

void AVCodecCtxDeleter::operator()(AVCodecContext *c) const
{
    if (c) {
        avcodec_free_context(&c);
    }
}

void SwsCtxDeleter::operator()(SwsContext *c) const
{
    if (c) {
        sws_freeContext(c);
    }
}

void SwrCtxDeleter::operator()(SwrContext *c) const
{
    if (c) {
        swr_free(&c);
    }
}

void AVFrameDeleter::operator()(AVFrame *f) const
{
    if (f) {
        av_frame_free(&f);
    }
}

void AVPacketDeleter::operator()(AVPacket *p) const
{
    if (p) {
        av_packet_free(&p);
    }
}

void AVAudioFifoDeleter::operator()(AVAudioFifo *f) const
{
    if (f) {
        av_audio_fifo_free(f);
    }
}
