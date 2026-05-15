#include "SettingsManager.h"

#include <QCoreApplication>
#include <QDir>
#include <QQmlEngine>
#include <QStandardPaths>
#include <QUrl>

#include "recording/AudioCapture.h"
#include "recording/CameraCapture.h"

namespace {
constexpr auto kOutputDir         = "recording/outputDir";
constexpr auto kVideoFormat       = "recording/videoFormat";
constexpr auto kThemeMode         = "appearance/themeMode";
constexpr auto kCaptureSystemAudio = "recording/captureSystemAudio";
constexpr auto kCaptureMicrophone  = "recording/captureMicrophone";
constexpr auto kMicrophoneDevice   = "recording/microphoneDevice";
constexpr auto kCameraDevice       = "recording/cameraDevice";
constexpr auto kCaptureWidth       = "recording/captureWidth";
constexpr auto kCaptureHeight      = "recording/captureHeight";
constexpr auto kFps                = "recording/fps";
constexpr auto kVideoSourceMode    = "recording/videoSourceMode";
constexpr auto kCaptureCamera      = "recording/captureCamera";
constexpr auto kScreenCaptureBackend = "recording/screenCaptureBackend";
constexpr auto kStartStopShortcut = "shortcuts/startStop";
constexpr auto kPauseShortcut     = "shortcuts/pause";
}

SettingsManager *SettingsManager::create(QQmlEngine *engine, QJSEngine *)
{
    Q_UNUSED(engine)
    return new SettingsManager();
}

SettingsManager::SettingsManager(QObject *parent)
    : QObject(parent)
    , m_store(QStringLiteral("FlowRec"), QStringLiteral("FlowRecClient"))
{
    load();
}

void SettingsManager::load()
{
    m_outputDir = m_store.value(kOutputDir, defaultVideoDir()).toString();
    m_videoFormat = m_store.value(kVideoFormat, QStringLiteral("mp4")).toString();
    m_themeMode  = m_store.value(kThemeMode, 0).toInt();
    m_captureSystemAudio = m_store.value(kCaptureSystemAudio, true).toBool();
    m_captureMicrophone  = m_store.value(kCaptureMicrophone, false).toBool();
    m_microphoneDevice   = m_store.value(kMicrophoneDevice, QString()).toString();
    m_cameraDevice       = m_store.value(kCameraDevice, QString()).toString();
    m_captureWidth       = m_store.value(kCaptureWidth, 1920).toInt();
    m_captureHeight      = m_store.value(kCaptureHeight, 1080).toInt();
    m_fps                = m_store.value(kFps, 30).toInt();
    m_videoSourceMode    = m_store.value(kVideoSourceMode, 2).toInt();
    m_captureCamera      = m_store.value(kCaptureCamera, false).toBool();
    m_screenCaptureBackend = m_store.value(kScreenCaptureBackend, 0).toInt();
    m_startStopShortcut = m_store.value(kStartStopShortcut, QStringLiteral("Ctrl+F9")).toString();
    m_pauseShortcut     = m_store.value(kPauseShortcut, QStringLiteral("Ctrl+F10")).toString();

    if (!videoFormatOptions().contains(m_videoFormat)) {
        m_videoFormat = QStringLiteral("mp4");
    }
    if (m_videoSourceMode < 0 || m_videoSourceMode > 2) {
        m_videoSourceMode = 2;
    }
    if (m_screenCaptureBackend < 0 || m_screenCaptureBackend > 1) {
        m_screenCaptureBackend = 0;
    }
}

void SettingsManager::save(const char *key, const QVariant &value)
{
    m_store.setValue(QString::fromLatin1(key), value);
    m_store.sync();
}

// ── Setters ─────────────────────────────────────────────────────────────────

void SettingsManager::setOutputDir(const QString &v)
{
    if (v == m_outputDir) return;
    m_outputDir = v;
    save(kOutputDir, v);
    emit outputDirChanged();
}

