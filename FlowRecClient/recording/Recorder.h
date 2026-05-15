#pragma once

#include <QObject>
#include <QString>
#include <QThread>

#include <atomic>
#include <memory>
#include <vector>

class Muxer;
class ScreenCapture;
class AudioCapture;
class WasapiCapture;

// Video source mode for the recording session.
enum class VideoSourceMode { ScreenOnly = 0, CameraOnly = 1, PiP = 2 };

// What the screen input should capture.
//   Desktop: whole virtual screen (default)
//   Region : a user-selected rectangle of the desktop
//   Window : a specific top-level window by title
enum class CaptureMode { Desktop = 0, Region = 1, Window = 2 };

// Screen capture backend.
//   Gdi : FFmpeg gdigrab
//   Dxgi: Windows Desktop Duplication API
enum class CaptureBackend { Gdi = 0, Dxgi = 1 };

// Parameters for a single recording session. Grouped into a value type so
// cross-thread signals stay manageable.
struct RecordingParams
{
    QString outputFile;       // full path incl. extension
    QString containerFormat;  // "mp4" or "mkv"

    int width = 0;
    int height = 0;
    int fps = 0;

    // System audio captured via WASAPI loopback (no device name needed).
    bool captureSystemAudio = false;
    // Microphone via DirectShow (empty = not captured).
    QString microphoneDevice;

    // Camera / PiP support.
    VideoSourceMode videoSourceMode = VideoSourceMode::ScreenOnly;
    QString cameraDevice;     // dshow video device name (empty = none)
    int pipWidth  = 0;        // PiP overlay width  (0 = auto = targetW / 4)
    int pipHeight = 0;        // PiP overlay height (0 = auto, keep aspect)
    int pipCorner = 0;        // 0=bottom-right, 1=top-right, 2=bottom-left, 3=top-left

    // What the screen input should capture.
    CaptureMode captureMode = CaptureMode::Desktop;
    // Region mode rectangle (in virtual desktop coordinates, px).
    int regionX = 0;
    int regionY = 0;
    int regionW = 0;
    int regionH = 0;
    // Window mode target title (matched by gdigrab "title=").
    QString windowTitle;
    CaptureBackend screenCaptureBackend = CaptureBackend::Gdi;
};
Q_DECLARE_METATYPE(RecordingParams)

// Owns the FFmpeg capture+encode pipeline. Moved onto a dedicated worker
// QThread (the "video thread") by RecordingManager. A second worker
// ("audio thread") is spawned internally so audio capture and encoding do
// not compete with screen capture for CPU time.
//
// Thread model:
//   video thread  : ScreenCapture → Muxer::writeVideoPacket  (blocks on gdigrab)
//   audio thread  : AudioCapture  → Muxer::writeAudioPacket  (one per input)
//
// Muxer owns the mutex that serializes av_interleaved_write_frame; encoding
// itself happens without the lock held so both threads stay busy in parallel.
class CameraCapture;

class Recorder : public QObject
{
    Q_OBJECT

public:
    explicit Recorder(QObject *parent = nullptr);
    ~Recorder() override;

    void requestStop() { m_stopFlag.store(true, std::memory_order_release); }
    void setPaused(bool p);
    bool isPaused() const  { return m_pauseFlag.load(std::memory_order_acquire); }

public slots:
    // Queued-connection entry point; runs the whole session and returns.
    void start(RecordingParams params);

signals:
    void started();
    void stopped();
    void errorOccurred(QString msg);
    void warningOccurred(QString msg);

private:
    // Video thread body.
    void runVideoLoop();
    // Camera thread body (PiP mode: reads camera frames into Muxer cache).
    void runCameraLoop();
    // WASAPI loopback audio thread body (system audio).
    void runWasapiLoop(int inputIndex);
    // DirectShow audio thread body (microphone, one instance per input).
    // capIdx indexes m_audio[]; muxerIdx indexes Muxer audio inputs.
    void runAudioLoop(int capIdx, int muxerIdx);

    void cleanup();

    std::atomic<bool> m_stopFlag  { false };
    std::atomic<bool> m_pauseFlag { false };
    VideoSourceMode m_videoSourceMode = VideoSourceMode::ScreenOnly;

    std::unique_ptr<ScreenCapture> m_screen;
    std::unique_ptr<CameraCapture> m_camera;
    std::unique_ptr<WasapiCapture> m_wasapi;
    std::vector<std::unique_ptr<AudioCapture>> m_audio;
    std::unique_ptr<Muxer> m_muxer;

    int m_wasapiInputIndex = -1;  // Muxer audio input index for WASAPI

    // One QThread per audio input. Each simply calls runAudioLoop(i).
    std::vector<std::unique_ptr<QThread>> m_audioThreads;
    // Camera capture thread (PiP mode).
    std::unique_ptr<QThread> m_cameraThread;
};
