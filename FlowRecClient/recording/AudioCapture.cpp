#include "AudioCapture.h"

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

AudioCapture::~AudioCapture()
{
    close();
}

// ── Device enumeration ──────────────────────────────────────────────────────
//
// FFmpeg's dshow demuxer does not support avdevice_list_input_sources(), so we
// fall back to the old-school technique: invoke avformat_open_input with the
// private option "list_devices=true" which makes dshow print all devices to
// av_log, then capture that log via a temporary callback.

namespace {

struct DeviceProbeState {
    QMutex mutex;
    QStringList audioNames;
    // Line buffer since a single log message can arrive via multiple
    // callback invocations without a trailing newline in some builds.
    QByteArray pending;
};

DeviceProbeState *g_probeState = nullptr;

// Attempt to recognize a device line in every format FFmpeg has shipped:
//
// FFmpeg 8.x (new):
//   [in#0 @ 0x...] "HP Wide Vision HD Camera" (video)
//   [in#0 @ 0x...] "麦克风 (Realtek Audio)" (audio)
//   [in#0 @ 0x...]   Alternative name "@device_..."
//
// FFmpeg 4.x/5.x/6.x/7.x (old):
//   [dshow @ 0x...] DirectShow video devices (some may be ...)
//   [dshow @ 0x...]  "HP Wide Vision HD Camera"
//   [dshow @ 0x...]     Alternative name ...
//   [dshow @ 0x...] DirectShow audio devices
//   [dshow @ 0x...]  "Stereo Mix (Realtek)"
//   [dshow @ 0x...]     Alternative name ...
void processLine(const QString &rawLine)
{
    if (!g_probeState) return;

    const QString s = rawLine.trimmed();
    if (s.isEmpty()) return;

    // Ignore the "Alternative name ..." sub-lines; they're just the device
    // path and we never select them. Also skip unrelated log spam.
    if (s.contains(QStringLiteral("Alternative name"))) return;

    // Section header toggle (old format).
    // Persist across callback calls via a file-scope bool.
    static bool s_inAudioSection = false;
    if (s.contains(QStringLiteral("DirectShow audio devices"), Qt::CaseInsensitive)) {
        s_inAudioSection = true;
        return;
    }
    if (s.contains(QStringLiteral("DirectShow video devices"), Qt::CaseInsensitive)) {
        s_inAudioSection = false;
        return;
    }

    // Detect the new format directly by the (audio)/(video) suffix.
    const bool isAudioLine = s.endsWith(QStringLiteral("(audio)"));
    const bool isVideoLine = s.endsWith(QStringLiteral("(video)"));

    const bool treatAsAudio = isAudioLine
        || (!isVideoLine && s_inAudioSection && s.contains(QLatin1Char('"')));

    if (!treatAsAudio) return;

    const int first = s.indexOf(QLatin1Char('"'));
    if (first < 0) return;
    const int last = s.indexOf(QLatin1Char('"'), first + 1);
    if (last <= first) return;

    const QString name = s.mid(first + 1, last - first - 1);
    if (name.isEmpty()) return;

    QMutexLocker lock(&g_probeState->mutex);
    if (!g_probeState->audioNames.contains(name)) {
        g_probeState->audioNames.append(name);
    }
}

void deviceProbeLogCallback(void *avcl, int level, const char *fmt, va_list vl)
{
    Q_UNUSED(avcl)
    if (!g_probeState) return;
    if (level > AV_LOG_VERBOSE) return;       // accept INFO + VERBOSE

    // Format the message ourselves; av_log_format_line's behaviour around the
    // `prefix` argument changed across FFmpeg versions and cost us a day.
    char buf[2048];
    int n = vsnprintf(buf, sizeof(buf), fmt, vl);
    if (n <= 0) return;
    if (n >= static_cast<int>(sizeof(buf))) n = sizeof(buf) - 1;

    // Some log callers don't end their message with '\n', so buffer the chunks
    // until we see a newline and only then parse lines.
    QByteArray chunk(buf, n);
    g_probeState->pending.append(chunk);

    int nl;
    while ((nl = g_probeState->pending.indexOf('\n')) != -1) {
        const QByteArray lineBytes = g_probeState->pending.left(nl);
        g_probeState->pending.remove(0, nl + 1);
        // FFmpeg prints UTF-8 on Windows.
        processLine(QString::fromUtf8(lineBytes));
    }
}

}  // namespace

