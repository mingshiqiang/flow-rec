#pragma once

#include <QString>
#include <atomic>

extern "C" {
#include <libavutil/channel_layout.h>
#include <libavutil/frame.h>
#include <libavutil/samplefmt.h>
}

// Forward-declare COM types so the header doesn't pull in <windows.h>.
struct IAudioClient;
struct IAudioCaptureClient;
struct IAudioRenderClient;
struct IMMDevice;

// Captures system audio output via WASAPI loopback. No "Stereo Mix" required;
// works on every modern Windows 10/11 machine out of the box.
//
// Usage:
//   WasapiCapture cap;
//   cap.open();                       // opens default render endpoint
//   while (running) {
//       AVFrame *f = av_frame_alloc();
//       int r = cap.readFrame(f);     // blocks until data is available
//       if (r == 0) { /* process f */ }
//       av_frame_free(&f);
//   }
//   cap.requestStop();
//   cap.close();
class WasapiCapture
{
public:
    WasapiCapture() = default;
    ~WasapiCapture();

    // Open the default audio render endpoint in loopback mode. Also starts a
    // silent render stream so the loopback capture receives data even when
    // nothing is playing.  Must be called from the thread that will later
    // call readFrame() (COM apartment affinity).
    bool open();
    void close();

    // Signal the capture to stop. Wakes readFrame() so the calling thread
    // can exit promptly.
    void requestStop();

    // Block until at least one audio packet is available, then copy the PCM
    // data into `frame`. The frame's format/rate/layout will match the
    // accessors below.
    //
    // Returns:
    //   0              success (frame filled)
    //   AVERROR(EAGAIN) timeout, no data yet — caller should retry
    //   < 0            fatal error
    int readFrame(AVFrame *frame);

    int sampleRate()                    const { return m_sampleRate; }
    int channels()                      const { return m_channels; }
    AVSampleFormat sampleFormat()       const { return m_sampleFmt; }
    const AVChannelLayout &channelLayout() const { return m_chLayout; }

    QString lastError() const { return m_err; }

private:
    // Loopback capture client
    IAudioClient        *m_captureClient  = nullptr;
    IAudioCaptureClient *m_captureSink    = nullptr;

    // Silent render stream (keeps loopback alive when desktop is silent)
    IAudioClient        *m_renderClient   = nullptr;
    IAudioRenderClient  *m_renderSrc      = nullptr;

    IMMDevice           *m_device         = nullptr;
    void                *m_event          = nullptr;   // HANDLE

    int            m_sampleRate = 0;
    int            m_channels   = 0;
    AVSampleFormat m_sampleFmt  = AV_SAMPLE_FMT_NONE;
    AVChannelLayout m_chLayout  { };

    // Number of bytes per single sample across all channels (e.g. 8 for
    // float32 stereo).
    int m_frameSize = 0;

    std::atomic<bool> m_stop { false };
    bool m_opened = false;

    QString m_err;
};
