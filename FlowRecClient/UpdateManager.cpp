#include "UpdateManager.h"

#include <QCoreApplication>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkRequest>
#include <QProcess>
#include <QQmlEngine>
#include <QStandardPaths>
#include <QTimer>
#include <QUrl>
#include <QUrlQuery>

UpdateManager *UpdateManager::create(QQmlEngine *engine, QJSEngine *scriptEngine)
{
    Q_UNUSED(engine)
    Q_UNUSED(scriptEngine)
    return new UpdateManager();
}

UpdateManager::UpdateManager(QObject *parent)
    : QObject(parent)
    , m_nam(new QNetworkAccessManager(this))
{
    // Delay the startup check so the UI has time to fully load first
    QTimer::singleShot(3000, this, [this]() {
        startupCheck();
    });
}

UpdateManager::~UpdateManager() = default;

void UpdateManager::startupCheck()
{
    sendCheckRequest(false);
}

void UpdateManager::checkForUpdates()
{
    sendCheckRequest(true);
}

void UpdateManager::sendCheckRequest(bool isManual)
{
    QUrl url(serverBaseUrl() + QStringLiteral("/api/v1/update/check"));
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("platform"), platformString());
    query.addQueryItem(QStringLiteral("currentVersion"), currentVersion());
    url.setQuery(query);

    QNetworkReply *reply = m_nam->get(QNetworkRequest(url));

    connect(reply, &QNetworkReply::finished, this, [this, reply, isManual]() {
        if (reply->error() == QNetworkReply::NoError) {
            parseCheckResponse(reply->readAll(), isManual);
        } else {
            emit updateCheckFinished(false);
        }
        reply->deleteLater();
    });
}

void UpdateManager::parseCheckResponse(const QByteArray &data, bool isManual)
{
    QJsonDocument doc = QJsonDocument::fromJson(data);
    if (doc.isNull() || !doc.isObject()) {
        emit updateCheckFinished(false);
        return;
    }

    QJsonObject obj = doc.object();
    const bool serverSaysAvailable = obj.value(QStringLiteral("updateAvailable")).toBool(false);
    const QString latestVersion = obj.value(QStringLiteral("latestVersion")).toString();

    // Double-check locally: only treat as an update when server's version
    // is strictly greater than the compiled-in local version. This guards
    // against stale config or the server returning updateAvailable=true
    // when the installed app is actually already up to date.
    const bool reallyAvailable = serverSaysAvailable
                                 && !latestVersion.isEmpty()
                                 && isNewerVersion(latestVersion, currentVersion());

    if (!reallyAvailable) {
        emit updateCheckFinished(false);
        return;
    }

    m_downloadUrl = obj.value(QStringLiteral("downloadUrl")).toString();
    m_newVersion = latestVersion;
    m_releaseNotes = obj.value(QStringLiteral("releaseNotes")).toString();
    m_installerFileName = obj.value(QStringLiteral("filename")).toString();

    if (!m_updateAvailable) {
        m_updateAvailable = true;
        emit updateAvailableChanged();
    }
    emit newVersionChanged();
    emit releaseNotesChanged();

    if (!isManual) {
        // Startup check: silently begin downloading in background
        startDownload();
    } else {
        // Manual check: let QML open the confirmation dialog
        emit updateCheckFinished(true);
    }
}

void UpdateManager::startDownload()
{
    if (m_downloadUrl.isEmpty() || m_downloadInProgress || m_downloadComplete) {
        return;
    }

    QString tempDir = QStandardPaths::writableLocation(QStandardPaths::TempLocation);
    m_installerPath = tempDir + QStringLiteral("/") + m_installerFileName;

    m_downloadFile.setFileName(m_installerPath);
    if (!m_downloadFile.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        return;
    }

    m_downloadInProgress = true;
    m_downloadProgress = 0;
    emit downloadInProgressChanged();
    emit downloadProgressChanged();

    m_downloadReply = m_nam->get(QNetworkRequest(QUrl(m_downloadUrl)));
    connect(m_downloadReply, &QNetworkReply::readyRead, this, &UpdateManager::onDownloadReadyRead);
    connect(m_downloadReply, &QNetworkReply::downloadProgress, this, &UpdateManager::onDownloadProgress);
    connect(m_downloadReply, &QNetworkReply::finished, this, &UpdateManager::onDownloadFinished);
}

