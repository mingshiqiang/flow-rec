#include "WasapiCapture.h"

#include <QDebug>

// Windows headers — order matters: windows.h must come before mmdeviceapi.h.
#include <windows.h>
#include <mmdeviceapi.h>
#include <audioclient.h>
#include <functiondiscoverykeys_devpkey.h>

extern "C" {
#include <libavutil/error.h>
#include <libavutil/mem.h>
}

// ── Helpers ──────────────────────────────────────────────────────────────────

namespace {

// Reference-time units per second (100 ns).
constexpr REFERENCE_TIME kReftimesPerSec = 10'000'000LL;

// Buffer duration requested for both capture and render clients (200 ms).
constexpr REFERENCE_TIME kBufferDuration = kReftimesPerSec / 5;

template<typename T>
void safeRelease(T *&p) { if (p) { p->Release(); p = nullptr; } }

AVSampleFormat waveFormatToAV(const WAVEFORMATEX *wfx)
{
    if (wfx->wFormatTag == WAVE_FORMAT_IEEE_FLOAT ||
        (wfx->wFormatTag == WAVE_FORMAT_EXTENSIBLE &&
         reinterpret_cast<const WAVEFORMATEXTENSIBLE *>(wfx)->SubFormat == KSDATAFORMAT_SUBTYPE_IEEE_FLOAT))
    {
        return (wfx->wBitsPerSample == 32) ? AV_SAMPLE_FMT_FLT : AV_SAMPLE_FMT_DBL;
    }
    if (wfx->wFormatTag == WAVE_FORMAT_PCM ||
        (wfx->wFormatTag == WAVE_FORMAT_EXTENSIBLE &&
         reinterpret_cast<const WAVEFORMATEXTENSIBLE *>(wfx)->SubFormat == KSDATAFORMAT_SUBTYPE_PCM))
    {
        switch (wfx->wBitsPerSample) {
        case 16: return AV_SAMPLE_FMT_S16;
        case 32: return AV_SAMPLE_FMT_S32;
        default: break;
        }
    }
    return AV_SAMPLE_FMT_NONE;
}

} // namespace

// ── Lifecycle ────────────────────────────────────────────────────────────────

WasapiCapture::~WasapiCapture()
{
    close();
}

