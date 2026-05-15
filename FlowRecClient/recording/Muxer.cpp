#include "Muxer.h"

#include <QByteArray>
#include <QDebug>
#include <QDir>
#include <QFileInfo>
#include <QMutexLocker>

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavfilter/avfilter.h>
#include <libavfilter/buffersink.h>
#include <libavfilter/buffersrc.h>
#include <libavformat/avformat.h>
#include <libavutil/channel_layout.h>
#include <libavutil/frame.h>
#include <libavutil/imgutils.h>
#include <libavutil/mathematics.h>
#include <libavutil/opt.h>
#include <libavutil/samplefmt.h>
#include <libavutil/time.h>
#include <libswscale/swscale.h>
}

namespace {

inline int evenDown(int v) { return v & ~1; }

// Pick libx264 preset based on pixel throughput. On modest CPUs a 4K @ 120fps
// stream with preset=veryfast will starve the reader; drop to ultrafast.
const char *choosePreset(int w, int h, int fps)
{
    const qint64 pixelsPerSec = qint64(w) * h * fps;
    // Thresholds derived from typical mid-range desktops; tune as needed.
    // 1080p30 ≈ 62M px/s; 1080p60 ≈ 124M; 1440p60 ≈ 221M; 2160p60 ≈ 498M;
    // 2160p120 ≈ 996M.
    if (pixelsPerSec > 500'000'000LL) return "ultrafast";
    if (pixelsPerSec > 200'000'000LL) return "superfast";
    return "veryfast";
}

// Try hardware encoders in order of preference; fall back to libx264 if none
// can be opened on this machine.  A codec may be present in the FFmpeg build
// (avcodec_find_encoder_by_name succeeds) but fail avcodec_open2 when the
// corresponding GPU/driver is missing, so we actually attempt to open each
// candidate and keep the first one that works.
const AVCodec *findWorkingVideoEncoder()
{
    for (const char *name : {"h264_nvenc", "h264_qsv", "h264_amf"}) {
        const AVCodec *c = avcodec_find_encoder_by_name(name);
        if (!c) continue;

        // Quick open test with minimal parameters.
        AVCodecContext *testCtx = avcodec_alloc_context3(c);
        if (!testCtx) continue;

        testCtx->pix_fmt   = AV_PIX_FMT_YUV420P;
        testCtx->width     = 64;
        testCtx->height    = 64;
        testCtx->time_base = AVRational{1, 30};

        AVDictionary *opts = nullptr;
        int ret = avcodec_open2(testCtx, c, &opts);
        av_dict_free(&opts);

        if (ret >= 0) {
            avcodec_free_context(&testCtx);
            return c;
        }
        avcodec_free_context(&testCtx);
    }
    return avcodec_find_encoder_by_name("libx264");
}

}  // namespace

Muxer::~Muxer()
{
    flushAndClose();
}

bool Muxer::open(const Options &opts)
{
    m_opts = opts;
    m_opts.targetW = evenDown(opts.targetW);
    m_opts.targetH = evenDown(opts.targetH);
    m_hasAudio = !opts.audioInputs.isEmpty();

    // Make sure the parent directory exists.
    QFileInfo info(opts.outputPath);
    QDir().mkpath(info.absolutePath());

    const QByteArray fmtName = opts.containerFormat.toLatin1();
    AVFormatContext *raw = nullptr;
    int ret = avformat_alloc_output_context2(&raw,
                                             nullptr,
                                             fmtName.constData(),
                                             opts.outputPath.toUtf8().constData());
    if (ret < 0 || !raw) {
        m_err = QStringLiteral("alloc output context failed: %1").arg(ffErr(ret));
        return false;
    }
    m_out.reset(raw);

    // Video decoder: use screen (BMP) decoder for gdigrab packets, skip it
    // for DXGI raw BGRA frames, or use the camera decoder for CameraOnly.
    if (opts.videoSourceMode == 1) {
        // CameraOnly — decode camera frames instead of screen
        if (!openCameraDecoder()) return false;
    } else if (opts.rawVideoInput) {
        m_vDec.reset();
    } else {
        if (!openVideoDecoder()) return false;
    }
    if (!openVideoEncoder()) return false;
    if (!openVideoScaler()) return false;

    // Camera scaler for PiP overlay or CameraOnly source.
    if (opts.videoSourceMode == 2) {
        if (!openCameraDecoder()) return false;
        if (!openCameraScaler()) return false;
    }

    if (m_hasAudio) {
        for (int i = 0; i < opts.audioInputs.size(); ++i) {
            AudioInputState st;
            st.desc = opts.audioInputs[i];   // uses AudioInputDesc's copy ctor
            m_audioInputs.push_back(std::move(st));
            if (m_audioInputs.back().desc.needsDecoder) {
                if (!openAudioDecoder(i, m_audioInputs.back().desc)) return false;
            }
        }
        if (!openAudioEncoder()) return false;
        if (!buildAudioFilterGraph()) return false;
    }

    // Open output file.
    if (!(m_out->oformat->flags & AVFMT_NOFILE)) {
        ret = avio_open(&m_out->pb, opts.outputPath.toUtf8().constData(), AVIO_FLAG_WRITE);
        if (ret < 0) {
            m_err = QStringLiteral("avio_open failed: %1").arg(ffErr(ret));
            return false;
        }
    }

    ret = avformat_write_header(m_out.get(), nullptr);
    if (ret < 0) {
        m_err = QStringLiteral("write_header failed: %1").arg(ffErr(ret));
        return false;
    }
    m_headerWritten = true;

    qInfo().noquote() << QStringLiteral("[Muxer] header written. hasAudio=%1 audioInputs=%2 vStream=%3 aStream=%4")
                             .arg(m_hasAudio)
                             .arg(m_audioInputs.size())
                             .arg(m_vStream ? m_vStream->index : -1)
                             .arg(m_aStream ? m_aStream->index : -1);

    // Preallocate reusable YUV frame.
    AVFrame *yuv = av_frame_alloc();
    yuv->format = AV_PIX_FMT_YUV420P;
    yuv->width  = m_opts.targetW;
    yuv->height = m_opts.targetH;
    ret = av_frame_get_buffer(yuv, 32);
    if (ret < 0) {
        av_frame_free(&yuv);
        m_err = QStringLiteral("yuv frame alloc failed: %1").arg(ffErr(ret));
        return false;
    }
    m_yuvFrame.reset(yuv);
    return true;
}

