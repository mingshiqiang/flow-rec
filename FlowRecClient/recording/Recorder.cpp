#include "Recorder.h"

#include <QDebug>
#include <QThread>

#include "AudioCapture.h"
#include "CameraCapture.h"
#include "FFmpegUtils.h"
#include "Muxer.h"
#include "ScreenCapture.h"
#include "WasapiCapture.h"

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/frame.h>
#include <libavutil/samplefmt.h>
}

Recorder::Recorder(QObject *parent)
    : QObject(parent)
{
    installFFmpegLogCallback();
}

Recorder::~Recorder()
{
    cleanup();
}

void Recorder::setPaused(bool p)
{
    m_pauseFlag.store(p, std::memory_order_release);
    if (m_muxer)
        m_muxer->setPaused(p);
}

void Recorder::start(RecordingParams params)
{
    m_stopFlag.store(false);
    m_pauseFlag.store(false);
    m_videoSourceMode = params.videoSourceMode;

    // ── Video input ──────────────────────────────────────────────────────
    if (m_videoSourceMode != VideoSourceMode::CameraOnly) {
        m_screen = std::make_unique<ScreenCapture>();

        ScreenCaptureSpec spec;
        spec.framerate = params.fps;
        spec.backend = params.screenCaptureBackend == CaptureBackend::Dxgi
            ? ScreenCaptureBackend::Dxgi
            : ScreenCaptureBackend::Gdi;
        switch (params.captureMode) {
        case CaptureMode::Region:
            spec.mode = ScreenCaptureMode::Region;
            spec.regionX = params.regionX;
            spec.regionY = params.regionY;
            spec.regionW = params.regionW;
            spec.regionH = params.regionH;
            break;
        case CaptureMode::Window:
            spec.mode = ScreenCaptureMode::Window;
            spec.windowTitle = params.windowTitle;
            break;
        case CaptureMode::Desktop:
        default:
            spec.mode = ScreenCaptureMode::Desktop;
            break;
        }

        if (!m_screen->open(spec)) {
            emit errorOccurred(tr("Failed to open screen capture: %1")
                                   .arg(m_screen->lastError()));
            cleanup();
            return;
        }
    }

    // ── Camera input ─────────────────────────────────────────────────────
    if (m_videoSourceMode != VideoSourceMode::ScreenOnly
        && !params.cameraDevice.isEmpty()) {
        m_camera = std::make_unique<CameraCapture>();
        if (!m_camera->open(params.cameraDevice, params.fps)) {
            emit errorOccurred(tr("Failed to open camera: %1")
                                   .arg(m_camera->lastError()));
            cleanup();
            return;
        }
    } else if (m_videoSourceMode != VideoSourceMode::ScreenOnly) {
        emit errorOccurred(tr("No camera device specified"));
        cleanup();
        return;
    }

    // ── Audio inputs ─────────────────────────────────────────────────────
    // System audio via WASAPI loopback (no device name needed).
    int nextAudioIndex = 0;
    m_wasapiInputIndex = -1;

    if (params.captureSystemAudio) {
        m_wasapi = std::make_unique<WasapiCapture>();
        if (m_wasapi->open()) {
            m_wasapiInputIndex = nextAudioIndex++;
        } else {
            qWarning().noquote() << "System audio disabled; WASAPI open failed:"
                                 << m_wasapi->lastError();
            m_wasapi.reset();
        }
    }

    // Microphone via DirectShow.
    m_audio.clear();
    if (!params.microphoneDevice.isEmpty()) {
        auto cap = std::make_unique<AudioCapture>();
        if (cap->open(params.microphoneDevice)) {
            m_audio.push_back(std::move(cap));
        } else {
            qWarning().noquote() << "Microphone disabled; open failed:" << cap->lastError();
        }
    }

    const int totalAudioInputs = nextAudioIndex + static_cast<int>(m_audio.size());

    qInfo().noquote() << QStringLiteral("[Recorder] Audio inputs: wasapi=%1 mic=%2 total=%3")
                             .arg(m_wasapiInputIndex >= 0 ? 1 : 0)
                             .arg(m_audio.size())
                             .arg(totalAudioInputs);

    // Warn the user when audio was requested but nothing could be opened.
    if (totalAudioInputs == 0
        && (params.captureSystemAudio || !params.microphoneDevice.isEmpty())) {
        emit warningOccurred(tr("Audio device(s) could not be opened. "
                                "The recording will have no sound."));
    }

    // ── Muxer + encoders ─────────────────────────────────────────────────
    m_muxer = std::make_unique<Muxer>();

    Muxer::Options mo;
    mo.outputPath      = params.outputFile;
    mo.containerFormat = params.containerFormat;
    mo.targetW         = params.width;
    mo.targetH         = params.height;
    mo.targetFps       = params.fps;
    mo.videoSourceMode = static_cast<int>(m_videoSourceMode);

    if (m_screen) {
        mo.sourceW         = m_screen->sourceWidth();
        mo.sourceH         = m_screen->sourceHeight();
        mo.sourcePix       = m_screen->sourcePixelFormat();
        mo.sourceVideoTimeBase = m_screen->sourceTimeBase();
        mo.rawVideoInput   = m_screen->isRawFrameBackend();

        // When the caller didn't pick an explicit output size (Window mode,
        // or Region mode falling back to source), use whatever size the
        // gdigrab input ended up producing. Encoders require even dimensions.
        if (mo.targetW <= 0 || mo.targetH <= 0) {
            mo.targetW = mo.sourceW & ~1;
            mo.targetH = mo.sourceH & ~1;
        }
    }

    if (m_camera) {
        mo.cameraSourceW   = m_camera->sourceWidth();
        mo.cameraSourceH   = m_camera->sourceHeight();
        mo.cameraSourcePix = m_camera->sourcePixelFormat();
        mo.cameraCodecId   = m_camera->codecId();
        mo.cameraTimeBase  = m_camera->sourceTimeBase();
        mo.pipW            = params.pipWidth;
        mo.pipH            = params.pipHeight;
        mo.pipCorner       = params.pipCorner;
    }

    // Build audio input descriptors: WASAPI first (index 0 if present),
    // then DirectShow microphone(s).
    if (m_wasapi) {
        AudioInputDesc d;
        d.sampleRate = m_wasapi->sampleRate();
        d.sampleFmt  = m_wasapi->sampleFormat();
        av_channel_layout_copy(&d.chLayout, &m_wasapi->channelLayout());
        d.streamTimeBase = AVRational{1, d.sampleRate};
        d.codecId = AV_CODEC_ID_NONE;
        d.needsDecoder = false;  // WASAPI provides raw PCM frames
        mo.audioInputs.append(d);
    }

    for (const auto &cap : m_audio) {
        AudioInputDesc d;
        d.sampleRate = cap->sampleRate();
        d.sampleFmt  = cap->sampleFormat();
        av_channel_layout_copy(&d.chLayout, &cap->channelLayout());
        d.streamTimeBase = cap->streamTimeBase();
        d.codecId = cap->codecId();
        d.needsDecoder = true;
        mo.audioInputs.append(d);
    }

    if (!m_muxer->open(mo)) {
        emit errorOccurred(tr("Failed to open output file: %1")
                               .arg(m_muxer->lastError()));
        cleanup();
        return;
    }

    // ── Spawn audio worker threads ────────────────────────────────────
    m_audioThreads.clear();

    // WASAPI loopback thread (system audio).
    if (m_wasapi && m_wasapiInputIndex >= 0) {
        const int idx = m_wasapiInputIndex;
        auto th = std::make_unique<QThread>();
        th->setObjectName(QStringLiteral("flowrec-wasapi"));
        QObject::connect(th.get(), &QThread::started, this, [this, idx]() {
            runWasapiLoop(idx);
        }, Qt::DirectConnection);
        th->start();
        m_audioThreads.push_back(std::move(th));
    }

    // DirectShow microphone thread(s).
    for (size_t i = 0; i < m_audio.size(); ++i) {
        // Muxer input index = after WASAPI inputs.
        const int muxerIdx = (m_wasapiInputIndex >= 0 ? 1 : 0) + static_cast<int>(i);
        const int capIdx = static_cast<int>(i);
        auto th = std::make_unique<QThread>();
        th->setObjectName(QStringLiteral("flowrec-mic-%1").arg(i));
        QObject::connect(th.get(), &QThread::started, this, [this, capIdx, muxerIdx]() {
            runAudioLoop(capIdx, muxerIdx);
        }, Qt::DirectConnection);
        th->start();
        m_audioThreads.push_back(std::move(th));
    }

    // ── Camera thread (PiP mode) ────────────────────────────────────
    if (m_videoSourceMode == VideoSourceMode::PiP && m_camera) {
        m_cameraThread = std::make_unique<QThread>();
        m_cameraThread->setObjectName(QStringLiteral("flowrec-camera"));
        QObject::connect(m_cameraThread.get(), &QThread::started, this, [this]() {
            runCameraLoop();
        }, Qt::DirectConnection);
        m_cameraThread->start();
    }

    emit started();

    // ── Video runs on this thread (the recorder's own worker thread) ─────
    if (m_videoSourceMode == VideoSourceMode::CameraOnly && m_camera) {
        // CameraOnly: run camera read loop on the video thread directly.
        runCameraLoop();
    } else {
        runVideoLoop();
    }

    // ── Shutdown: tell audio/camera threads to exit, wait, then flush ────
    m_stopFlag.store(true);
    if (m_wasapi) m_wasapi->requestStop();
    if (m_cameraThread) {
        m_cameraThread->quit();
        m_cameraThread->wait();
        m_cameraThread.reset();
    }
    for (auto &th : m_audioThreads) {
        th->quit();
        th->wait();
    }
    m_audioThreads.clear();

    m_muxer->flushAndClose();
    cleanup();
    emit stopped();
}

