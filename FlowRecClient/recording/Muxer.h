#pragma once

#include <QList>
#include <QMutex>
#include <QString>

#include <vector>

#include "FFmpegUtils.h"

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavfilter/avfilter.h>
#include <libavfilter/buffersink.h>
#include <libavfilter/buffersrc.h>
#include <libavutil/audio_fifo.h>
#include <libavutil/channel_layout.h>
#include <libavutil/pixfmt.h>
#include <libavutil/samplefmt.h>
#include <libswresample/swresample.h>
#include <libswscale/swscale.h>
}

// Per-source audio input description. AVChannelLayout holds an owned pointer
// in the mask/map fields, so we must override the copy/move operators to use
// av_channel_layout_copy rather than letting the compiler do a bitwise copy
// (which would leak/double-free the channel mapping data).
struct AudioInputDesc
{
    int sampleRate = 0;
    AVSampleFormat sampleFmt = AV_SAMPLE_FMT_NONE;
    AVChannelLayout chLayout { };
    AVRational streamTimeBase { 0, 1 };  // dshow input stream time_base
    AVCodecID codecId = AV_CODEC_ID_NONE; // actual codec from dshow stream
    bool needsDecoder = true;  // false for WASAPI (raw PCM frames)

    AudioInputDesc() = default;

    AudioInputDesc(const AudioInputDesc &other)
        : sampleRate(other.sampleRate), sampleFmt(other.sampleFmt),
          streamTimeBase(other.streamTimeBase), codecId(other.codecId),
          needsDecoder(other.needsDecoder)
    {
        av_channel_layout_copy(&chLayout, &other.chLayout);
    }

    AudioInputDesc &operator=(const AudioInputDesc &other)
    {
        if (this == &other) return *this;
        sampleRate = other.sampleRate;
        sampleFmt  = other.sampleFmt;
        streamTimeBase = other.streamTimeBase;
        codecId = other.codecId;
        needsDecoder = other.needsDecoder;
        av_channel_layout_uninit(&chLayout);
        av_channel_layout_copy(&chLayout, &other.chLayout);
        return *this;
    }

    ~AudioInputDesc()
    {
        av_channel_layout_uninit(&chLayout);
    }
};

// Owns the output container + encoders. Accepts raw packets from the capture
// classes and transcodes them on the fly.
//
// Audio handling:
//   - 0 inputs: video-only.
//   - 1 input : passes through a single buffersrc into the AAC encoder.
//   - 2 inputs: routes both through libavfilter's amix to produce one blended
//               stream, then into AAC.
//
// Output container is chosen by extension/format string: "mp4" or "mkv".
class Muxer
{
public:
    Muxer() = default;
    ~Muxer();

    // Minimum viable flag set. hwAccel enables h264_nvenc/qsv/amf if found.
    struct Options {
        QString outputPath;            // full path incl. extension
        QString containerFormat;       // "mp4" or "mkv"
        int targetW = 0;
        int targetH = 0;
        int targetFps = 0;
        int sourceW = 0;
        int sourceH = 0;
        AVPixelFormat sourcePix = AV_PIX_FMT_BGRA;   // informational; BMP decoder uses its own
        AVRational sourceVideoTimeBase { 0, 1 };        // gdigrab input stream time_base
        bool rawVideoInput = false;     // true for DXGI BGRA frames, false for gdigrab BMP packets

        // Camera / PiP support.
        int videoSourceMode = 0;       // 0=ScreenOnly, 1=CameraOnly, 2=PiP
        int cameraSourceW = 0;
        int cameraSourceH = 0;
        AVPixelFormat cameraSourcePix = AV_PIX_FMT_YUV420P;
        AVCodecID cameraCodecId = AV_CODEC_ID_NONE;
        AVRational cameraTimeBase { 0, 1 };
        int pipW = 0;                  // PiP overlay width  (0 = auto)
        int pipH = 0;                  // PiP overlay height (0 = auto)
        int pipCorner = 0;             // 0=BR, 1=TR, 2=BL, 3=TL

        // 0, 1, or 2 entries. Index 0 is always the "primary" (system audio
        // typically); index 1 is the secondary (microphone typically). Both
        // are mixed equally.
        QList<AudioInputDesc> audioInputs;
    };

    bool open(const Options &opts);

    bool writeVideoPacket(AVPacket *pkt);
    bool writeVideoFrame(AVFrame *frame);
    // inputIndex is 0 for the first AudioInputDesc, 1 for the second, etc.
    bool writeAudioPacket(int inputIndex, AVPacket *pkt);
    // Accept a raw decoded PCM frame directly (used by WASAPI loopback
    // inputs that do not need an FFmpeg decoder step).
    bool writeAudioFrame(int inputIndex, AVFrame *frame);

    // Accept a raw camera packet in PiP mode. Decodes + scales it into an
    // internal buffer that writeVideoPacket overlays onto the next screen
    // frame.  Thread-safe (acquires m_cameraMutex).
    bool writeCameraPacket(AVPacket *pkt);

