#include "RecordingManager.h"

#include <QDateTime>
#include <QDebug>
#include <QDir>
#include <QSettings>
#include <QStandardPaths>
#include <QJSEngine>

#include "recording/Recorder.h"

namespace {
// Read settings directly from QSettings rather than depending on the QML
// SettingsManager singleton. This keeps RecordingManager self-contained
// and avoids tricky singleton-lookup paths.
QString readOutputDir()
{
    QSettings s(QStringLiteral("FlowRec"), QStringLiteral("FlowRecClient"));
    return s.value(QStringLiteral("recording/outputDir"),
                   QStandardPaths::writableLocation(QStandardPaths::MoviesLocation))
            .toString();
}

QString readVideoFormat()
{
    QSettings s(QStringLiteral("FlowRec"), QStringLiteral("FlowRecClient"));
    const QString v = s.value(QStringLiteral("recording/videoFormat"),
                              QStringLiteral("mp4")).toString();
    return (v == QLatin1String("mkv")) ? v : QStringLiteral("mp4");
}
}  // namespace

RecordingManager *RecordingManager::create(QQmlEngine *engine, QJSEngine *scriptEngine)
{
    Q_UNUSED(engine)
    Q_UNUSED(scriptEngine)
    return new RecordingManager();
}

RecordingManager::RecordingManager(QObject *parent)
    : QObject(parent)
{
    qRegisterMetaType<RecordingParams>("RecordingParams");

    m_worker = new QThread(this);
    m_worker->setObjectName(QStringLiteral("flowrec-recorder"));

    m_recorder = new Recorder;
    m_recorder->moveToThread(m_worker);

    connect(this, &RecordingManager::startRequested,
            m_recorder, &Recorder::start,
            Qt::QueuedConnection);

    connect(m_recorder, &Recorder::started,
            this, &RecordingManager::onWorkerStarted, Qt::QueuedConnection);
    connect(m_recorder, &Recorder::stopped,
            this, &RecordingManager::onWorkerStopped, Qt::QueuedConnection);
    connect(m_recorder, &Recorder::errorOccurred,
            this, &RecordingManager::onWorkerError, Qt::QueuedConnection);
    connect(m_recorder, &Recorder::warningOccurred,
            this, &RecordingManager::recordingWarning, Qt::QueuedConnection);

    connect(m_worker, &QThread::finished,
            m_recorder, &QObject::deleteLater);

    m_worker->start();
}

RecordingManager::~RecordingManager()
{
    if (m_recorder) {
        m_recorder->requestStop();
    }
    if (m_worker) {
        m_worker->quit();
        m_worker->wait();
    }
}

// ── QML entry points ────────────────────────────────────────────────────────

void RecordingManager::startRecording(int width, int height, int fps,
                                      bool captureSystemAudio,
                                      bool captureMicrophone,
                                      const QString &microphoneDevice,
                                      int videoSourceMode,
                                      const QString &cameraDevice)
{
    // Delegate to the extended entry in Desktop mode. Keeps the old QML
    // invocations working unchanged.
    startRecordingEx(width, height, fps,
                     captureSystemAudio, captureMicrophone, microphoneDevice,
                     videoSourceMode, cameraDevice,
                     /*captureMode=*/ 0,
                     0, 0, 0, 0,
                     QString(),
                     /*screenCaptureBackend=*/ 0);
}