QStringList AudioCapture::listInputDevices()
{
    avdevice_register_all();
    const AVInputFormat *ifmt = av_find_input_format("dshow");
    if (!ifmt) {
        qWarning() << "[AudioCapture] dshow input format not available — "
                      "is avdevice-*.dll next to the exe?";
        return {};
    }

    // FFmpeg's global log state is process-wide; guard with a static mutex
    // to avoid clobbering other threads' output.
    static QMutex s_probeMutex;
    QMutexLocker bigLock(&s_probeMutex);

    DeviceProbeState state;
    g_probeState = &state;
    const int oldLevel = av_log_get_level();
    av_log_set_level(AV_LOG_VERBOSE);
    av_log_set_callback(deviceProbeLogCallback);

    AVDictionary *opts = nullptr;
    av_dict_set(&opts, "list_devices", "true", 0);

    AVFormatContext *ctx = nullptr;
    // Intentionally fails — we only want the "list_devices" side effect.
    int ret = avformat_open_input(&ctx, "dummy", ifmt, &opts);
    Q_UNUSED(ret)
    av_dict_free(&opts);
    if (ctx) {
        avformat_close_input(&ctx);
    }

    // Flush any leftover buffered bytes (last line may lack trailing '\n').
    if (!state.pending.isEmpty()) {
        processLine(QString::fromUtf8(state.pending));
        state.pending.clear();
    }

    av_log_set_callback(av_log_default_callback);
    av_log_set_level(oldLevel);
    g_probeState = nullptr;

    qInfo() << "[AudioCapture] found" << state.audioNames.size()
            << "audio input devices:" << state.audioNames;
    return state.audioNames;
}

bool AudioCapture::open(const QString &deviceName)
{
    if (deviceName.isEmpty()) {
        m_err = QStringLiteral("Empty audio device name");
        return false;
    }

    avdevice_register_all();
    const AVInputFormat *ifmt = av_find_input_format("dshow");
    if (!ifmt) {
        m_err = QStringLiteral("dshow input format not available");
        return false;
    }

    const QByteArray url = (QStringLiteral("audio=") + deviceName).toUtf8();

    AVDictionary *opts = nullptr;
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

    // Blocking mode: the audio thread calls av_read_frame and simply waits
    // until dshow delivers the next packet. Non-blocking mode was needed only
    // when the video loop polled audio between frames.

    for (unsigned i = 0; i < m_fmt->nb_streams; ++i) {
        AVCodecParameters *par = m_fmt->streams[i]->codecpar;
        if (par->codec_type == AVMEDIA_TYPE_AUDIO) {
            m_streamIndex = static_cast<int>(i);
            m_sampleRate  = par->sample_rate;
            m_sampleFmt   = static_cast<AVSampleFormat>(par->format);
            av_channel_layout_copy(&m_chLayout, &par->ch_layout);
            m_channels    = m_chLayout.nb_channels;
            m_timeBase    = m_fmt->streams[i]->time_base;
            m_codecId     = par->codec_id;
            break;
        }
    }

    if (m_streamIndex < 0) {
        m_err = QStringLiteral("No audio stream found from dshow input");
        close();
        return false;
    }

    return true;
}

void AudioCapture::close()
{
    m_fmt.reset();
    av_channel_layout_uninit(&m_chLayout);
    m_streamIndex = -1;
    m_sampleRate = 0;
    m_channels = 0;
    m_sampleFmt = AV_SAMPLE_FMT_NONE;
    m_timeBase = {0, 1};
    m_codecId = AV_CODEC_ID_NONE;
}