    // Drain encoders and write the container trailer. Idempotent.
    void flushAndClose();

    // Pause PTS compensation: call from Recorder when toggling pause.
    void setPaused(bool paused);
    // Called by Recorder during pause to keep m_lastRawVideoPts up to date
    // without writing the frame.
    void notifyVideoPts(int64_t rawPts);

    QString lastError() const { return m_err; }

private:
    bool openVideoDecoder();
    bool openVideoEncoder();
    bool openVideoScaler();

    // Camera support (CameraOnly / PiP)
    bool openCameraDecoder();
    bool openCameraScaler();
    void overlayCameraOnYuv();          // PiP composite

    bool openAudioDecoder(int index, const AudioInputDesc &desc);
    bool openAudioEncoder();
    bool buildAudioFilterGraph();

    // Flow audio frames from a decoded AVFrame into the filter graph source.
    bool feedAudioFilter(int index, AVFrame *frame);
    // Drain buffersink → FIFO-less direct encode (frames already come out at
    // the correct sample format/layout/rate because amix matches the sink).
    bool pumpFilterSink();

    bool encodeVideoFrame(AVFrame *frame);
    bool encodeAudioFrame(AVFrame *frame);

    // Output
    AVFormatOutputPtr m_out;
    AVStream *m_vStream = nullptr;
    AVStream *m_aStream = nullptr;

    // Encoders
    AVCodecCtxPtr m_vEnc;
    AVCodecCtxPtr m_aEnc;

    // Video decoder (BMP for gdigrab)
    AVCodecCtxPtr m_vDec;

    // Per-source audio decoders + filter graph buffer sources
    struct AudioInputState {
        AudioInputDesc desc;
        AVCodecCtxPtr decoder;
        AVFilterContext *bufferSrc = nullptr;   // owned by m_filterGraph
        int64_t firstPts = AV_NOPTS_VALUE;      // used to normalize PTS to zero
        int64_t sampleCount = 0;                // running sample count (WASAPI inputs)
        // Pause PTS compensation (per audio input, DirectShow only).
        int64_t lastRawPts      = AV_NOPTS_VALUE;
        int64_t pauseSnapshot   = AV_NOPTS_VALUE;
        bool    pendingResume   = false;
        int64_t pauseOffset     = 0;  // cumulative, in source timebase
    };
    std::vector<AudioInputState> m_audioInputs;
    AVFilterGraph *m_filterGraph = nullptr;
    AVFilterContext *m_filterSink = nullptr;

    // Video scaler
    SwsCtxPtr m_sws;
    AVFramePtr m_yuvFrame;

    // Camera decoder + scaler (CameraOnly / PiP)
    AVCodecCtxPtr m_camDec;
    SwsCtxPtr m_camSws;
    AVFramePtr m_camYuvFrame;            // latest decoded + scaled camera frame
    QMutex m_cameraMutex;                // guards m_camYuvFrame in PiP mode
    bool m_hasCameraFrame = false;

    // Target state
    Options m_opts;
    // First video packet PTS used as the zero point for the video timeline.
    // gdigrab timestamps are monotonic and proportional to real time, so
    // subtracting this offset gives us a zero-based PTS stream that stays in
    // sync with the similarly-normalized audio timeline.
    int64_t m_videoStartPts = AV_NOPTS_VALUE;
    int64_t m_videoFrameCount = 0;
    // Last PTS written to encoder, in the encoder's time_base (1/fps).
    int64_t m_lastVideoPts = -1;

    // Pause PTS compensation.
    // When pausing we snapshot the last-known raw PTS. On resume the first
    // arriving frame has a newer PTS; the gap is added to a cumulative
    // offset so output PTS stays contiguous.
    bool m_paused = false;
    // -- video
    int64_t m_lastRawVideoPts      = AV_NOPTS_VALUE;
    int64_t m_pauseVideoSnapshot   = AV_NOPTS_VALUE;
    bool    m_pendingVideoResume   = false;
    int64_t m_videoPauseOffset     = 0;   // cumulative, in source timebase
    // -- camera-only
    int64_t m_lastRawCameraPts     = AV_NOPTS_VALUE;
    int64_t m_pauseCameraSnapshot  = AV_NOPTS_VALUE;
    bool    m_pendingCameraResume  = false;
    int64_t m_cameraPauseOffset    = 0;

    bool m_headerWritten = false;
    bool m_closed = false;
    bool m_hasAudio = false;

    // Guards av_interleaved_write_frame and flushAndClose. Encoding happens
    // without holding the lock; only the actual container write is serialized.
    // This lets the audio and video threads encode in parallel.
    QMutex m_writeMutex;

    // Serializes access to the shared audio filter graph + AAC encoder, since
    // multiple audio threads (one per input) push into the same graph.
    QMutex m_audioMutex;

    QString m_err;
};
