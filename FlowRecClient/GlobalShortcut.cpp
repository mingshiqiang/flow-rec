#include "GlobalShortcut.h"

#include <QCoreApplication>
#include <QDebug>

#ifdef Q_OS_WIN
#include <Windows.h>
#endif

GlobalShortcut *GlobalShortcut::create(QQmlEngine *engine, QJSEngine *scriptEngine)
{
    Q_UNUSED(engine)
    Q_UNUSED(scriptEngine)
    return new GlobalShortcut();
}

GlobalShortcut::GlobalShortcut(QObject *parent)
    : QObject(parent)
    , m_startStopShortcut(QStringLiteral("Ctrl+F9"))
    , m_pauseShortcut(QStringLiteral("Ctrl+F10"))
{
#ifdef Q_OS_WIN
    registerDefaults();
    QCoreApplication::instance()->installNativeEventFilter(this);
#endif
}

GlobalShortcut::~GlobalShortcut()
{
#ifdef Q_OS_WIN
    QCoreApplication::instance()->removeNativeEventFilter(this);
    UnregisterHotKey(nullptr, HK_ToggleRecord);
    UnregisterHotKey(nullptr, HK_TogglePause);
#endif
}

void GlobalShortcut::registerDefaults()
{
    if (!registerOne(HK_ToggleRecord, m_startStopShortcut)) {
        qWarning() << "[GlobalShortcut] Failed to register" << m_startStopShortcut;
    }
    if (!registerOne(HK_TogglePause, m_pauseShortcut)) {
        qWarning() << "[GlobalShortcut] Failed to register" << m_pauseShortcut;
    }
}

bool GlobalShortcut::registerOne(HotkeyId id, const QString &shortcut)
{
#ifdef Q_OS_WIN
    ParsedKey pk = parseShortcut(shortcut);
    if (!pk.valid) {
        qWarning() << "[GlobalShortcut] Invalid shortcut string:" << shortcut;
        return false;
    }
    if (!RegisterHotKey(nullptr, static_cast<int>(id), pk.modifiers, pk.vk)) {
        qWarning() << "[GlobalShortcut] RegisterHotKey failed for" << shortcut;
        return false;
    }
    return true;
#else
    Q_UNUSED(id)
    Q_UNUSED(shortcut)
    return false;
#endif
}

void GlobalShortcut::unregisterOne(HotkeyId id)
{
#ifdef Q_OS_WIN
    UnregisterHotKey(nullptr, static_cast<int>(id));
#else
    Q_UNUSED(id)
#endif
}

void GlobalShortcut::updateStartStopShortcut(const QString &shortcut)
{
    if (shortcut.isEmpty() || shortcut == m_startStopShortcut)
        return;
    unregisterOne(HK_ToggleRecord);
    m_startStopShortcut = shortcut;
    if (!registerOne(HK_ToggleRecord, shortcut)) {
        qWarning() << "[GlobalShortcut] Failed to update start/stop shortcut to" << shortcut
                   << "- reverting to default Ctrl+F9";
        m_startStopShortcut = QStringLiteral("Ctrl+F9");
        registerOne(HK_ToggleRecord, m_startStopShortcut);
    }
    emit startStopShortcutChanged();
}

void GlobalShortcut::updatePauseShortcut(const QString &shortcut)
{
    if (shortcut.isEmpty() || shortcut == m_pauseShortcut)
        return;
    unregisterOne(HK_TogglePause);
    m_pauseShortcut = shortcut;
    if (!registerOne(HK_TogglePause, shortcut)) {
        qWarning() << "[GlobalShortcut] Failed to update pause shortcut to" << shortcut
                   << "- reverting to default Ctrl+F10";
        m_pauseShortcut = QStringLiteral("Ctrl+F10");
        registerOne(HK_TogglePause, m_pauseShortcut);
    }
    emit pauseShortcutChanged();
}