// ── Pause PTS compensation ───────────────────────────────────────────────

void Muxer::setPaused(bool paused)
{
    if (paused == m_paused) return;
    if (paused) {
        // Snapshot the last-seen raw PTS values.
        m_pauseVideoSnapshot  = m_lastRawVideoPts;
        m_pauseCameraSnapshot = m_lastRawCameraPts;
        for (auto &st : m_audioInputs) {
            st.pauseSnapshot = st.lastRawPts;
        }
    } else {
        // Next arriving frame will compute the gap.
        m_pendingVideoResume  = true;
        m_pendingCameraResume = true;
        for (auto &st : m_audioInputs) {
            st.pendingResume = true;
        }
    }
    m_paused = paused;
}

void Muxer::notifyVideoPts(int64_t rawPts)
{
    if (rawPts != AV_NOPTS_VALUE)
        m_lastRawVideoPts = rawPts;
}

// ── Video ───────────────────────────────────────────────────────────────────

bool Muxer::openVideoDecoder()
{
    const AVCodec *dec = avcodec_find_decoder(AV_CODEC_ID_BMP);
    if (!dec) {
        m_err = QStringLiteral("BMP decoder not available");
        return false;
    }
    AVCodecContext *ctx = avcodec_alloc_context3(dec);
    if (!ctx) {
        m_err = QStringLiteral("video decoder alloc failed");
        return false;
    }
    m_vDec.reset(ctx);

    ctx->width = m_opts.sourceW;
    ctx->height = m_opts.sourceH;
    ctx->time_base = AVRational{1, m_opts.targetFps};

    int ret = avcodec_open2(ctx, dec, nullptr);
    if (ret < 0) {
        m_err = QStringLiteral("open video decoder failed: %1").arg(ffErr(ret));
        return false;
    }
    return true;
}

bool Muxer::openVideoEncoder()
{
    const AVCodec *enc = findWorkingVideoEncoder();
    if (!enc) {
        m_err = QStringLiteral("no H.264 encoder available");
        return false;
    }

    AVCodecContext *ctx = avcodec_alloc_context3(enc);
    if (!ctx) {
        m_err = QStringLiteral("encoder alloc failed");
        return false;
    }
    m_vEnc.reset(ctx);

    ctx->width  = m_opts.targetW;
    ctx->height = m_opts.targetH;
    ctx->pix_fmt = AV_PIX_FMT_YUV420P;
    ctx->time_base = AVRational{1, m_opts.targetFps};
    ctx->framerate = AVRational{m_opts.targetFps, 1};
    ctx->gop_size = m_opts.targetFps * 2;
    ctx->max_b_frames = 0;

    if (m_out->oformat->flags & AVFMT_GLOBALHEADER) {
        ctx->flags |= AV_CODEC_FLAG_GLOBAL_HEADER;
    }

    AVDictionary *opts = nullptr;
    const bool isX264 = QByteArray(enc->name) == "libx264";
    if (isX264) {
        // CPU-side encoding: tune preset by pixel throughput.
        av_dict_set(&opts, "preset", choosePreset(ctx->width, ctx->height, m_opts.targetFps), 0);
        av_dict_set(&opts, "crf", "23", 0);
        av_dict_set(&opts, "tune", "zerolatency", 0);
    } else {
        // Hardware encoders: use moderate bitrate aligned with resolution.
        const qint64 px = qint64(ctx->width) * ctx->height * m_opts.targetFps;
        // Roughly 0.08 bits/pixel/frame is a reasonable starting point.
        ctx->bit_rate = qBound<qint64>(2'000'000LL, px / 12, 50'000'000LL);
    }

    int ret = avcodec_open2(ctx, enc, &opts);
    av_dict_free(&opts);
    if (ret < 0) {
        m_err = QStringLiteral("open video encoder (%1) failed: %2")
                    .arg(QString::fromLatin1(enc->name)).arg(ffErr(ret));
        return false;
    }

    m_vStream = avformat_new_stream(m_out.get(), nullptr);
    if (!m_vStream) {
        m_err = QStringLiteral("new_stream (video) failed");
        return false;
    }
    m_vStream->time_base = ctx->time_base;
    ret = avcodec_parameters_from_context(m_vStream->codecpar, ctx);
    if (ret < 0) {
        m_err = QStringLiteral("params_from_context (video) failed");
        return false;
    }
    return true;
}