void UpdateManager::onDownloadReadyRead()
{
    if (m_downloadReply) {
        m_downloadFile.write(m_downloadReply->readAll());
    }
}

void UpdateManager::onDownloadProgress(qint64 received, qint64 total)
{
    if (total > 0) {
        int progress = static_cast<int>((received * 100) / total);
        if (progress != m_downloadProgress) {
            m_downloadProgress = progress;
            emit downloadProgressChanged();
        }
    }
}

void UpdateManager::onDownloadFinished()
{
    if (!m_downloadReply) {
        return;
    }

    if (m_downloadReply->error() != QNetworkReply::NoError) {
        m_downloadFile.close();
        m_downloadFile.remove();
        m_downloadInProgress = false;
        emit downloadInProgressChanged();
        m_downloadReply->deleteLater();
        m_downloadReply = nullptr;
        return;
    }

    // Flush any remaining buffered data before closing
    m_downloadFile.write(m_downloadReply->readAll());
    m_downloadFile.close();

    m_downloadInProgress = false;
    m_downloadComplete = true;
    m_downloadProgress = 100;
    emit downloadInProgressChanged();
    emit downloadCompleteChanged();
    emit downloadProgressChanged();

    m_downloadReply->deleteLater();
    m_downloadReply = nullptr;
}

void UpdateManager::installUpdate()
{
    if (m_installerPath.isEmpty() || !QFile::exists(m_installerPath)) {
        return;
    }

#ifdef Q_OS_WIN
    // Inno Setup: /SILENT suppresses most UI, /CLOSEAPPLICATIONS closes running instances.
    // Use startDetached so the installer runs independently after the app quits.
    QProcess::startDetached(m_installerPath, {QStringLiteral("/SILENT"),
                                              QStringLiteral("/CLOSEAPPLICATIONS")});
#elif defined(Q_OS_LINUX)
    QFile::setPermissions(m_installerPath,
        QFile::permissions(m_installerPath) | QFile::ExeOwner | QFile::ExeGroup | QFile::ExeOther);
    QProcess::startDetached(m_installerPath, QStringList());
#elif defined(Q_OS_MACOS)
    QProcess::startDetached(QStringLiteral("open"), QStringList() << m_installerPath);
#endif

    // Quit after startDetached returns — the installer is already running independently.
    QCoreApplication::quit();
}

QString UpdateManager::currentVersion() const
{
#ifdef FLOWREC_VERSION
    return QStringLiteral(FLOWREC_VERSION);
#else
    return QStringLiteral("0.0.0");
#endif
}

bool UpdateManager::isNewerVersion(const QString &latest, const QString &current)
{
    const QStringList l = latest.split(QLatin1Char('.'));
    const QStringList c = current.split(QLatin1Char('.'));
    const int n = qMax(l.size(), c.size());
    for (int i = 0; i < n; ++i) {
        const int li = (i < l.size()) ? l.at(i).toInt() : 0;
        const int ci = (i < c.size()) ? c.at(i).toInt() : 0;
        if (li > ci) return true;
        if (li < ci) return false;
    }
    return false;   // equal → no update
}

QString UpdateManager::platformString() const
{
#ifdef Q_OS_WIN
    return QStringLiteral("windows");
#elif defined(Q_OS_LINUX)
    return QStringLiteral("linux");
#elif defined(Q_OS_MACOS)
    return QStringLiteral("macos");
#else
    return QStringLiteral("unknown");
#endif
}

QString UpdateManager::serverBaseUrl() const
{
    // Replace with your actual server IP or domain before building
    return QStringLiteral("http://123.456.789.012:8080");
}
