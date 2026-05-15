#pragma once

#include <QObject>
#include <QSystemTrayIcon>
#include <QMenu>
#include <QtQml/qqmlregistration.h>
#include <QQmlEngine>

// System-tray icon manager exposed to QML as a singleton.
// Provides right-click menu and state-dependent icon switching.
class TrayManager : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

public:
    static TrayManager *create(QQmlEngine *engine, QJSEngine *scriptEngine);

    explicit TrayManager(QObject *parent = nullptr);
    ~TrayManager() override;

    // Show / hide the tray icon.
    Q_INVOKABLE void show();
    Q_INVOKABLE void hide();

    // 0 = idle, 1 = recording, 2 = paused.
    Q_INVOKABLE void setRecordingState(int state);

signals:
    void showWindowRequested();
    void startRequested();
    void pauseRequested();
    void stopRequested();
    void quitRequested();

private slots:
    void onActivated(QSystemTrayIcon::ActivationReason reason);

private:
    void rebuildMenu(int state);

    QSystemTrayIcon *m_tray = nullptr;
    QMenu *m_menu = nullptr;
    int m_state = 0;

    QIcon m_iconNormal;
    QIcon m_iconRecording;
    QIcon m_iconPaused;
};
