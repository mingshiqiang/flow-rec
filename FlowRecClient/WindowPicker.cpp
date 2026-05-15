#include "WindowPicker.h"

#include <QJSEngine>
#include <QVariantMap>

#include <algorithm>
#include <string>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

namespace {

// Converts a UTF-16 buffer returned by GetWindowTextW into a QString.
QString titleOf(HWND hwnd)
{
    const int len = ::GetWindowTextLengthW(hwnd);
    if (len <= 0) return QString();
    std::wstring buffer(static_cast<size_t>(len) + 1, L'\0');
    const int got = ::GetWindowTextW(hwnd, buffer.data(), len + 1);
    if (got <= 0) return QString();
    return QString::fromWCharArray(buffer.data(), got);
}

QString classOf(HWND hwnd)
{
    wchar_t buf[256] = { 0 };
    const int got = ::GetClassNameW(hwnd, buf, sizeof(buf) / sizeof(buf[0]));
    if (got <= 0) return QString();
    return QString::fromWCharArray(buf, got);
}

struct EnumCtx
{
    QVariantList *list;
};

BOOL CALLBACK enumProc(HWND hwnd, LPARAM lParam)
{
    auto *ctx = reinterpret_cast<EnumCtx *>(lParam);

    // Skip invisible, owned, cloaked, tool, or titleless windows. This
    // matches what every "app window picker" UI shows: only the real
    // user-facing top-level windows.
    if (!::IsWindowVisible(hwnd)) return TRUE;
    if (::GetWindow(hwnd, GW_OWNER) != nullptr) return TRUE;

    const LONG exStyle = ::GetWindowLongW(hwnd, GWL_EXSTYLE);
    if (exStyle & WS_EX_TOOLWINDOW) return TRUE;

    const QString title = titleOf(hwnd);
    if (title.isEmpty()) return TRUE;

    QVariantMap entry;
    entry[QStringLiteral("title")]     = title;
    entry[QStringLiteral("className")] = classOf(hwnd);
    ctx->list->append(entry);
    return TRUE;
}

}  // namespace

WindowPicker *WindowPicker::create(QQmlEngine *engine, QJSEngine *scriptEngine)
{
    Q_UNUSED(engine)
    Q_UNUSED(scriptEngine)
    return new WindowPicker();
}

WindowPicker::WindowPicker(QObject *parent)
    : QObject(parent)
{
}

QVariantList WindowPicker::listWindows() const
{
    QVariantList list;
    EnumCtx ctx{ &list };
    ::EnumWindows(&enumProc, reinterpret_cast<LPARAM>(&ctx));

    std::sort(list.begin(), list.end(), [](const QVariant &a, const QVariant &b) {
        return a.toMap().value(QStringLiteral("title")).toString().localeAwareCompare(
                   b.toMap().value(QStringLiteral("title")).toString()) < 0;
    });
    return list;
}

QString WindowPicker::foregroundWindowTitle() const
{
    HWND hwnd = ::GetForegroundWindow();
    if (!hwnd) return QString();
    return titleOf(hwnd);
}

QRect WindowPicker::virtualScreenGeometry() const
{
    const int x = ::GetSystemMetrics(SM_XVIRTUALSCREEN);
    const int y = ::GetSystemMetrics(SM_YVIRTUALSCREEN);
    const int w = ::GetSystemMetrics(SM_CXVIRTUALSCREEN);
    const int h = ::GetSystemMetrics(SM_CYVIRTUALSCREEN);
    return QRect(x, y, w, h);
}