void RecordingManager::startRecordingEx(int width, int height, int fps,
                                        bool captureSystemAudio,
                                        bool captureMicrophone,
                                        const QString &microphoneDevice,
                                        int videoSourceMode,
                                        const QString &cameraDevice,
                                        int captureMode,
                                        int regionX, int regionY,
                                        int regionW, int regionH,
                                        const QString &windowTitle,
                                        int screenCaptureBackend)
{
    if (m_isRecording || m_isBusy) {
        return;
    }
    setErrorMessage(QString());
    setIsBusy(true);

    const QString format = readVideoFormat();
    m_pendingOutputPath = buildOutputPath(format);

    RecordingParams base;
    base.outputFile = m_pendingOutputPath;
    base.containerFormat = format;
    base.width  = width;
    base.height = height;
    base.fps    = fps;
    base.microphoneDevice = captureMicrophone ? microphoneDevice : QString();
    base.videoSourceMode = static_cast<VideoSourceMode>(videoSourceMode);
    base.cameraDevice = cameraDevice;

    base.captureSystemAudio = captureSystemAudio;

    // Region / Window extensions.
    base.captureMode = static_cast<CaptureMode>(captureMode);
    base.regionX = regionX;
    base.regionY = regionY;
    base.regionW = regionW;
    base.regionH = regionH;
    base.windowTitle = windowTitle;
    base.screenCaptureBackend = screenCaptureBackend == 1
        ? CaptureBackend::Dxgi
        : CaptureBackend::Gdi;

    // Region mode must keep output size == region size so the gdigrab offset
    // + video_size parameters match the Muxer's target rectangle. Force it
    // here so the caller can simply pass 0 for width/height if desired.
    if (base.captureMode == CaptureMode::Region
        && base.regionW > 0 && base.regionH > 0) {
        base.width  = base.regionW & ~1;
        base.height = base.regionH & ~1;
    }
    // Window mode: unknown size up front; let Recorder fill it from the
    // actual window rect discovered at gdigrab open time.
    if (base.captureMode == CaptureMode::Window) {
        base.width  = 0;
        base.height = 0;
    }

    emit startRequested(base);
}

void RecordingManager::stopRecording()
{
    if (!m_isRecording || m_isBusy) {
        return;
    }
    setIsBusy(true);
    setIsPaused(false);
    if (m_recorder) {
        m_recorder->requestStop();
    }
}

void RecordingManager::pauseRecording()
{
    if (!m_isRecording || m_isPaused) return;
    if (m_recorder) m_recorder->setPaused(true);
    setIsPaused(true);
}

void RecordingManager::resumeRecording()
{
    if (!m_isRecording || !m_isPaused) return;
    if (m_recorder) m_recorder->setPaused(false);
    setIsPaused(false);
}

// ── Worker callbacks ────────────────────────────────────────────────────────

void RecordingManager::onWorkerStarted()
{
    setLastOutputFile(m_pendingOutputPath);
    setIsRecording(true);
    setIsBusy(false);
    emit recordingStarted();
}

void RecordingManager::onWorkerStopped()
{
    setIsRecording(false);
    setIsPaused(false);
    setIsBusy(false);
    emit recordingStopped();
}

void RecordingManager::onWorkerError(QString msg)
{
    setErrorMessage(msg);
    setIsRecording(false);
    setIsPaused(false);
    setIsBusy(false);
    emit recordingError(msg);
}

// ── Helpers ─────────────────────────────────────────────────────────────────

QString RecordingManager::buildOutputPath(const QString &format) const
{
    const QString dir = readOutputDir();
    QDir().mkpath(dir);
    const QString ts = QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd_HH-mm-ss"));
    const QString ext = format.isEmpty() ? QStringLiteral("mp4") : format;
    return dir + QStringLiteral("/FlowRec_") + ts + QStringLiteral(".") + ext;
}

void RecordingManager::setIsRecording(bool v)
{
    if (m_isRecording == v) return;
    m_isRecording = v;
    emit isRecordingChanged();
}

void RecordingManager::setIsPaused(bool v)
{
    if (m_isPaused == v) return;
    m_isPaused = v;
    emit isPausedChanged();
}

void RecordingManager::setIsBusy(bool v)
{
    if (m_isBusy == v) return;
    m_isBusy = v;
    emit isBusyChanged();
}

void RecordingManager::setLastOutputFile(const QString &v)
{
    if (m_lastOutputFile == v) return;
    m_lastOutputFile = v;
    emit lastOutputFileChanged();
}

void RecordingManager::setErrorMessage(const QString &v)
{
    if (m_errorMessage == v) return;
    m_errorMessage = v;
    emit errorMessageChanged();
}