bool Muxer::openVideoScaler()
{
    // CameraOnly: scale from camera source; otherwise from screen source.
    int srcW, srcH;
    AVPixelFormat srcPix;
    if (m_opts.videoSourceMode == 1) {
        srcW = m_opts.cameraSourceW;
        srcH = m_opts.cameraSourceH;
        srcPix = m_opts.cameraSourcePix;
    } else {
        srcW = m_opts.sourceW;
        srcH = m_opts.sourceH;
        srcPix = m_opts.rawVideoInput ? m_opts.sourcePix : AV_PIX_FMT_BGRA;
    }
    SwsContext *sws = sws_getContext(srcW, srcH, srcPix,
                                     m_opts.targetW, m_opts.targetH, AV_PIX_FMT_YUV420P,
                                     SWS_BILINEAR, nullptr, nullptr, nullptr);
    if (!sws) {
        m_err = QStringLiteral("sws_getContext failed (%1x%2 -> %3x%4)")
                    .arg(srcW).arg(srcH)
                    .arg(m_opts.targetW).arg(m_opts.targetH);
        return false;
    }
    m_sws.reset(sws);
    return true;
}

// ── Audio ───────────────────────────────────────────────────────────────────

bool Muxer::openAudioEncoder()
{
    const AVCodec *enc = avcodec_find_encoder(AV_CODEC_ID_AAC);
    if (!enc) {
        m_err = QStringLiteral("AAC encoder not available");
        return false;
    }

    AVCodecContext *ctx = avcodec_alloc_context3(enc);
    if (!ctx) {
        m_err = QStringLiteral("audio encoder alloc failed");
        return false;
    }
    m_aEnc.reset(ctx);

    ctx->sample_rate = 48000;
    ctx->sample_fmt = AV_SAMPLE_FMT_FLTP;
    av_channel_layout_default(&ctx->ch_layout, 2);
    ctx->bit_rate = 192000;
    ctx->time_base = AVRational{1, ctx->sample_rate};

    if (m_out->oformat->flags & AVFMT_GLOBALHEADER) {
        ctx->flags |= AV_CODEC_FLAG_GLOBAL_HEADER;
    }

    int ret = avcodec_open2(ctx, enc, nullptr);
    if (ret < 0) {
        m_err = QStringLiteral("open audio encoder failed: %1").arg(ffErr(ret));
        return false;
    }

    m_aStream = avformat_new_stream(m_out.get(), nullptr);
    if (!m_aStream) {
        m_err = QStringLiteral("new_stream (audio) failed");
        return false;
    }
    m_aStream->time_base = ctx->time_base;
    ret = avcodec_parameters_from_context(m_aStream->codecpar, ctx);
    if (ret < 0) {
        m_err = QStringLiteral("params_from_context (audio) failed");
        return false;
    }
    return true;
}

bool Muxer::openAudioDecoder(int index, const AudioInputDesc &desc)
{
    // Use the actual codec reported by the dshow input stream. Hardcoding
    // PCM_S16LE breaks when the device delivers PCM_F32LE / PCM_S32LE / etc.,
    // because the decoder would output AV_SAMPLE_FMT_S16 while the abuffer
    // filter expects the real format, causing av_buffersrc_add_frame to fail
    // and silently killing the audio thread.
    AVCodecID id = desc.codecId;
    if (id == AV_CODEC_ID_NONE) {
        id = AV_CODEC_ID_PCM_S16LE;   // legacy fallback
    }
    const AVCodec *dec = avcodec_find_decoder(id);
    if (!dec) {
        m_err = QStringLiteral("Audio decoder for codec %1 not available")
                    .arg(avcodec_get_name(id));
        return false;
    }

    AVCodecContext *ctx = avcodec_alloc_context3(dec);
    if (!ctx) {
        m_err = QStringLiteral("audio decoder alloc failed");
        return false;
    }

    ctx->sample_rate = desc.sampleRate;
    ctx->sample_fmt = desc.sampleFmt;
    av_channel_layout_copy(&ctx->ch_layout, &desc.chLayout);
    ctx->time_base = AVRational{1, desc.sampleRate};

    int ret = avcodec_open2(ctx, dec, nullptr);
    if (ret < 0) {
        m_err = QStringLiteral("open audio decoder[%1] (%2) failed: %3")
                    .arg(index).arg(QString::fromLatin1(dec->name)).arg(ffErr(ret));
        avcodec_free_context(&ctx);
        return false;
    }

    // Update the desc with the decoder's actual output format. PCM decoders
    // determine their output sample_fmt from the codec (e.g. pcm_f32le → FLT)
    // which may differ from what the stream's codecpar reported. The abuffer
    // in the filter graph MUST match the decoder's real output, not the stream.
    m_audioInputs[index].desc.sampleFmt  = ctx->sample_fmt;
    m_audioInputs[index].desc.sampleRate = ctx->sample_rate;
    av_channel_layout_uninit(&m_audioInputs[index].desc.chLayout);
    av_channel_layout_copy(&m_audioInputs[index].desc.chLayout, &ctx->ch_layout);

    qInfo().noquote() << QStringLiteral("[Muxer] audio decoder[%1]: codec=%2 sampleRate=%3 fmt=%4")
                             .arg(index)
                             .arg(QString::fromLatin1(dec->name))
                             .arg(ctx->sample_rate)
                             .arg(QString::fromLatin1(av_get_sample_fmt_name(ctx->sample_fmt)));

    m_audioInputs[index].decoder.reset(ctx);
    return true;
}

