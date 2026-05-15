#pragma once

#include <QObject>
#include <QRect>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>
#include <QQmlEngine>

// QML-facing helpers that wrap a few Win32 window-enumeration APIs used by
// the Window / Region recording modes.
//   - listWindows()            : enumerates visible top-level windows with
//                                 non-empty titles (for the Application Window
//                                 picker dialog).
//   - foregroundWindowTitle()  : returns the title of the window currently in
//                                 the foreground (used by the 3-second game
//                                 recording countdown).
//   - virtualScreenGeometry()  : returns the full multi-monitor virtual
//                                 desktop rectangle, used to size the
//                                 transparent RegionSelector overlay.
class WindowPicker : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

public:
    static WindowPicker *create(QQmlEngine *engine, QJSEngine *scriptEngine);

    explicit WindowPicker(QObject *parent = nullptr);

    // Returns a list of { title, className } objects for every visible
    // top-level window that has a non-empty title. Sorted by title.
    Q_INVOKABLE QVariantList listWindows() const;

    // Returns the exact title text of the window currently holding focus.
    // Empty if the foreground window has no title or can't be queried.
    Q_INVOKABLE QString foregroundWindowTitle() const;

    // Returns the full virtual desktop rectangle (all monitors combined) as
    // a QRect. Useful to size a full-screen overlay window.
    Q_INVOKABLE QRect virtualScreenGeometry() const;
};
