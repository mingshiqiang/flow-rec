#include "VideoLibrary.h"

#include <QDateTime>
#include <QDesktopServices>
#include <QDir>
#include <QFileInfo>
#include <QProcess>
#include <QSettings>
#include <QStandardPaths>
#include <QUrl>
#include <QVariantMap>

namespace {
constexpr auto kOutputDirKey = "recording/outputDir";
}

VideoLibrary *VideoLibrary::create(QQmlEngine *engine, QJSEngine *scriptEngine)
{
    Q_UNUSED(engine)
    Q_UNUSED(scriptEngine)
    auto *lib = new VideoLibrary();
    lib->refresh();
    return lib;
}

VideoLibrary::VideoLibrary(QObject *parent)
    : QObject(parent)
{
}

QString VideoLibrary::currentOutputDir() const
{
    QSettings s(QStringLiteral("FlowRec"), QStringLiteral("FlowRecClient"));
    return s.value(QString::fromLatin1(kOutputDirKey),
                   QStandardPaths::writableLocation(QStandardPaths::MoviesLocation))
        .toString();
}

QString VideoLibrary::humanSize(qint64 bytes)
{
    constexpr double KB = 1024.0;
    constexpr double MB = 1024.0 * 1024.0;
    constexpr double GB = 1024.0 * 1024.0 * 1024.0;
    if (bytes >= GB) return QString::number(bytes / GB, 'f', 2) + QStringLiteral(" GB");
    if (bytes >= MB) return QString::number(bytes / MB, 'f', 2) + QStringLiteral(" MB");
    if (bytes >= KB) return QString::number(bytes / KB, 'f', 2) + QStringLiteral(" KB");
    return QString::number(bytes) + QStringLiteral(" B");
}

void VideoLibrary::refresh()
{
    const QString dir = currentOutputDir();
    QDir d(dir);
    QVariantList next;

    if (d.exists()) {
        const QStringList filters{QStringLiteral("*.mp4"), QStringLiteral("*.mkv")};
        const auto entries = d.entryInfoList(filters, QDir::Files, QDir::Time);
        next.reserve(entries.size());
        for (const QFileInfo &fi : entries) {
            QVariantMap row;
            row.insert(QStringLiteral("name"), fi.completeBaseName());
            row.insert(QStringLiteral("path"), fi.absoluteFilePath());
            row.insert(QStringLiteral("sizeBytes"), fi.size());
            row.insert(QStringLiteral("sizeText"), humanSize(fi.size()));
            row.insert(QStringLiteral("durationSec"), 0);
            row.insert(QStringLiteral("durationText"), QStringLiteral("--:--:--"));
            row.insert(QStringLiteral("mtimeText"),
                       fi.lastModified().toString(QStringLiteral("yyyy-MM-dd HH:mm:ss")));
            next.append(row);
        }
    }

    m_items = next;
    emit itemsChanged();
}

bool VideoLibrary::remove(const QString &path)
{
    if (path.isEmpty()) return false;
    QFile f(path);
    const bool ok = f.remove();
    if (ok) refresh();
    return ok;
}

bool VideoLibrary::rename(const QString &path, const QString &newBaseName)
{
    if (path.isEmpty() || newBaseName.isEmpty()) return false;
    QFileInfo fi(path);
    if (!fi.exists()) return false;

    // Keep original suffix; sanitize away separators just in case.
    QString clean = newBaseName;
    clean.remove(QLatin1Char('/'));
    clean.remove(QLatin1Char('\\'));
    clean = clean.trimmed();
    if (clean.isEmpty()) return false;

    const QString target = fi.absolutePath() + QLatin1Char('/') + clean
                           + QLatin1Char('.') + fi.suffix();
    if (target == path) return true;

    const bool ok = QFile::rename(path, target);
    if (ok) refresh();
    return ok;
}

void VideoLibrary::openFolder()
{
    const QString dir = currentOutputDir();
    QDir().mkpath(dir);
    QDesktopServices::openUrl(QUrl::fromLocalFile(dir));
}

void VideoLibrary::revealInExplorer(const QString &path)
{
    if (path.isEmpty()) {
        openFolder();
        return;
    }
#ifdef Q_OS_WIN
    const QString native = QDir::toNativeSeparators(path);
    QStringList args;
    args << QStringLiteral("/select,") << native;
    QProcess::startDetached(QStringLiteral("explorer"), args);
#else
    const QFileInfo fi(path);
    QDesktopServices::openUrl(QUrl::fromLocalFile(fi.absolutePath()));
#endif
}

void VideoLibrary::openFile(const QString &path)
{
    if (path.isEmpty()) return;
    QDesktopServices::openUrl(QUrl::fromLocalFile(path));
}