void SettingsManager::setVideoFormat(const QString &v)
{
    if (v == m_videoFormat) return;
    if (!videoFormatOptions().contains(v)) return;
    m_videoFormat = v;
    save(kVideoFormat, v);
    emit videoFormatChanged();
}

void SettingsManager::setThemeMode(int v)
{
    if (v < 0 || v > 2) return;
    if (v == m_themeMode) return;
    m_themeMode = v;
    save(kThemeMode, v);
    emit themeModeChanged();
}

void SettingsManager::setCaptureSystemAudio(bool v)
{
    if (v == m_captureSystemAudio) return;
    m_captureSystemAudio = v;
    save(kCaptureSystemAudio, v);
    emit captureSystemAudioChanged();
}

void SettingsManager::setCaptureMicrophone(bool v)
{
    if (v == m_captureMicrophone) return;
    m_captureMicrophone = v;
    save(kCaptureMicrophone, v);
    emit captureMicrophoneChanged();
}

void SettingsManager::setMicrophoneDevice(const QString &v)
{
    if (v == m_microphoneDevice) return;
    m_microphoneDevice = v;
    save(kMicrophoneDevice, v);
    emit microphoneDeviceChanged();
}

void SettingsManager::setCameraDevice(const QString &v)
{
    if (v == m_cameraDevice) return;
    m_cameraDevice = v;
    save(kCameraDevice, v);
    emit cameraDeviceChanged();
}

void SettingsManager::setCaptureWidth(int v)
{
    if (v <= 0 || v == m_captureWidth) return;
    m_captureWidth = v;
    save(kCaptureWidth, v);
    emit captureWidthChanged();
}

void SettingsManager::setCaptureHeight(int v)
{
    if (v <= 0 || v == m_captureHeight) return;
    m_captureHeight = v;
    save(kCaptureHeight, v);
    emit captureHeightChanged();
}

void SettingsManager::setFps(int v)
{
    if (v <= 0 || v == m_fps) return;
    m_fps = v;
    save(kFps, v);
    emit fpsChanged();
}

void SettingsManager::setVideoSourceMode(int v)
{
    if (v < 0 || v > 2) return;
    if (v == m_videoSourceMode) return;
    m_videoSourceMode = v;
    save(kVideoSourceMode, v);
    emit videoSourceModeChanged();
}

void SettingsManager::setCaptureCamera(bool v)
{
    if (v == m_captureCamera) return;
    m_captureCamera = v;
    save(kCaptureCamera, v);
    emit captureCameraChanged();
}

void SettingsManager::setScreenCaptureBackend(int v)
{
    if (v < 0 || v > 1) return;
    if (v == m_screenCaptureBackend) return;
    m_screenCaptureBackend = v;
    save(kScreenCaptureBackend, v);
    emit screenCaptureBackendChanged();
}

void SettingsManager::setStartStopShortcut(const QString &v)
{
    if (v.isEmpty() || v == m_startStopShortcut) return;
    m_startStopShortcut = v;
    save(kStartStopShortcut, v);
    emit startStopShortcutChanged();
}

void SettingsManager::setPauseShortcut(const QString &v)
{
    if (v.isEmpty() || v == m_pauseShortcut) return;
    m_pauseShortcut = v;
    save(kPauseShortcut, v);
    emit pauseShortcutChanged();
}

// ── QML helpers ─────────────────────────────────────────────────────────────

QString SettingsManager::defaultVideoDir() const
{
    return QStandardPaths::writableLocation(QStandardPaths::MoviesLocation);
}

QStringList SettingsManager::availableMicrophones() const
{
    return AudioCapture::listInputDevices();
}

QStringList SettingsManager::availableCameras() const
{
    return CameraCapture::listVideoDevices();
}

QString SettingsManager::urlToLocalPath(const QString &url) const
{
    const QUrl u(url);
    if (u.isLocalFile()) {
        return QDir::toNativeSeparators(u.toLocalFile());
    }
    return url;
}
