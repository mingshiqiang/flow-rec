#include "AuthManager.h"

#include <QDateTime>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QSettings>
#include <QUrl>
#include <QUrlQuery>

AuthManager *AuthManager::create(QQmlEngine *engine, QJSEngine *scriptEngine)
{
    Q_UNUSED(engine)
    Q_UNUSED(scriptEngine)
    return new AuthManager();
}

AuthManager::AuthManager(QObject *parent)
    : QObject(parent)
    , m_nam(new QNetworkAccessManager(this))
{
    connect(&m_wechatPollTimer, &QTimer::timeout, this, &AuthManager::pollWechatStatus);
    m_wechatPollTimer.setInterval(2000);
    loadSession();
}

void AuthManager::loadSession()
{
    QSettings settings(QStringLiteral("FlowRec"), QStringLiteral("FlowRecClient"));
    const QString token = settings.value(QStringLiteral("auth/token")).toString();
    const QString displayName = settings.value(QStringLiteral("auth/displayName")).toString();
    if (!token.isEmpty()) {
        updateSession(token, displayName);
    }
}

void AuthManager::login(const QString &username, const QString &password)
{
    if (m_busy) {
        return;
    }
    if (username.trimmed().isEmpty() || password.isEmpty()) {
        setErrorMessage(tr("Please enter username and password."));
        emit authFailed(m_errorMessage);
        return;
    }

    QJsonObject payload;
    payload.insert(QStringLiteral("username"), username.trimmed());
    payload.insert(QStringLiteral("password"), password);
    postJson(QStringLiteral("/api/v1/auth/login"), payload, false);
}

void AuthManager::registerUser(const QString &username, const QString &password)
{
    if (m_busy) {
        return;
    }
    if (username.trimmed().size() < 3 || password.size() < 6) {
        setErrorMessage(tr("Username must be at least 3 characters and password at least 6 characters."));
        emit authFailed(m_errorMessage);
        return;
    }

    QJsonObject payload;
    payload.insert(QStringLiteral("username"), username.trimmed());
    payload.insert(QStringLiteral("password"), password);
    postJson(QStringLiteral("/api/v1/auth/register"), payload, true);
}

void AuthManager::logout()
{
    cancelWechatLogin();
    clearSession();
    emit logoutSucceeded();
}

void AuthManager::startWechatLogin()
{
    if (m_busy) {
        return;
    }

    setBusy(true);
    setErrorMessage(QString());
    setWechatQrImageUrl(QString());
    setWechatState(QString());

    QNetworkRequest request(QUrl(serverBaseUrl() + QStringLiteral("/api/v1/auth/wechat/qrcode")));
    request.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
    QNetworkReply *reply = m_nam->post(request, QByteArray());
    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        setBusy(false);
        if (reply->error() != QNetworkReply::NoError) {
            setErrorMessage(extractErrorMessage(reply->readAll(), reply->errorString()));
            emit authFailed(m_errorMessage);
            reply->deleteLater();
            return;
        }

        QJsonDocument doc = QJsonDocument::fromJson(reply->readAll());
        QJsonObject obj = doc.object();
        const QString state = obj.value(QStringLiteral("state")).toString();
        const QString imageUrl = obj.value(QStringLiteral("qrImageUrl")).toString();
        if (state.isEmpty() || imageUrl.isEmpty()) {
            setErrorMessage(tr("Invalid WeChat QR code response."));
            emit authFailed(m_errorMessage);
            reply->deleteLater();
            return;
        }

        setWechatState(state);
        setWechatQrImageUrl(imageUrl + QStringLiteral("&_t=%1").arg(QDateTime::currentMSecsSinceEpoch()));
        m_wechatPollTimer.start();
        reply->deleteLater();
    });
}

void AuthManager::cancelWechatLogin()
{
    m_wechatPollTimer.stop();
    setWechatQrImageUrl(QString());
    setWechatState(QString());
}

void AuthManager::postJson(const QString &path, const QJsonObject &payload, bool isRegister)
{
    setBusy(true);
    setErrorMessage(QString());

    QNetworkRequest request(QUrl(serverBaseUrl() + path));
    request.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
    QNetworkReply *reply = m_nam->post(request, QJsonDocument(payload).toJson(QJsonDocument::Compact));

    connect(reply, &QNetworkReply::finished, this, [this, reply, isRegister]() {
        setBusy(false);
        if (reply->error() != QNetworkReply::NoError) {
            setErrorMessage(extractErrorMessage(reply->readAll(), reply->errorString()));
            emit authFailed(m_errorMessage);
            reply->deleteLater();
            return;
        }
        parseAuthResponse(reply->readAll(), isRegister);
        reply->deleteLater();
    });
}

