#include "CameraCapture.h"

#include <QDebug>
#include <QMutex>
#include <QMutexLocker>
#include <QStringList>

#include <cstdarg>
#include <cstdio>

extern "C" {
#include <libavdevice/avdevice.h>
#include <libavformat/avformat.h>
#include <libavutil/dict.h>
#include <libavutil/log.h>
#include <libavutil/opt.h>
}

CameraCapture::~CameraCapture()
{
    close();
}

// ── Device enumeration ──────────────────────────────────────────────────────
//
// Reuses the same av_log-scraping technique as AudioCapture::listInputDevices,
// but filters for lines tagged as video devices.

namespace {

struct VideoProbeState {
    QMutex mutex;
    QStringList videoNames;
    QByteArray pending;
};

VideoProbeState *g_videoProbeState = nullptr;

void processVideoLine(const QString &rawLine)
{
    if (!g_videoProbeState) return;

    const QString s = rawLine.trimmed();
    if (s.isEmpty()) return;
    if (s.contains(QStringLiteral("Alternative name"))) return;

    // Old-format section tracking.
    static bool s_inVideoSection = false;
    if (s.contains(QStringLiteral("DirectShow video devices"), Qt::CaseInsensitive)) {
        s_inVideoSection = true;
        return;
    }
    if (s.contains(QStringLiteral("DirectShow audio devices"), Qt::CaseInsensitive)) {
        s_inVideoSection = false;
        return;
    }

    // New format (FFmpeg 8.x): line ends with (video) or (audio).
    const bool isVideoLine = s.endsWith(QStringLiteral("(video)"));
    const bool isAudioLine = s.endsWith(QStringLiteral("(audio)"));

    const bool treatAsVideo = isVideoLine
        || (!isAudioLine && s_inVideoSection && s.contains(QLatin1Char('"')));

    if (!treatAsVideo) return;

    const int first = s.indexOf(QLatin1Char('"'));
    if (first < 0) return;
    const int last = s.indexOf(QLatin1Char('"'), first + 1);
    if (last <= first) return;

    const QString name = s.mid(first + 1, last - first - 1);
    if (name.isEmpty()) return;

    QMutexLocker lock(&g_videoProbeState->mutex);
    if (!g_videoProbeState->videoNames.contains(name)) {
        g_videoProbeState->videoNames.append(name);
    }
}

void videoProbeLogCallback(void *avcl, int level, const char *fmt, va_list vl)
{
    Q_UNUSED(avcl)
    if (!g_videoProbeState) return;
    if (level > AV_LOG_VERBOSE) return;

    char buf[2048];
    int n = vsnprintf(buf, sizeof(buf), fmt, vl);
    if (n <= 0) return;
    if (n >= static_cast<int>(sizeof(buf))) n = sizeof(buf) - 1;

    QByteArray chunk(buf, n);
    g_videoProbeState->pending.append(chunk);

    int nl;
    while ((nl = g_videoProbeState->pending.indexOf('\n')) != -1) {
        const QByteArray lineBytes = g_videoProbeState->pending.left(nl);
        g_videoProbeState->pending.remove(0, nl + 1);
        processVideoLine(QString::fromUtf8(lineBytes));
    }
}

}  // namespace

QStringList CameraCapture::listVideoDevices()
{
    avdevice_register_all();
    const AVInputFormat *ifmt = av_find_input_format("dshow");
    if (!ifmt) {
        qWarning() << "[CameraCapture] dshow input format not available";
        return {};
    }

    static QMutex s_probeMutex;
    QMutexLocker bigLock(&s_probeMutex);

    VideoProbeState state;
    g_videoProbeState = &state;
    const int oldLevel = av_log_get_level();
    av_log_set_level(AV_LOG_VERBOSE);
    av_log_set_callback(videoProbeLogCallback);

    AVDictionary *opts = nullptr;
    av_dict_set(&opts, "list_devices", "true", 0);

    AVFormatContext *ctx = nullptr;
    int ret = avformat_open_input(&ctx, "dummy", ifmt, &opts);
    Q_UNUSED(ret)
    av_dict_free(&opts);
    if (ctx) {
        avformat_close_input(&ctx);
    }

    if (!state.pending.isEmpty()) {
        processVideoLine(QString::fromUtf8(state.pending));
        state.pending.clear();
    }

    av_log_set_callback(av_log_default_callback);
    av_log_set_level(oldLevel);
    g_videoProbeState = nullptr;

    qInfo() << "[CameraCapture] found" << state.videoNames.size()
            << "video input devices:" << state.videoNames;
    return state.videoNames;
}

// ── Open / Close ─────────────────────────────────────────────────────────────

bool CameraCapture::open(const QString &deviceName, int framerate)
{
    if (deviceName.isEmpty()) {
        m_err = QStringLiteral("Empty camera device name");
        return false;
    }

    avdevice_register_all();
    const AVInputFormat *ifmt = av_find_input_format("dshow");
    if (!ifmt) {
        m_err = QStringLiteral("dshow input format not available");
        return false;
    }

    const QByteArray url = (QStringLiteral("video=") + deviceName).toUtf8();

    AVDictionary *opts = nullptr;
    av_dict_set_int(&opts, "framerate", framerate, 0);
    av_dict_set(&opts, "rtbufsize", "100M", 0);

    AVFormatContext *raw = nullptr;
    int ret = avformat_open_input(&raw, url.constData(), ifmt, &opts);
    av_dict_free(&opts);
    if (ret < 0) {
        m_err = ffErr(ret);
        return false;
    }
    m_fmt.reset(raw);

    ret = avformat_find_stream_info(m_fmt.get(), nullptr);
    if (ret < 0) {
        m_err = ffErr(ret);
        close();
        return false;
    }

    for (unsigned i = 0; i < m_fmt->nb_streams; ++i) {
        AVCodecParameters *par = m_fmt->streams[i]->codecpar;
        if (par->codec_type == AVMEDIA_TYPE_VIDEO) {
            m_streamIndex = static_cast<int>(i);
            m_w = par->width;
            m_h = par->height;
            m_pix = static_cast<AVPixelFormat>(par->format);
            m_timeBase = m_fmt->streams[i]->time_base;
            m_codecId = par->codec_id;
            break;
        }
    }

    if (m_streamIndex < 0) {
        m_err = QStringLiteral("No video stream found from dshow camera input");
        close();
        return false;
    }

    qInfo().noquote() << QStringLiteral("[CameraCapture] opened \"%1\": %2x%3 pix=%4 tb=%5/%6 codec=%7")
                             .arg(deviceName)
                             .arg(m_w).arg(m_h)
                             .arg(static_cast<int>(m_pix))
                             .arg(m_timeBase.num).arg(m_timeBase.den)
                             .arg(avcodec_get_name(m_codecId));
    return true;
}

void CameraCapture::close()
{
    m_fmt.reset();
    m_streamIndex = -1;
    m_w = 0;
    m_h = 0;
    m_pix = AV_PIX_FMT_YUV420P;
    m_timeBase = {0, 1};
    m_codecId = AV_CODEC_ID_NONE;
}
