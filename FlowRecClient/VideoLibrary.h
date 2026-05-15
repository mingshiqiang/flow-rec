#pragma once

#include <QObject>
#include <QQmlEngine>
#include <QJSEngine>
#include <QString>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

// QML-facing library of previously-recorded videos. Scans the configured
// output directory for mp4/mkv files and publishes metadata for the list
// view. Kept intentionally simple: refreshes on demand rather than
// watching the filesystem.
class VideoLibrary : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    Q_PROPERTY(QVariantList items READ items NOTIFY itemsChanged)

public:
    static VideoLibrary *create(QQmlEngine *engine, QJSEngine *scriptEngine);

    explicit VideoLibrary(QObject *parent = nullptr);

    QVariantList items() const { return m_items; }

    Q_INVOKABLE void refresh();
    Q_INVOKABLE bool remove(const QString &path);
    Q_INVOKABLE bool rename(const QString &path, const QString &newBaseName);
    Q_INVOKABLE void openFolder();
    Q_INVOKABLE void revealInExplorer(const QString &path);
    Q_INVOKABLE void openFile(const QString &path);

signals:
    void itemsChanged();

private:
    QString currentOutputDir() const;
    static QString humanSize(qint64 bytes);

    QVariantList m_items;
};