void AuthManager::parseAuthResponse(const QByteArray &data, bool isRegister)
{
    QJsonDocument doc = QJsonDocument::fromJson(data);
    if (!doc.isObject()) {
        setErrorMessage(tr("Invalid authentication response."));
        emit authFailed(m_errorMessage);
        return;
    }

    QJsonObject obj = doc.object();
    const QString token = obj.value(QStringLiteral("token")).toString();
    const QJsonObject user = obj.value(QStringLiteral("user")).toObject();
    QString displayName = user.value(QStringLiteral("displayName")).toString();
    if (displayName.isEmpty()) {
        displayName = user.value(QStringLiteral("username")).toString();
    }
    if (token.isEmpty()) {
        setErrorMessage(tr("Authentication token is missing."));
        emit authFailed(m_errorMessage);
        return;
    }

    updateSession(token, displayName);
    saveSession();
    if (isRegister) {
        emit registerSucceeded();
    }
    emit loginSucceeded();
}

void AuthManager::pollWechatStatus()
{
    if (m_wechatState.isEmpty()) {
        return;
    }

    QUrl url(serverBaseUrl() + QStringLiteral("/api/v1/auth/wechat/status"));
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("state"), m_wechatState);
    url.setQuery(query);

    QNetworkReply *reply = m_nam->get(QNetworkRequest(url));
    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        if (reply->error() != QNetworkReply::NoError) {
            setErrorMessage(extractErrorMessage(reply->readAll(), reply->errorString()));
            emit authFailed(m_errorMessage);
            reply->deleteLater();
            return;
        }

        QJsonDocument doc = QJsonDocument::fromJson(reply->readAll());
        QJsonObject obj = doc.object();
        const QString status = obj.value(QStringLiteral("status")).toString();
        if (status == QStringLiteral("CONFIRMED")) {
            m_wechatPollTimer.stop();
            const QJsonObject auth = obj.value(QStringLiteral("auth")).toObject();
            parseAuthResponse(QJsonDocument(auth).toJson(QJsonDocument::Compact), false);
            cancelWechatLogin();
        } else if (status == QStringLiteral("EXPIRED")) {
            m_wechatPollTimer.stop();
            setErrorMessage(tr("WeChat QR code expired. Please refresh and try again."));
            emit authFailed(m_errorMessage);
        }
        reply->deleteLater();
    });
}

void AuthManager::setBusy(bool busy)
{
    if (m_busy == busy) {
        return;
    }
    m_busy = busy;
    emit busyChanged();
}

void AuthManager::setErrorMessage(const QString &message)
{
    if (m_errorMessage == message) {
        return;
    }
    m_errorMessage = message;
    emit errorMessageChanged();
}

void AuthManager::setWechatQrImageUrl(const QString &url)
{
    if (m_wechatQrImageUrl == url) {
        return;
    }
    m_wechatQrImageUrl = url;
    emit wechatQrImageUrlChanged();
}

void AuthManager::setWechatState(const QString &state)
{
    if (m_wechatState == state) {
        return;
    }
    m_wechatState = state;
    emit wechatStateChanged();
}

void AuthManager::updateSession(const QString &token, const QString &displayName)
{
    const bool wasLoggedIn = isLoggedIn();
    m_token = token;
    m_displayName = displayName.isEmpty() ? tr("User") : displayName;
    emit tokenChanged();
    emit displayNameChanged();
    if (wasLoggedIn != isLoggedIn()) {
        emit isLoggedInChanged();
    }
}

void AuthManager::clearSession()
{
    const bool wasLoggedIn = isLoggedIn();
    m_token.clear();
    m_displayName.clear();
    setErrorMessage(QString());
    QSettings settings(QStringLiteral("FlowRec"), QStringLiteral("FlowRecClient"));
    settings.remove(QStringLiteral("auth"));
    emit tokenChanged();
    emit displayNameChanged();
    if (wasLoggedIn != isLoggedIn()) {
        emit isLoggedInChanged();
    }
}

void AuthManager::saveSession() const
{
    QSettings settings(QStringLiteral("FlowRec"), QStringLiteral("FlowRecClient"));
    settings.setValue(QStringLiteral("auth/token"), m_token);
    settings.setValue(QStringLiteral("auth/displayName"), m_displayName);
}

QString AuthManager::serverBaseUrl() const
{
    // Keep this in sync with UpdateManager::serverBaseUrl() before release.
    return QStringLiteral("http://123.456.789.012:8080");
}

QString AuthManager::extractErrorMessage(const QByteArray &data, const QString &fallback)
{
    QJsonDocument doc = QJsonDocument::fromJson(data);
    if (doc.isObject()) {
        const QString message = doc.object().value(QStringLiteral("message")).toString();
        if (!message.isEmpty()) {
            return message;
        }
    }
    return fallback;
}