bool WasapiCapture::open()
{
    if (m_opened) return true;
    m_stop.store(false);

    HRESULT hr;

    // COM — use MTA; safe even if already initialised on this thread.
    hr = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    if (FAILED(hr) && hr != RPC_E_CHANGED_MODE) {
        m_err = QStringLiteral("CoInitializeEx failed: 0x%1").arg(hr, 0, 16);
        return false;
    }

    // ── Get default audio output device ──────────────────────────────────
    IMMDeviceEnumerator *enumerator = nullptr;
    hr = CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr,
                          CLSCTX_ALL, __uuidof(IMMDeviceEnumerator),
                          reinterpret_cast<void **>(&enumerator));
    if (FAILED(hr)) {
        m_err = QStringLiteral("CoCreateInstance(MMDeviceEnumerator) failed: 0x%1").arg(hr, 0, 16);
        return false;
    }

    hr = enumerator->GetDefaultAudioEndpoint(eRender, eConsole, &m_device);
    enumerator->Release();
    if (FAILED(hr)) {
        m_err = QStringLiteral("GetDefaultAudioEndpoint failed: 0x%1").arg(hr, 0, 16);
        return false;
    }

    // ── Activate loopback capture client ─────────────────────────────────
    hr = m_device->Activate(__uuidof(IAudioClient), CLSCTX_ALL,
                            nullptr, reinterpret_cast<void **>(&m_captureClient));
    if (FAILED(hr)) {
        m_err = QStringLiteral("Activate capture IAudioClient failed: 0x%1").arg(hr, 0, 16);
        close();
        return false;
    }

    WAVEFORMATEX *mixFmt = nullptr;
    hr = m_captureClient->GetMixFormat(&mixFmt);
    if (FAILED(hr)) {
        m_err = QStringLiteral("GetMixFormat failed: 0x%1").arg(hr, 0, 16);
        close();
        return false;
    }

    // Store format metadata.
    m_sampleRate = static_cast<int>(mixFmt->nSamplesPerSec);
    m_channels   = static_cast<int>(mixFmt->nChannels);
    m_sampleFmt  = waveFormatToAV(mixFmt);
    m_frameSize  = static_cast<int>(mixFmt->nBlockAlign);

    av_channel_layout_uninit(&m_chLayout);
    av_channel_layout_default(&m_chLayout, m_channels);

    if (m_sampleFmt == AV_SAMPLE_FMT_NONE) {
        m_err = QStringLiteral("Unsupported WASAPI sample format (tag=%1 bits=%2)")
                    .arg(mixFmt->wFormatTag).arg(mixFmt->wBitsPerSample);
        CoTaskMemFree(mixFmt);
        close();
        return false;
    }

    // Event-driven capture.
    m_event = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    if (!m_event) {
        m_err = QStringLiteral("CreateEvent failed");
        CoTaskMemFree(mixFmt);
        close();
        return false;
    }

    hr = m_captureClient->Initialize(
        AUDCLNT_SHAREMODE_SHARED,
        AUDCLNT_STREAMFLAGS_LOOPBACK | AUDCLNT_STREAMFLAGS_EVENTCALLBACK,
        kBufferDuration, 0, mixFmt, nullptr);
    if (FAILED(hr)) {
        m_err = QStringLiteral("Capture Initialize failed: 0x%1").arg(hr, 0, 16);
        CoTaskMemFree(mixFmt);
        close();
        return false;
    }

    hr = m_captureClient->SetEventHandle(static_cast<HANDLE>(m_event));
    if (FAILED(hr)) {
        m_err = QStringLiteral("SetEventHandle failed: 0x%1").arg(hr, 0, 16);
        CoTaskMemFree(mixFmt);
        close();
        return false;
    }

    hr = m_captureClient->GetService(__uuidof(IAudioCaptureClient),
                                     reinterpret_cast<void **>(&m_captureSink));
    if (FAILED(hr)) {
        m_err = QStringLiteral("GetService(IAudioCaptureClient) failed: 0x%1").arg(hr, 0, 16);
        CoTaskMemFree(mixFmt);
        close();
        return false;
    }

    // ── Silent render stream (keeps loopback alive) ──────────────────────
    hr = m_device->Activate(__uuidof(IAudioClient), CLSCTX_ALL,
                            nullptr, reinterpret_cast<void **>(&m_renderClient));
    if (FAILED(hr)) {
        m_err = QStringLiteral("Activate render IAudioClient failed: 0x%1").arg(hr, 0, 16);
        CoTaskMemFree(mixFmt);
        close();
        return false;
    }

    hr = m_renderClient->Initialize(AUDCLNT_SHAREMODE_SHARED, 0,
                                    kBufferDuration, 0, mixFmt, nullptr);
    if (FAILED(hr)) {
        m_err = QStringLiteral("Render Initialize failed: 0x%1").arg(hr, 0, 16);
        CoTaskMemFree(mixFmt);
        close();
        return false;
    }

    hr = m_renderClient->GetService(__uuidof(IAudioRenderClient),
                                    reinterpret_cast<void **>(&m_renderSrc));
    if (FAILED(hr)) {
        m_err = QStringLiteral("GetService(IAudioRenderClient) failed: 0x%1").arg(hr, 0, 16);
        CoTaskMemFree(mixFmt);
        close();
        return false;
    }

    // Fill the render buffer with silence and start both streams.
    UINT32 renderBufSize = 0;
    m_renderClient->GetBufferSize(&renderBufSize);
    BYTE *silenceBuf = nullptr;
    hr = m_renderSrc->GetBuffer(renderBufSize, &silenceBuf);
    if (SUCCEEDED(hr)) {
        m_renderSrc->ReleaseBuffer(renderBufSize, AUDCLNT_BUFFERFLAGS_SILENT);
    }
    m_renderClient->Start();
    m_captureClient->Start();

    CoTaskMemFree(mixFmt);

    qInfo().noquote() << QStringLiteral(
        "[WasapiCapture] opened: rate=%1 ch=%2 fmt=%3 frameSize=%4")
        .arg(m_sampleRate).arg(m_channels)
        .arg(QString::fromLatin1(av_get_sample_fmt_name(m_sampleFmt)))
        .arg(m_frameSize);

    m_opened = true;
    return true;
}