// Build a filter graph of shape:
//
//   abuffer0 ─┐
//             ├─ amix=2 ─ aresample ─ aformat=fltp:48000:stereo ─ abuffersink
//   abuffer1 ─┘
//
// With only one input it collapses to:
//
//   abuffer0 ─ aresample ─ aformat ─ abuffersink
//
// The aformat at the end guarantees the frames arriving at the sink match the
// AAC encoder exactly, so encoding needs no further conversion or FIFO.
bool Muxer::buildAudioFilterGraph()
{
    m_filterGraph = avfilter_graph_alloc();
    if (!m_filterGraph) {
        m_err = QStringLiteral("avfilter_graph_alloc failed");
        return false;
    }

    const int n = m_audioInputs.size();

    // Create abuffer for each input.
    const AVFilter *abuffer = avfilter_get_by_name("abuffer");
    if (!abuffer) {
        m_err = QStringLiteral("abuffer filter missing");
        return false;
    }

    QList<AVFilterContext *> srcs(n, nullptr);
    for (int i = 0; i < n; ++i) {
        const AudioInputDesc &d = m_audioInputs[i].desc;

        char chLayoutStr[128] = {0};
        av_channel_layout_describe(&d.chLayout, chLayoutStr, sizeof(chLayoutStr));

        const QString name = QStringLiteral("in%1").arg(i);
        const QString args = QStringLiteral(
            "sample_rate=%1:sample_fmt=%2:channel_layout=%3:time_base=1/%1")
            .arg(d.sampleRate)
            .arg(QString::fromLatin1(av_get_sample_fmt_name(d.sampleFmt)))
            .arg(QString::fromLatin1(chLayoutStr));

        int ret = avfilter_graph_create_filter(&srcs[i], abuffer,
                                               name.toLatin1().constData(),
                                               args.toLatin1().constData(),
                                               nullptr,
                                               m_filterGraph);
        if (ret < 0) {
            m_err = QStringLiteral("create abuffer[%1] failed: %2").arg(i).arg(ffErr(ret));
            return false;
        }
        m_audioInputs[i].bufferSrc = srcs[i];
    }

    // Optional amix when multiple inputs.
    AVFilterContext *prev = nullptr;
    if (n == 1) {
        prev = srcs[0];
    } else {
        const AVFilter *amix = avfilter_get_by_name("amix");
        if (!amix) {
            m_err = QStringLiteral("amix filter missing");
            return false;
        }
        AVFilterContext *mix = nullptr;
        const QString args = QStringLiteral("inputs=%1:duration=longest:dropout_transition=0").arg(n);
        int ret = avfilter_graph_create_filter(&mix, amix, "amix",
                                               args.toLatin1().constData(),
                                               nullptr, m_filterGraph);
        if (ret < 0) {
            m_err = QStringLiteral("create amix failed: %1").arg(ffErr(ret));
            return false;
        }
        for (int i = 0; i < n; ++i) {
            ret = avfilter_link(srcs[i], 0, mix, i);
            if (ret < 0) {
                m_err = QStringLiteral("link abuffer[%1]->amix failed: %2").arg(i).arg(ffErr(ret));
                return false;
            }
        }
        prev = mix;
    }

    // aresample + aformat to normalize to encoder format.
    const AVFilter *aformat = avfilter_get_by_name("aformat");
    if (!aformat) {
        m_err = QStringLiteral("aformat filter missing");
        return false;
    }

    char encLayoutStr[128] = {0};
    av_channel_layout_describe(&m_aEnc->ch_layout, encLayoutStr, sizeof(encLayoutStr));

    AVFilterContext *fmt = nullptr;
    const QString fmtArgs = QStringLiteral("sample_fmts=%1:sample_rates=%2:channel_layouts=%3")
                                .arg(QString::fromLatin1(av_get_sample_fmt_name(m_aEnc->sample_fmt)))
                                .arg(m_aEnc->sample_rate)
                                .arg(QString::fromLatin1(encLayoutStr));
    int ret = avfilter_graph_create_filter(&fmt, aformat, "aformat",
                                           fmtArgs.toLatin1().constData(),
                                           nullptr, m_filterGraph);
    if (ret < 0) {
        m_err = QStringLiteral("create aformat failed: %1").arg(ffErr(ret));
        return false;
    }
    ret = avfilter_link(prev, 0, fmt, 0);
    if (ret < 0) {
        m_err = QStringLiteral("link to aformat failed: %1").arg(ffErr(ret));
        return false;
    }

    // abuffersink
    const AVFilter *abuffersink = avfilter_get_by_name("abuffersink");
    if (!abuffersink) {
        m_err = QStringLiteral("abuffersink filter missing");
        return false;
    }
    ret = avfilter_graph_create_filter(&m_filterSink, abuffersink, "out",
                                       nullptr, nullptr, m_filterGraph);
    if (ret < 0) {
        m_err = QStringLiteral("create abuffersink failed: %1").arg(ffErr(ret));
        return false;
    }
    ret = avfilter_link(fmt, 0, m_filterSink, 0);
    if (ret < 0) {
        m_err = QStringLiteral("link to abuffersink failed: %1").arg(ffErr(ret));
        return false;
    }

    // Tell the sink what frame size we want so each pull gives us exactly
    // one AAC-sized chunk (1024 samples).
    av_buffersink_set_frame_size(m_filterSink, m_aEnc->frame_size);

    ret = avfilter_graph_config(m_filterGraph, nullptr);
    if (ret < 0) {
        m_err = QStringLiteral("filter graph config failed: %1").arg(ffErr(ret));
        return false;
    }
    return true;
}

// ── Camera decoder / scaler ──────────────────────────────────────────────────