GlobalShortcut::ParsedKey GlobalShortcut::parseShortcut(const QString &text)
{
    ParsedKey result;
#ifdef Q_OS_WIN
    UINT modifiers = 0;
    QString keyPart;

    const QStringList parts = text.split('+');
    for (const QString &part : parts) {
        QString trimmed = part.trimmed().toLower();
        if (trimmed == QStringLiteral("ctrl") || trimmed == QStringLiteral("control")) {
            modifiers |= MOD_CONTROL;
        } else if (trimmed == QStringLiteral("alt") || trimmed == QStringLiteral("menu")) {
            modifiers |= MOD_ALT;
        } else if (trimmed == QStringLiteral("shift")) {
            modifiers |= MOD_SHIFT;
        } else if (trimmed == QStringLiteral("win") || trimmed == QStringLiteral("windows")) {
            modifiers |= MOD_WIN;
        } else {
            keyPart = part.trimmed();
        }
    }

    if (keyPart.isEmpty() || modifiers == 0) {
        return result;
    }

    // Try function keys F1-F24
    QString upperKey = keyPart.toUpper();
    if (upperKey.startsWith('F') && upperKey.length() >= 2) {
        bool ok = false;
        int fnum = upperKey.mid(1).toInt(&ok);
        if (ok && fnum >= 1 && fnum <= 24) {
            result.vk = VK_F1 + static_cast<UINT>(fnum - 1);
            result.modifiers = modifiers | MOD_NOREPEAT;
            result.valid = true;
            return result;
        }
    }

    // Try named keys
    if (upperKey == QStringLiteral("TAB")) {
        result.vk = VK_TAB;
    } else if (upperKey == QStringLiteral("ENTER") || upperKey == QStringLiteral("RETURN")) {
        result.vk = VK_RETURN;
    } else if (upperKey == QStringLiteral("SPACE")) {
        result.vk = VK_SPACE;
    } else if (upperKey == QStringLiteral("BACKSPACE") || upperKey == QStringLiteral("BACK")) {
        result.vk = VK_BACK;
    } else if (upperKey == QStringLiteral("ESCAPE") || upperKey == QStringLiteral("ESC")) {
        result.vk = VK_ESCAPE;
    } else if (upperKey == QStringLiteral("INSERT") || upperKey == QStringLiteral("INS")) {
        result.vk = VK_INSERT;
    } else if (upperKey == QStringLiteral("DELETE") || upperKey == QStringLiteral("DEL")) {
        result.vk = VK_DELETE;
    } else if (upperKey == QStringLiteral("HOME")) {
        result.vk = VK_HOME;
    } else if (upperKey == QStringLiteral("END")) {
        result.vk = VK_END;
    } else if (upperKey == QStringLiteral("PAGEUP") || upperKey == QStringLiteral("PGUP")) {
        result.vk = VK_PRIOR;
    } else if (upperKey == QStringLiteral("PAGEDOWN") || upperKey == QStringLiteral("PGDN")) {
        result.vk = VK_NEXT;
    } else if (upperKey == QStringLiteral("LEFT")) {
        result.vk = VK_LEFT;
    } else if (upperKey == QStringLiteral("RIGHT")) {
        result.vk = VK_RIGHT;
    } else if (upperKey == QStringLiteral("UP")) {
        result.vk = VK_UP;
    } else if (upperKey == QStringLiteral("DOWN")) {
        result.vk = VK_DOWN;
    } else if (upperKey == QStringLiteral("PRINTSCREEN") || upperKey == QStringLiteral("PRTSC")) {
        result.vk = VK_SNAPSHOT;
    } else if (upperKey == QStringLiteral("PAUSE")) {
        result.vk = VK_PAUSE;
    } else if (upperKey == QStringLiteral("NUMLOCK")) {
        result.vk = VK_NUMLOCK;
    } else if (upperKey == QStringLiteral("SCROLLLOCK") || upperKey == QStringLiteral("SCROLL")) {
        result.vk = VK_SCROLL;
    } else if (upperKey.length() == 1) {
        // Single character key (A-Z, 0-9, etc.)
        QChar ch = keyPart.at(0);
        result.vk = static_cast<UINT>(ch.toUpper().unicode());
    } else {
        return result;
    }

    result.modifiers = modifiers | MOD_NOREPEAT;
    result.valid = true;
    return result;
#else
    Q_UNUSED(text)
    return result;
#endif
}

bool GlobalShortcut::nativeEventFilter(const QByteArray &eventType, void *message, qintptr *result)
{
    Q_UNUSED(result)
#ifdef Q_OS_WIN
    if (eventType == "windows_generic_MSG" || eventType == "windows_dispatcher_MSG") {
        auto *msg = static_cast<MSG *>(message);
        if (msg->message == WM_HOTKEY) {
            if (msg->wParam == HK_ToggleRecord) {
                emit toggleRecordTriggered();
                return true;
            }
            if (msg->wParam == HK_TogglePause) {
                emit togglePauseTriggered();
                return true;
            }
        }
    }
#else
    Q_UNUSED(eventType)
    Q_UNUSED(message)
#endif
    return false;
}