void WasapiCapture::close()
{
    if (m_captureClient) m_captureClient->Stop();
    if (m_renderClient)  m_renderClient->Stop();

    safeRelease(m_captureSink);
    safeRelease(m_captureClient);
    safeRelease(m_renderSrc);
    safeRelease(m_renderClient);
    safeRelease(m_device);

    if (m_event) {
        CloseHandle(static_cast<HANDLE>(m_event));
        m_event = nullptr;
    }

    av_channel_layout_uninit(&m_chLayout);
    m_sampleRate = 0;
    m_channels   = 0;
    m_sampleFmt  = AV_SAMPLE_FMT_NONE;
    m_frameSize  = 0;
    m_opened     = false;
}

void WasapiCapture::requestStop()
{
    m_stop.store(true, std::memory_order_release);
    // Wake up WaitForSingleObject inside readFrame.
    if (m_event) {
        SetEvent(static_cast<HANDLE>(m_event));
    }
}

// ── Read one frame ──────────────────────────────────────────────────────────

int WasapiCapture::readFrame(AVFrame *frame)
{
    if (!m_opened || !frame) return AVERROR(EINVAL);

    // Keep feeding the silent render stream so loopback never starves.
    {
        UINT32 padding = 0;
        if (SUCCEEDED(m_renderClient->GetCurrentPadding(&padding))) {
            UINT32 bufSize = 0;
            m_renderClient->GetBufferSize(&bufSize);
            UINT32 avail = bufSize - padding;
            if (avail > 0) {
                BYTE *buf = nullptr;
                if (SUCCEEDED(m_renderSrc->GetBuffer(avail, &buf))) {
                    m_renderSrc->ReleaseBuffer(avail, AUDCLNT_BUFFERFLAGS_SILENT);
                }
            }
        }
    }

    // Wait for capture data.
    while (!m_stop.load(std::memory_order_acquire)) {
        DWORD waitResult = WaitForSingleObject(static_cast<HANDLE>(m_event), 200);
        if (m_stop.load(std::memory_order_acquire)) {
            return AVERROR_EOF;
        }

        if (waitResult == WAIT_TIMEOUT) {
            continue;  // retry
        }

        UINT32 packetLength = 0;
        HRESULT hr = m_captureSink->GetNextPacketSize(&packetLength);
        if (FAILED(hr)) {
            m_err = QStringLiteral("GetNextPacketSize failed: 0x%1").arg(hr, 0, 16);
            return AVERROR_EXTERNAL;
        }

        while (packetLength > 0) {
            BYTE *data = nullptr;
            UINT32 numFrames = 0;
            DWORD flags = 0;

            hr = m_captureSink->GetBuffer(&data, &numFrames, &flags, nullptr, nullptr);
            if (FAILED(hr)) {
                m_err = QStringLiteral("GetBuffer failed: 0x%1").arg(hr, 0, 16);
                return AVERROR_EXTERNAL;
            }

            if (numFrames > 0) {
                // Fill the AVFrame.
                frame->format      = m_sampleFmt;
                frame->sample_rate = m_sampleRate;
                frame->nb_samples  = static_cast<int>(numFrames);
                av_channel_layout_copy(&frame->ch_layout, &m_chLayout);

                int ret = av_frame_get_buffer(frame, 0);
                if (ret < 0) {
                    m_captureSink->ReleaseBuffer(numFrames);
                    m_err = QStringLiteral("av_frame_get_buffer failed");
                    return ret;
                }

                if (flags & AUDCLNT_BUFFERFLAGS_SILENT) {
                    // Zero-fill for silence.
                    av_samples_set_silence(frame->data, 0,
                                           frame->nb_samples, m_channels, m_sampleFmt);
                } else {
                    // Copy interleaved PCM data into frame->data[0].
                    memcpy(frame->data[0], data,
                           static_cast<size_t>(numFrames) * m_frameSize);
                }

                m_captureSink->ReleaseBuffer(numFrames);
                return 0;  // success
            }

            m_captureSink->ReleaseBuffer(numFrames);
            hr = m_captureSink->GetNextPacketSize(&packetLength);
            if (FAILED(hr)) break;
        }
        // No usable frames in this round — loop back and wait again.
    }

    return AVERROR_EOF;
}