bool Muxer::openCameraDecoder()
{
    const AVCodecID id = (m_opts.cameraCodecId != AV_CODEC_ID_NONE)
                             ? m_opts.cameraCodecId
                             : AV_CODEC_ID_RAWVIDEO;
    const AVCodec *dec = avcodec_find_decoder(id);
    if (!dec) {
        m_err = QStringLiteral("Camera decoder for codec %1 not available")
                    .arg(avcodec_get_name(id));
        return false;
    }
    AVCodecContext *ctx = avcodec_alloc_context3(dec);
    if (!ctx) {
        m_err = QStringLiteral("camera decoder alloc failed");
        return false;
    }
    m_camDec.reset(ctx);

    ctx->width  = m_opts.cameraSourceW;
    ctx->height = m_opts.cameraSourceH;
    ctx->pix_fmt = m_opts.cameraSourcePix;
    ctx->time_base = AVRational{1, m_opts.targetFps};

    int ret = avcodec_open2(ctx, dec, nullptr);
    if (ret < 0) {
        m_err = QStringLiteral("open camera decoder (%1) failed: %2")
                    .arg(QString::fromLatin1(dec->name)).arg(ffErr(ret));
        return false;
    }
    return true;
}

bool Muxer::openCameraScaler()
{
    // Compute PiP size.  Default: 1/4 of target width, keep camera aspect.
    int pipW = m_opts.pipW;
    int pipH = m_opts.pipH;
    if (pipW <= 0) pipW = m_opts.targetW / 4;
    if (pipH <= 0 && m_opts.cameraSourceW > 0) {
        pipH = pipW * m_opts.cameraSourceH / m_opts.cameraSourceW;
    }
    if (pipH <= 0) pipH = pipW * 3 / 4;
    pipW = evenDown(pipW);
    pipH = evenDown(pipH);
    m_opts.pipW = pipW;
    m_opts.pipH = pipH;

    SwsContext *sws = sws_getContext(m_opts.cameraSourceW, m_opts.cameraSourceH,
                                     m_opts.cameraSourcePix,
                                     pipW, pipH, AV_PIX_FMT_YUV420P,
                                     SWS_BILINEAR, nullptr, nullptr, nullptr);
    if (!sws) {
        m_err = QStringLiteral("camera sws_getContext failed");
        return false;
    }
    m_camSws.reset(sws);

    AVFrame *f = av_frame_alloc();
    f->format = AV_PIX_FMT_YUV420P;
    f->width  = pipW;
    f->height = pipH;
    int ret = av_frame_get_buffer(f, 32);
    if (ret < 0) {
        av_frame_free(&f);
        m_err = QStringLiteral("camera yuv frame alloc failed");
        return false;
    }
    m_camYuvFrame.reset(f);
    return true;
}

bool Muxer::writeCameraPacket(AVPacket *pkt)
{
    if (!m_camDec) return true;

    // -- Pause PTS compensation for camera-only mode.
    if (pkt->pts != AV_NOPTS_VALUE) {
        if (m_pendingCameraResume && m_pauseCameraSnapshot != AV_NOPTS_VALUE) {
            m_cameraPauseOffset += (pkt->pts - m_pauseCameraSnapshot);
            m_pendingCameraResume = false;
        }
        m_lastRawCameraPts = pkt->pts;
    }

    int ret = avcodec_send_packet(m_camDec.get(), pkt);
    if (ret < 0) {
        m_err = QStringLiteral("camera decoder send_packet: %1").arg(ffErr(ret));
        return false;
    }

    AVFrame *src = av_frame_alloc();
    if (!src) { m_err = QStringLiteral("av_frame_alloc failed"); return false; }

    bool ok = true;
    while (true) {
        ret = avcodec_receive_frame(m_camDec.get(), src);
        if (ret == AVERROR(EAGAIN) || ret == AVERROR_EOF) break;
        if (ret < 0) {
            m_err = QStringLiteral("camera decoder receive_frame: %1").arg(ffErr(ret));
            ok = false;
            break;
        }

        if (m_opts.videoSourceMode == 2) {
            // PiP mode: scale into the cached overlay frame.
            QMutexLocker lock(&m_cameraMutex);
            av_frame_make_writable(m_camYuvFrame.get());
            sws_scale(m_camSws.get(),
                      src->data, src->linesize, 0, src->height,
                      m_camYuvFrame->data, m_camYuvFrame->linesize);
            m_hasCameraFrame = true;
        } else if (m_opts.videoSourceMode == 1) {
            // CameraOnly mode: scale to full target resolution and encode.
            av_frame_make_writable(m_yuvFrame.get());
            sws_scale(m_sws.get(),
                      src->data, src->linesize, 0, src->height,
                      m_yuvFrame->data, m_yuvFrame->linesize);

            // PTS handling for camera-only: same approach as screen capture.
            if (m_videoStartPts == AV_NOPTS_VALUE) {
                m_videoStartPts = (pkt->pts != AV_NOPTS_VALUE) ? pkt->pts : 0;
            }
            int64_t pts;
            if (pkt->pts != AV_NOPTS_VALUE && m_opts.cameraTimeBase.den > 0) {
                pts = av_rescale_q(pkt->pts - m_cameraPauseOffset - m_videoStartPts,
                                   m_opts.cameraTimeBase,
                                   m_vEnc->time_base);
            } else {
                pts = m_videoFrameCount;
            }
            m_videoFrameCount++;
            if (pts <= m_lastVideoPts) pts = m_lastVideoPts + 1;
            m_lastVideoPts = pts;
            m_yuvFrame->pts = pts;

            if (!encodeVideoFrame(m_yuvFrame.get())) { ok = false; break; }
        }
        av_frame_unref(src);
    }
    av_frame_free(&src);
    return ok;
}

