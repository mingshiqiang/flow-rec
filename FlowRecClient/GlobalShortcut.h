#pragma once

#include <QObject>
#include <QAbstractNativeEventFilter>
#include <QtQml/qqmlregistration.h>
#include <QQmlEngine>

#ifdef Q_OS_WIN
#include <Windows.h>
#endif

// Global hotkeys via Win32 RegisterHotKey, exposed to QML.
// Shortcuts are now configurable via SettingsManager.
class GlobalShortcut : public QObject, public QAbstractNativeEventFilter
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    Q_PROPERTY(QString startStopShortcut READ startStopShortcut NOTIFY startStopShortcutChanged)
    Q_PROPERTY(QString pauseShortcut     READ pauseShortcut     NOTIFY pauseShortcutChanged)

public:
    static GlobalShortcut *create(QQmlEngine *engine, QJSEngine *scriptEngine);

    explicit GlobalShortcut(QObject *parent = nullptr);
    ~GlobalShortcut() override;

    QString startStopShortcut() const { return m_startStopShortcut; }
    QString pauseShortcut()     const { return m_pauseShortcut; }

    // Update a shortcut at runtime. Pass the display string like "Ctrl+F9".
    Q_INVOKABLE void updateStartStopShortcut(const QString &shortcut);
    Q_INVOKABLE void updatePauseShortcut(const QString &shortcut);

    // QAbstractNativeEventFilter
    bool nativeEventFilter(const QByteArray &eventType, void *message, qintptr *result) override;

signals:
    void toggleRecordTriggered();
    void togglePauseTriggered();
    void startStopShortcutChanged();
    void pauseShortcutChanged();

private:
    enum HotkeyId { HK_ToggleRecord = 1, HK_TogglePause = 2 };

    struct ParsedKey {
        unsigned int modifiers = 0;
        unsigned int vk = 0;
        bool valid = false;
    };

    static ParsedKey parseShortcut(const QString &text);
    bool registerOne(HotkeyId id, const QString &shortcut);
    void unregisterOne(HotkeyId id);
    void registerDefaults();

    QString m_startStopShortcut;
    QString m_pauseShortcut;
};