void Recorder::runVideoLoop()
{
    if (m_screen && m_screen->isRawFrameBackend()) {
        AVFrame *frame = av_frame_alloc();
        if (!frame) {
            emit errorOccurred(tr("av_frame_alloc failed"));
            return;
        }

        while (!m_stopFlag.load(std::memory_order_acquire)) {
            const int r = m_screen->readRawFrame(frame);
            if (r == 0) {
                if (m_pauseFlag.load(std::memory_order_acquire)) {
                    m_muxer->notifyVideoPts(frame->pts);
                    av_frame_unref(frame);
                    continue;
                }
                if (!m_muxer->writeVideoFrame(frame)) {
                    av_frame_unref(frame);
                    emit errorOccurred(tr("Video write failed: %1")
                                           .arg(m_muxer->lastError()));
                    break;
                }
                av_frame_unref(frame);
            } else if (r == AVERROR(EAGAIN)) {
                av_frame_unref(frame);
                QThread::msleep(1);
            } else {
                av_frame_unref(frame);
                emit errorOccurred(tr("Screen read error: %1").arg(ffErr(r)));
                break;
            }
        }

        av_frame_free(&frame);
        return;
    }

    AVPacket *pkt = av_packet_alloc();
    if (!pkt) {
        emit errorOccurred(tr("av_packet_alloc failed"));
        return;
    }

    while (!m_stopFlag.load(std::memory_order_acquire)) {
        int r = av_read_frame(m_screen->ctx(), pkt);
        if (r == 0) {
            if (pkt->stream_index == m_screen->videoStreamIndex()) {
                // Pause: read but discard, so gdigrab buffer does not overflow.
                if (m_pauseFlag.load(std::memory_order_acquire)) {
                    m_muxer->notifyVideoPts(pkt->pts);
                    av_packet_unref(pkt);
                    continue;
                }
                if (!m_muxer->writeVideoPacket(pkt)) {
                    av_packet_unref(pkt);
                    emit errorOccurred(tr("Video write failed: %1")
                                           .arg(m_muxer->lastError()));
                    break;
                }
            }
            av_packet_unref(pkt);
        } else if (r == AVERROR(EAGAIN)) {
            av_packet_unref(pkt);
        } else {
            av_packet_unref(pkt);
            emit errorOccurred(tr("Screen read error: %1").arg(ffErr(r)));
            break;
        }
    }

    av_packet_free(&pkt);
}