void Muxer::overlayCameraOnYuv()
{
    QMutexLocker lock(&m_cameraMutex);
    if (!m_hasCameraFrame || !m_camYuvFrame || !m_yuvFrame) return;

    const int pipW = m_camYuvFrame->width;
    const int pipH = m_camYuvFrame->height;
    const int margin = 16;

    int offsetX = 0, offsetY = 0;
    switch (m_opts.pipCorner) {
    case 0: // bottom-right
        offsetX = m_yuvFrame->width  - pipW - margin;
        offsetY = m_yuvFrame->height - pipH - margin;
        break;
    case 1: // top-right
        offsetX = m_yuvFrame->width - pipW - margin;
        offsetY = margin;
        break;
    case 2: // bottom-left
        offsetX = margin;
        offsetY = m_yuvFrame->height - pipH - margin;
        break;
    case 3: // top-left
        offsetX = margin;
        offsetY = margin;
        break;
    }
    // Ensure even alignment for YUV420P.
    offsetX = evenDown(offsetX);
    offsetY = evenDown(offsetY);
    if (offsetX < 0) offsetX = 0;
    if (offsetY < 0) offsetY = 0;

    // Copy Y plane.
    for (int y = 0; y < pipH && (offsetY + y) < m_yuvFrame->height; ++y) {
        uint8_t *dst = m_yuvFrame->data[0] + (offsetY + y) * m_yuvFrame->linesize[0] + offsetX;
        const uint8_t *src_ = m_camYuvFrame->data[0] + y * m_camYuvFrame->linesize[0];
        int copyW = qMin(pipW, m_yuvFrame->width - offsetX);
        memcpy(dst, src_, copyW);
    }
    // Copy U and V planes (half resolution).
    for (int p = 1; p <= 2; ++p) {
        for (int y = 0; y < pipH / 2 && (offsetY / 2 + y) < m_yuvFrame->height / 2; ++y) {
            uint8_t *dst = m_yuvFrame->data[p] + (offsetY / 2 + y) * m_yuvFrame->linesize[p] + offsetX / 2;
            const uint8_t *src_ = m_camYuvFrame->data[p] + y * m_camYuvFrame->linesize[p];
            int copyW = qMin(pipW / 2, m_yuvFrame->width / 2 - offsetX / 2);
            memcpy(dst, src_, copyW);
        }
    }
}

// ── Packet write paths ──────────────────────────────────────────────────────

bool Muxer::writeVideoPacket(AVPacket *pkt)
{
    // -- Pause PTS compensation: absorb the gap into the offset.
    if (pkt->pts != AV_NOPTS_VALUE) {
        if (m_pendingVideoResume && m_pauseVideoSnapshot != AV_NOPTS_VALUE) {
            m_videoPauseOffset += (pkt->pts - m_pauseVideoSnapshot);
            m_pendingVideoResume = false;
        }
        m_lastRawVideoPts = pkt->pts;
    }

    int ret = avcodec_send_packet(m_vDec.get(), pkt);
    if (ret < 0) {
        m_err = QStringLiteral("video decoder send_packet: %1").arg(ffErr(ret));
        return false;
    }

    AVFrame *src = av_frame_alloc();
    if (!src) {
        m_err = QStringLiteral("av_frame_alloc failed");
        return false;
    }

    bool ok = true;
    while (true) {
        ret = avcodec_receive_frame(m_vDec.get(), src);
        if (ret == AVERROR(EAGAIN) || ret == AVERROR_EOF) break;
        if (ret < 0) {
            m_err = QStringLiteral("video decoder receive_frame: %1").arg(ffErr(ret));
            ok = false;
            break;
        }

        // Ensure m_yuvFrame's buffers are writable; the encoder may still
        // hold a reference from the previous iteration.
        av_frame_make_writable(m_yuvFrame.get());

        sws_scale(m_sws.get(),
                  src->data, src->linesize, 0, src->height,
                  m_yuvFrame->data, m_yuvFrame->linesize);

        // PiP: overlay the latest camera frame on top of the screen frame.
        if (m_opts.videoSourceMode == 2) {
            overlayCameraOnYuv();
        }

        // Derive video PTS with pause-offset compensation.
        if (m_videoStartPts == AV_NOPTS_VALUE) {
            m_videoStartPts = (pkt->pts != AV_NOPTS_VALUE) ? pkt->pts : 0;
        }
        int64_t pts;
        if (pkt->pts != AV_NOPTS_VALUE && m_opts.sourceVideoTimeBase.den > 0) {
            pts = av_rescale_q(pkt->pts - m_videoPauseOffset - m_videoStartPts,
                               m_opts.sourceVideoTimeBase,
                               m_vEnc->time_base);
        } else {
            pts = m_videoFrameCount;
        }
        m_videoFrameCount++;
        if (pts <= m_lastVideoPts) pts = m_lastVideoPts + 1;
        m_lastVideoPts = pts;
        m_yuvFrame->pts = pts;

        if (!encodeVideoFrame(m_yuvFrame.get())) { ok = false; break; }

        av_frame_unref(src);
    }
    av_frame_free(&src);
    return ok;
}

