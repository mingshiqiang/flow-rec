#pragma once

#include <QObject>
#include <QQmlEngine>
#include <QJSEngine>
#include <QSettings>
#include <QString>
#include <QStringList>
#include <QtQml/qqmlregistration.h>

// Persists user preferences via QSettings (Windows: registry under HKCU).
// Exposed to QML as a singleton so bindings like TextField.text: SettingsManager.outputDir
// stay in sync across the entire UI.
class SettingsManager : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    Q_PROPERTY(QString outputDir        READ outputDir        WRITE setOutputDir        NOTIFY outputDirChanged)
    Q_PROPERTY(QString videoFormat      READ videoFormat      WRITE setVideoFormat      NOTIFY videoFormatChanged)
    Q_PROPERTY(int     themeMode         READ themeMode         WRITE setThemeMode         NOTIFY themeModeChanged)
    Q_PROPERTY(bool    captureSystemAudio READ captureSystemAudio WRITE setCaptureSystemAudio NOTIFY captureSystemAudioChanged)
    Q_PROPERTY(bool    captureMicrophone  READ captureMicrophone  WRITE setCaptureMicrophone  NOTIFY captureMicrophoneChanged)
    Q_PROPERTY(QString microphoneDevice   READ microphoneDevice   WRITE setMicrophoneDevice   NOTIFY microphoneDeviceChanged)
    Q_PROPERTY(QString cameraDevice        READ cameraDevice        WRITE setCameraDevice        NOTIFY cameraDeviceChanged)
    Q_PROPERTY(int     captureWidth       READ captureWidth       WRITE setCaptureWidth       NOTIFY captureWidthChanged)
    Q_PROPERTY(int     captureHeight      READ captureHeight      WRITE setCaptureHeight      NOTIFY captureHeightChanged)
    Q_PROPERTY(int     fps                READ fps                WRITE setFps                NOTIFY fpsChanged)
    Q_PROPERTY(int     videoSourceMode    READ videoSourceMode    WRITE setVideoSourceMode    NOTIFY videoSourceModeChanged)
    Q_PROPERTY(bool    captureCamera      READ captureCamera      WRITE setCaptureCamera      NOTIFY captureCameraChanged)
    Q_PROPERTY(int     screenCaptureBackend READ screenCaptureBackend WRITE setScreenCaptureBackend NOTIFY screenCaptureBackendChanged)
    Q_PROPERTY(QString startStopShortcut READ startStopShortcut WRITE setStartStopShortcut NOTIFY startStopShortcutChanged)
    Q_PROPERTY(QString pauseShortcut     READ pauseShortcut     WRITE setPauseShortcut     NOTIFY pauseShortcutChanged)

public:
    static SettingsManager *create(QQmlEngine *engine, QJSEngine *scriptEngine);

    explicit SettingsManager(QObject *parent = nullptr);

    // Supported container formats. Keep in sync with videoFormatOptions().
    static QStringList videoFormatOptions() { return {QStringLiteral("mp4"), QStringLiteral("mkv")}; }

    QString outputDir() const { return m_outputDir; }
    void setOutputDir(const QString &v);

    QString videoFormat() const { return m_videoFormat; }
    void setVideoFormat(const QString &v);

    // 0 = Follow System, 1 = Light, 2 = Dark
    int themeMode() const { return m_themeMode; }
    void setThemeMode(int v);

    bool captureSystemAudio() const { return m_captureSystemAudio; }
    void setCaptureSystemAudio(bool v);

    bool captureMicrophone() const { return m_captureMicrophone; }
    void setCaptureMicrophone(bool v);

    QString microphoneDevice() const { return m_microphoneDevice; }
    void setMicrophoneDevice(const QString &v);

    QString cameraDevice() const { return m_cameraDevice; }
    void setCameraDevice(const QString &v);

    int captureWidth() const { return m_captureWidth; }
    void setCaptureWidth(int v);

    int captureHeight() const { return m_captureHeight; }
    void setCaptureHeight(int v);

    int fps() const { return m_fps; }
    void setFps(int v);

    // 0 = ScreenOnly, 1 = CameraOnly, 2 = PiP
    int videoSourceMode() const { return m_videoSourceMode; }
    void setVideoSourceMode(int v);

    bool captureCamera() const { return m_captureCamera; }
    void setCaptureCamera(bool v);

    // 0 = GDI/gdigrab, 1 = DXGI Desktop Duplication
    int screenCaptureBackend() const { return m_screenCaptureBackend; }
    void setScreenCaptureBackend(int v);

    QString startStopShortcut() const { return m_startStopShortcut; }
    void setStartStopShortcut(const QString &v);

    QString pauseShortcut() const { return m_pauseShortcut; }
    void setPauseShortcut(const QString &v);

    // Helpers exposed to QML so the settings dialog can offer pickers.
    Q_INVOKABLE QString defaultVideoDir() const;              // MoviesLocation
    Q_INVOKABLE QStringList supportedFormats() const { return videoFormatOptions(); }
    Q_INVOKABLE QStringList availableMicrophones() const;     // DirectShow probe
    Q_INVOKABLE QStringList availableCameras() const;          // DirectShow video probe
    // Convert a "file:///C:/Videos" URL (from FileDialog) into "C:/Videos".
    Q_INVOKABLE QString urlToLocalPath(const QString &url) const;

signals:
    void outputDirChanged();
    void videoFormatChanged();
    void themeModeChanged();
    void captureSystemAudioChanged();
    void captureMicrophoneChanged();
    void microphoneDeviceChanged();
    void cameraDeviceChanged();
    void captureWidthChanged();
    void captureHeightChanged();
    void fpsChanged();
    void videoSourceModeChanged();
    void captureCameraChanged();
    void screenCaptureBackendChanged();
    void startStopShortcutChanged();
    void pauseShortcutChanged();

private:
    void load();
    void save(const char *key, const QVariant &value);

    QSettings m_store;
    QString m_outputDir;
    QString m_videoFormat;
    int     m_themeMode = 0;        // 0=System, 1=Light, 2=Dark
    bool    m_captureSystemAudio = true;
    bool    m_captureMicrophone  = false;
    QString m_microphoneDevice;
    QString m_cameraDevice;
    int     m_captureWidth    = 1920;
    int     m_captureHeight   = 1080;
    int     m_fps             = 30;
    int     m_videoSourceMode = 2;     // default PiP
    bool    m_captureCamera   = false;
    int     m_screenCaptureBackend = 0;
    QString m_startStopShortcut;
    QString m_pauseShortcut;
};