void Recorder::runAudioLoop(int capIdx, int muxerIdx)
{
    if (capIdx < 0 || capIdx >= static_cast<int>(m_audio.size())) return;
    AudioCapture *cap = m_audio[capIdx].get();
    if (!cap) return;

    qInfo().noquote() << QStringLiteral("[mic %1→muxer %2] thread started, reading from dshow...")
                             .arg(capIdx).arg(muxerIdx);

    AVPacket *pkt = av_packet_alloc();
    if (!pkt) return;

    int pktCount = 0;
    while (!m_stopFlag.load(std::memory_order_acquire)) {
        int ret = av_read_frame(cap->ctx(), pkt);
        if (ret == 0) {
            if (pkt->stream_index == cap->streamIndex()) {
                if (m_pauseFlag.load(std::memory_order_acquire)) {
                    av_packet_unref(pkt);
                    continue;
                }
                if (pktCount == 0) {
                    qInfo().noquote() << QStringLiteral(
                        "[mic %1] first packet: pts=%2 size=%3")
                        .arg(capIdx).arg(pkt->pts).arg(pkt->size);
                }
                pktCount++;
                if (!m_muxer->writeAudioPacket(muxerIdx, pkt)) {
                    av_packet_unref(pkt);
                    qWarning().noquote() << "[mic" << capIdx << "] write failed:"
                                         << m_muxer->lastError();
                    break;
                }
            }
            av_packet_unref(pkt);
        } else if (ret == AVERROR(EAGAIN)) {
            av_packet_unref(pkt);
            QThread::msleep(1);
        } else {
            av_packet_unref(pkt);
            qWarning().noquote() << "[mic" << capIdx << "] read error:" << ffErr(ret);
            break;
        }
    }

    qInfo().noquote() << QStringLiteral("[mic %1] thread exiting, processed %2 packets")
                             .arg(capIdx).arg(pktCount);
    av_packet_free(&pkt);
}