bool Muxer::writeVideoFrame(AVFrame *frame)
{
    if (!frame) return false;

    if (frame->pts != AV_NOPTS_VALUE) {
        if (m_pendingVideoResume && m_pauseVideoSnapshot != AV_NOPTS_VALUE) {
            m_videoPauseOffset += (frame->pts - m_pauseVideoSnapshot);
            m_pendingVideoResume = false;
        }
        m_lastRawVideoPts = frame->pts;
    }

    av_frame_make_writable(m_yuvFrame.get());

    sws_scale(m_sws.get(),
              frame->data, frame->linesize, 0, frame->height,
              m_yuvFrame->data, m_yuvFrame->linesize);

    if (m_opts.videoSourceMode == 2) {
        overlayCameraOnYuv();
    }

    if (m_videoStartPts == AV_NOPTS_VALUE) {
        m_videoStartPts = (frame->pts != AV_NOPTS_VALUE) ? frame->pts : 0;
    }
    int64_t pts;
    if (frame->pts != AV_NOPTS_VALUE && m_opts.sourceVideoTimeBase.den > 0) {
        pts = av_rescale_q(frame->pts - m_videoPauseOffset - m_videoStartPts,
                           m_opts.sourceVideoTimeBase,
                           m_vEnc->time_base);
    } else {
        pts = m_videoFrameCount;
    }
    m_videoFrameCount++;
    if (pts <= m_lastVideoPts) pts = m_lastVideoPts + 1;
    m_lastVideoPts = pts;
    m_yuvFrame->pts = pts;

    return encodeVideoFrame(m_yuvFrame.get());
}

bool Muxer::encodeVideoFrame(AVFrame *frame)
{
    int ret = avcodec_send_frame(m_vEnc.get(), frame);
    if (ret < 0) {
        m_err = QStringLiteral("video encoder send_frame: %1").arg(ffErr(ret));
        return false;
    }

    AVPacket *out = av_packet_alloc();
    while (true) {
        ret = avcodec_receive_packet(m_vEnc.get(), out);
        if (ret == AVERROR(EAGAIN) || ret == AVERROR_EOF) break;
        if (ret < 0) {
            m_err = QStringLiteral("video encoder receive_packet: %1").arg(ffErr(ret));
            av_packet_free(&out);
            return false;
        }
        out->stream_index = m_vStream->index;
        av_packet_rescale_ts(out, m_vEnc->time_base, m_vStream->time_base);
        {
            QMutexLocker lock(&m_writeMutex);
            ret = av_interleaved_write_frame(m_out.get(), out);
        }
        if (ret < 0) {
            m_err = QStringLiteral("write_frame (video): %1").arg(ffErr(ret));
            av_packet_free(&out);
            return false;
        }
        av_packet_unref(out);
    }
    av_packet_free(&out);
    return true;
}

bool Muxer::writeAudioPacket(int inputIndex, AVPacket *pkt)
{
    if (!m_hasAudio || inputIndex < 0 || inputIndex >= m_audioInputs.size()) {
        return true;
    }

    // Filter graph + AAC encoder are shared across audio inputs; serialize.
    // The write_frame call at the tail acquires m_writeMutex separately.
    QMutexLocker audioLock(&m_audioMutex);

    AudioInputState &st = m_audioInputs[inputIndex];

    // -- Pause PTS compensation for DirectShow audio.
    if (pkt->pts != AV_NOPTS_VALUE) {
        if (st.pendingResume && st.pauseSnapshot != AV_NOPTS_VALUE) {
            st.pauseOffset += (pkt->pts - st.pauseSnapshot);
            st.pendingResume = false;
        }
        st.lastRawPts = pkt->pts;
    }

    int ret = avcodec_send_packet(st.decoder.get(), pkt);
    if (ret < 0) {
        m_err = QStringLiteral("audio decoder[%1] send_packet: %2").arg(inputIndex).arg(ffErr(ret));
        return false;
    }

    AVFrame *src = av_frame_alloc();
    if (!src) { m_err = QStringLiteral("av_frame_alloc failed"); return false; }

    bool ok = true;
    while (true) {
        ret = avcodec_receive_frame(st.decoder.get(), src);
        if (ret == AVERROR(EAGAIN) || ret == AVERROR_EOF) break;
        if (ret < 0) {
            m_err = QStringLiteral("audio decoder[%1] receive_frame: %2").arg(inputIndex).arg(ffErr(ret));
            ok = false;
            break;
        }

        // Log the first decoded frame for diagnostics.
        if (st.firstPts == AV_NOPTS_VALUE) {
            qInfo().noquote() << QStringLiteral(
                "[Muxer] audio[%1] first decoded frame: pts=%2 fmt=%3 rate=%4 samples=%5")
                .arg(inputIndex)
                .arg(src->pts)
                .arg(QString::fromLatin1(av_get_sample_fmt_name(static_cast<AVSampleFormat>(src->format))))
                .arg(src->sample_rate)
                .arg(src->nb_samples);
        }

        // Normalize audio PTS to a common zero-based timeline so the filter
        // graph (especially amix) aligns the two inputs correctly.  Each
        // DirectShow source starts from its own arbitrary PTS; without this
        // offset one stream would appear delayed relative to the other.
        //
        // Also rescale from the dshow input stream's time_base to the
        // abuffer's time_base ({1, sampleRate}). dshow may use a different
        // time_base (e.g. {1, 10000000} i.e. 100 ns units); feeding those
        // raw values into the filter graph would break the audio timeline.
        if (st.firstPts == AV_NOPTS_VALUE && src->pts != AV_NOPTS_VALUE) {
            st.firstPts = src->pts;
        }
        if (src->pts != AV_NOPTS_VALUE && st.firstPts != AV_NOPTS_VALUE) {
            int64_t relativePts = src->pts - st.pauseOffset - st.firstPts;
            AVRational srcTb = st.desc.streamTimeBase;
            AVRational dstTb = { 1, st.desc.sampleRate };
            if (srcTb.den > 0 && srcTb.num > 0) {
                src->pts = av_rescale_q(relativePts, srcTb, dstTb);
            } else {
                src->pts = relativePts;
            }
        }

        if (!feedAudioFilter(inputIndex, src)) { ok = false; break; }
        av_frame_unref(src);
    }
    av_frame_free(&src);
    if (!ok) return false;

    return pumpFilterSink();
}

