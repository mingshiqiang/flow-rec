#pragma once

#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QObject>
#include <QJSEngine>
#include <QQmlEngine>
#include <QTimer>
#include <QtQml/qqmlregistration.h>

class AuthManager : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    Q_PROPERTY(bool isLoggedIn READ isLoggedIn NOTIFY isLoggedInChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    Q_PROPERTY(QString displayName READ displayName NOTIFY displayNameChanged)
    Q_PROPERTY(QString token READ token NOTIFY tokenChanged)
    Q_PROPERTY(QString errorMessage READ errorMessage NOTIFY errorMessageChanged)
    Q_PROPERTY(QString wechatQrImageUrl READ wechatQrImageUrl NOTIFY wechatQrImageUrlChanged)
    Q_PROPERTY(QString wechatState READ wechatState NOTIFY wechatStateChanged)

public:
    static AuthManager *create(QQmlEngine *engine, QJSEngine *scriptEngine);

    explicit AuthManager(QObject *parent = nullptr);

    bool isLoggedIn() const { return !m_token.isEmpty(); }
    bool busy() const { return m_busy; }
    QString displayName() const { return m_displayName; }
    QString token() const { return m_token; }
    QString errorMessage() const { return m_errorMessage; }
    QString wechatQrImageUrl() const { return m_wechatQrImageUrl; }
    QString wechatState() const { return m_wechatState; }

    Q_INVOKABLE void loadSession();
    Q_INVOKABLE void login(const QString &username, const QString &password);
    Q_INVOKABLE void registerUser(const QString &username, const QString &password);
    Q_INVOKABLE void logout();
    Q_INVOKABLE void startWechatLogin();
    Q_INVOKABLE void cancelWechatLogin();

signals:
    void isLoggedInChanged();
    void busyChanged();
    void displayNameChanged();
    void tokenChanged();
    void errorMessageChanged();
    void wechatQrImageUrlChanged();
    void wechatStateChanged();
    void loginSucceeded();
    void registerSucceeded();
    void logoutSucceeded();
    void authFailed(const QString &message);

private:
    void postJson(const QString &path, const QJsonObject &payload, bool isRegister);
    void parseAuthResponse(const QByteArray &data, bool isRegister);
    void pollWechatStatus();
    void setBusy(bool busy);
    void setErrorMessage(const QString &message);
    void setWechatQrImageUrl(const QString &url);
    void setWechatState(const QString &state);
    void updateSession(const QString &token, const QString &displayName);
    void clearSession();
    void saveSession() const;
    QString serverBaseUrl() const;
    static QString extractErrorMessage(const QByteArray &data, const QString &fallback);

    QNetworkAccessManager *m_nam;
    QTimer m_wechatPollTimer;

    bool m_busy = false;
    QString m_displayName;
    QString m_token;
    QString m_errorMessage;
    QString m_wechatQrImageUrl;
    QString m_wechatState;
};
