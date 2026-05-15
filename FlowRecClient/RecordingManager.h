#pragma once

#include <QObject>
#include <QString>
#include <QThread>
#include <QtQml/qqmlregistration.h>
#include <QQmlEngine>

#include "recording/Recorder.h"

class Recorder;

// QML-facing façade for the recording pipeline. Lives on the main thread;
// owns a worker QThread and a Recorder moved onto it. Translates QML calls
// into queued signals and publishes state back as properties.
class RecordingManager : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    Q_PROPERTY(bool    isRecording    READ isRecording    NOTIFY isRecordingChanged)
    Q_PROPERTY(bool    isPaused       READ isPaused       NOTIFY isPausedChanged)
    Q_PROPERTY(bool    isBusy         READ isBusy         NOTIFY isBusyChanged)
    Q_PROPERTY(QString lastOutputFile READ lastOutputFile NOTIFY lastOutputFileChanged)
    Q_PROPERTY(QString errorMessage   READ errorMessage   NOTIFY errorMessageChanged)

public:
    static RecordingManager *create(QQmlEngine *engine, QJSEngine *scriptEngine);

    explicit RecordingManager(QObject *parent = nullptr);
    ~RecordingManager() override;

    bool    isRecording()    const { return m_isRecording; }
    bool    isPaused()       const { return m_isPaused; }
    bool    isBusy()         const { return m_isBusy; }
    QString lastOutputFile() const { return m_lastOutputFile; }
    QString errorMessage()   const { return m_errorMessage; }

    // QML entry points. The audio flags decide which inputs to open; the
    // actual device names come from SettingsManager or are auto-probed.
    Q_INVOKABLE void startRecording(int width, int height, int fps,
                                    bool captureSystemAudio,
                                    bool captureMicrophone,
                                    const QString &microphoneDevice,
                                    int videoSourceMode = 0,
                                    const QString &cameraDevice = QString());

    // Extended entry used by the Region / Window recording modes.
    //   captureMode : 0=Desktop, 1=Region, 2=Window  (matches CaptureMode)
    //   regionX/Y/W/H : virtual desktop coords; only used when mode == Region
    //   windowTitle   : exact window title; only used when mode == Window
    //   screenCaptureBackend: 0=GDI/gdigrab, 1=DXGI Desktop Duplication
    Q_INVOKABLE void startRecordingEx(int width, int height, int fps,
                                      bool captureSystemAudio,
                                      bool captureMicrophone,
                                      const QString &microphoneDevice,
                                      int videoSourceMode,
                                      const QString &cameraDevice,
                                      int captureMode,
                                      int regionX, int regionY,
                                      int regionW, int regionH,
                                      const QString &windowTitle,
                                      int screenCaptureBackend);
    Q_INVOKABLE void stopRecording();
    Q_INVOKABLE void pauseRecording();
    Q_INVOKABLE void resumeRecording();

signals:
    void recordingStarted();
    void recordingStopped();
    void recordingError(QString msg);
    void recordingWarning(QString msg);

    void isRecordingChanged();
    void isPausedChanged();
    void isBusyChanged();
    void lastOutputFileChanged();
    void errorMessageChanged();

    // Internal: main -> worker (queued connection).
    void startRequested(RecordingParams params);

private slots:
    void onWorkerStarted();
    void onWorkerStopped();
    void onWorkerError(QString msg);

private:
    QString buildOutputPath(const QString &format) const;

    void setIsRecording(bool v);
    void setIsPaused(bool v);
    void setIsBusy(bool v);
    void setLastOutputFile(const QString &v);
    void setErrorMessage(const QString &v);

    QThread  *m_worker = nullptr;
    Recorder *m_recorder = nullptr;

    bool    m_isRecording = false;
    bool    m_isPaused = false;
    bool    m_isBusy = false;
    QString m_lastOutputFile;
    QString m_errorMessage;

    // Pending output path between startRecording() and onWorkerStarted().
    QString m_pendingOutputPath;
};