bool Muxer::writeAudioFrame(int inputIndex, AVFrame *frame)
{
    if (!m_hasAudio || inputIndex < 0 || inputIndex >= (int)m_audioInputs.size()) {
        return true;
    }

    QMutexLocker audioLock(&m_audioMutex);

    AudioInputState &st = m_audioInputs[inputIndex];

    // Log the first frame for diagnostics.
    if (st.firstPts == AV_NOPTS_VALUE) {
        qInfo().noquote() << QStringLiteral(
            "[Muxer] audio[%1] first WASAPI frame: fmt=%2 rate=%3 samples=%4")
            .arg(inputIndex)
            .arg(QString::fromLatin1(av_get_sample_fmt_name(static_cast<AVSampleFormat>(frame->format))))
            .arg(frame->sample_rate)
            .arg(frame->nb_samples);
        st.firstPts = 0;  // mark as initialized
    }

    // WASAPI frames arrive with no PTS set. Compute a monotonic PTS based
    // on the running sample count so the filter graph has a valid timeline.
    frame->pts = st.sampleCount;
    st.sampleCount += frame->nb_samples;

    if (!feedAudioFilter(inputIndex, frame)) return false;
    return pumpFilterSink();
}

bool Muxer::feedAudioFilter(int index, AVFrame *frame)
{
    AVFilterContext *src = m_audioInputs[index].bufferSrc;
    // AV_BUFFERSRC_FLAG_KEEP_REF avoids taking ownership of the frame.
    int ret = av_buffersrc_add_frame_flags(src, frame, AV_BUFFERSRC_FLAG_KEEP_REF);
    if (ret < 0) {
        m_err = QStringLiteral("buffersrc_add_frame[%1]: %2").arg(index).arg(ffErr(ret));
        return false;
    }
    return true;
}

bool Muxer::pumpFilterSink()
{
    AVFrame *out = av_frame_alloc();
    if (!out) { m_err = QStringLiteral("av_frame_alloc failed"); return false; }

    bool ok = true;
    while (true) {
        int ret = av_buffersink_get_frame(m_filterSink, out);
        if (ret == AVERROR(EAGAIN) || ret == AVERROR_EOF) break;
        if (ret < 0) {
            m_err = QStringLiteral("buffersink_get_frame: %1").arg(ffErr(ret));
            ok = false;
            break;
        }
        // The filter graph already handed us a frame matching the encoder's
        // sample_fmt/rate/layout and of frame_size samples.
        if (!encodeAudioFrame(out)) { ok = false; break; }
        av_frame_unref(out);
    }
    av_frame_free(&out);
    return ok;
}

bool Muxer::encodeAudioFrame(AVFrame *frame)
{
    int ret = avcodec_send_frame(m_aEnc.get(), frame);
    if (ret < 0) {
        m_err = QStringLiteral("audio encoder send_frame: %1").arg(ffErr(ret));
        return false;
    }

    AVPacket *out = av_packet_alloc();
    while (true) {
        ret = avcodec_receive_packet(m_aEnc.get(), out);
        if (ret == AVERROR(EAGAIN) || ret == AVERROR_EOF) break;
        if (ret < 0) {
            m_err = QStringLiteral("audio encoder receive_packet: %1").arg(ffErr(ret));
            av_packet_free(&out);
            return false;
        }
        out->stream_index = m_aStream->index;
        av_packet_rescale_ts(out, m_aEnc->time_base, m_aStream->time_base);
        {
            QMutexLocker lock(&m_writeMutex);
            ret = av_interleaved_write_frame(m_out.get(), out);
        }
        if (ret < 0) {
            m_err = QStringLiteral("write_frame (audio): %1").arg(ffErr(ret));
            av_packet_free(&out);
            return false;
        }
        av_packet_unref(out);
    }
    av_packet_free(&out);
    return true;
}

// ── Shutdown ────────────────────────────────────────────────────────────────

void Muxer::flushAndClose()
{
    if (m_closed) return;
    m_closed = true;

    // Flush all audio buffer sources (signals end-of-stream to amix, which
    // will drain any residual samples).
    if (m_hasAudio) {
        for (auto &st : m_audioInputs) {
            if (st.bufferSrc) {
                const int ret = av_buffersrc_add_frame_flags(st.bufferSrc, nullptr, 0);
                if (ret < 0) {
                    qWarning().noquote() << "[Muxer] audio buffer flush failed:" << ffErr(ret);
                }
            }
        }
        pumpFilterSink();
        encodeAudioFrame(nullptr);  // drain encoder
    }
    if (m_vEnc) {
        encodeVideoFrame(nullptr);
    }

    if (m_headerWritten && m_out) {
        av_write_trailer(m_out.get());
    }

    m_sws.reset();
    m_yuvFrame.reset();
    m_vDec.reset();

    m_camDec.reset();
    m_camSws.reset();
    m_camYuvFrame.reset();
    m_hasCameraFrame = false;

    for (auto &st : m_audioInputs) {
        st.decoder.reset();
        av_channel_layout_uninit(&st.desc.chLayout);
    }
    m_audioInputs.clear();

    if (m_filterGraph) {
        avfilter_graph_free(&m_filterGraph);
        m_filterGraph = nullptr;
        m_filterSink = nullptr;
    }

    m_vEnc.reset();
    m_aEnc.reset();
    m_out.reset();
    m_vStream = nullptr;
    m_aStream = nullptr;
}
