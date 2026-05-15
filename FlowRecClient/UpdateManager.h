#pragma once

#include <QFile>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QObject>
#include <QtQml/qqmlregistration.h>
#include <QQmlEngine>

class UpdateManager : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    Q_PROPERTY(bool updateAvailable READ updateAvailable NOTIFY updateAvailableChanged)
    Q_PROPERTY(bool downloadInProgress READ downloadInProgress NOTIFY downloadInProgressChanged)
    Q_PROPERTY(bool downloadComplete READ downloadComplete NOTIFY downloadCompleteChanged)
    Q_PROPERTY(int downloadProgress READ downloadProgress NOTIFY downloadProgressChanged)
    Q_PROPERTY(QString newVersion READ newVersion NOTIFY newVersionChanged)
    Q_PROPERTY(QString releaseNotes READ releaseNotes NOTIFY releaseNotesChanged)
    Q_PROPERTY(QString appVersion READ currentVersion CONSTANT)

public:
    // Required factory for QML_SINGLETON
    static UpdateManager *create(QQmlEngine *engine, QJSEngine *scriptEngine);

    explicit UpdateManager(QObject *parent = nullptr);
    ~UpdateManager() override;

    bool updateAvailable() const { return m_updateAvailable; }
    bool downloadInProgress() const { return m_downloadInProgress; }
    bool downloadComplete() const { return m_downloadComplete; }
    int downloadProgress() const { return m_downloadProgress; }
    QString newVersion() const { return m_newVersion; }
    QString releaseNotes() const { return m_releaseNotes; }
    QString currentVersion() const;

    // Called from QML: triggers version check and shows dialog if update found
    Q_INVOKABLE void checkForUpdates();

    // Called from QML: starts download after user confirms in dialog
    Q_INVOKABLE void startDownload();

    // Called from QML: launches installer and quits the app
    Q_INVOKABLE void installUpdate();

signals:
    // Emitted after a manual check completes; drives the update dialog in QML
    void updateCheckFinished(bool hasUpdate);

    void updateAvailableChanged();
    void downloadInProgressChanged();
    void downloadCompleteChanged();
    void downloadProgressChanged();
    void newVersionChanged();
    void releaseNotesChanged();

private slots:
    void onDownloadReadyRead();
    void onDownloadProgress(qint64 received, qint64 total);
    void onDownloadFinished();

private:
    // Triggered by startup timer (3 s delay), silent — auto-downloads without dialog
    void startupCheck();

    // Sends GET /api/v1/update/check; isManual=true means show dialog instead of auto-download
    void sendCheckRequest(bool isManual);

    // Parses the JSON response from the check endpoint
    void parseCheckResponse(const QByteArray &data, bool isManual);

    // Semantic version compare: returns true when latest > current
    static bool isNewerVersion(const QString &latest, const QString &current);

    QString platformString() const;
    QString serverBaseUrl() const;

    QNetworkAccessManager *m_nam;
    QNetworkReply *m_downloadReply = nullptr;
    QFile m_downloadFile;

    QString m_installerPath;
    QString m_installerFileName;  // filename received from server (e.g. "FlowRec-windows-setup.exe")
    QString m_downloadUrl;

    bool m_updateAvailable = false;
    bool m_downloadInProgress = false;
    bool m_downloadComplete = false;
    int m_downloadProgress = 0;
    QString m_newVersion;
    QString m_releaseNotes;
};