void Recorder::runWasapiLoop(int inputIndex)
{
    qInfo().noquote() << QStringLiteral("[wasapi %1] thread started").arg(inputIndex);

    AVFrame *frame = av_frame_alloc();
    if (!frame) {
        qWarning() << "[wasapi] av_frame_alloc failed";
        return;
    }

    int frameCount = 0;
    while (!m_stopFlag.load(std::memory_order_acquire)) {
        int ret = m_wasapi->readFrame(frame);
        if (ret < 0) {
            if (!m_stopFlag.load(std::memory_order_acquire))
                qWarning().noquote() << "[wasapi] readFrame error:" << ret;
            break;
        }
        if (ret == 1) {
            // requestStop() was called
            break;
        }
        if (frame->nb_samples > 0) {
            if (m_pauseFlag.load(std::memory_order_acquire)) {
                av_frame_unref(frame);
                continue;
            }
            if (frameCount == 0) {
                qInfo().noquote() << QStringLiteral(
                    "[wasapi] first frame: samples=%1 rate=%2 ch=%3")
                    .arg(frame->nb_samples)
                    .arg(frame->sample_rate)
                    .arg(frame->ch_layout.nb_channels);
            }
            frameCount++;
            if (!m_muxer->writeAudioFrame(inputIndex, frame)) {
                qWarning().noquote() << "[wasapi] writeAudioFrame failed:"
                                     << m_muxer->lastError();
                break;
            }
        }
        av_frame_unref(frame);
    }

    qInfo().noquote() << QStringLiteral("[wasapi] thread exiting, processed %1 frames")
                             .arg(frameCount);
    av_frame_free(&frame);
}

void Recorder::cleanup()
{
    // Audio/camera threads must already be stopped before this is called.
    m_muxer.reset();
    m_wasapi.reset();
    m_audio.clear();
    m_camera.reset();
    m_screen.reset();
    m_wasapiInputIndex = -1;
}

void Recorder::runCameraLoop()
{
    if (!m_camera) return;

    qInfo().noquote() << QStringLiteral("[camera] thread started, reading from dshow...");

    AVPacket *pkt = av_packet_alloc();
    if (!pkt) {
        emit errorOccurred(tr("av_packet_alloc failed (camera)"));
        return;
    }

    while (!m_stopFlag.load(std::memory_order_acquire)) {
        int r = av_read_frame(m_camera->ctx(), pkt);
        if (r == 0) {
            if (pkt->stream_index == m_camera->videoStreamIndex()) {
                if (m_pauseFlag.load(std::memory_order_acquire)) {
                    av_packet_unref(pkt);
                    continue;
                }
                if (!m_muxer->writeCameraPacket(pkt)) {
                    av_packet_unref(pkt);
                    qWarning().noquote() << "[camera] write failed:"
                                         << m_muxer->lastError();
                    break;
                }
            }
            av_packet_unref(pkt);
        } else if (r == AVERROR(EAGAIN)) {
            av_packet_unref(pkt);
            QThread::msleep(1);
        } else {
            av_packet_unref(pkt);
            qWarning().noquote() << "[camera] read error:" << ffErr(r);
            break;
        }
    }

    qInfo().noquote() << "[camera] thread exiting";
    av_packet_free(&pkt);
}
