#include "imagecache.h"

#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QMutexLocker>
#include <QSaveFile>
#include <QStandardPaths>

#include <algorithm>

ImageDiskCache::ImageDiskCache(QObject *parent)
    : QObject(parent)
{
    QString cacheHome = qEnvironmentVariable("XDG_CACHE_HOME");
    if (cacheHome.isEmpty() || !QDir::isAbsolutePath(cacheHome)) {
        cacheHome = QStandardPaths::writableLocation(QStandardPaths::GenericCacheLocation);
    }
    m_directory = QDir(cacheHome).filePath(QStringLiteral("rilfin/images"));
    QDir().mkpath(m_directory);
}

QString ImageDiskCache::directory() const
{
    QMutexLocker locker(&m_mutex);
    return m_directory;
}

QString ImageDiskCache::pathForKey(const QString &key) const
{
    const QByteArray hash =
        QCryptographicHash::hash(key.toUtf8(), QCryptographicHash::Sha1).toHex();
    return QDir(m_directory).filePath(QString::fromLatin1(hash) + QStringLiteral(".img"));
}

QByteArray ImageDiskCache::read(const QString &key)
{
    QMutexLocker locker(&m_mutex);
    const QString path = pathForKey(key);
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return {};
    }
    const QByteArray data = file.readAll();
    file.setFileTime(QDateTime::currentDateTime(), QFileDevice::FileModificationTime);
    return data;
}

void ImageDiskCache::write(const QString &key, const QByteArray &data)
{
    if (data.isEmpty()) {
        return;
    }

    QMutexLocker locker(&m_mutex);
    QDir().mkpath(m_directory);

    QSaveFile file(pathForKey(key));
    if (!file.open(QIODevice::WriteOnly)) {
        return;
    }
    if (file.write(data) != data.size()) {
        file.cancelWriting();
        return;
    }
    if (!file.commit()) {
        return;
    }

    trimLocked();
    locker.unlock();
    emit changed();
}

qint64 ImageDiskCache::sizeBytes() const
{
    QMutexLocker locker(&m_mutex);
    qint64 total = 0;
    const QDir dir(m_directory);
    const QFileInfoList entries =
        dir.entryInfoList({ QStringLiteral("*.img") }, QDir::Files, QDir::NoSort);
    for (const QFileInfo &entry : entries) {
        total += entry.size();
    }
    return total;
}

qint64 ImageDiskCache::limitBytes() const
{
    QMutexLocker locker(&m_mutex);
    return m_limitBytes;
}

void ImageDiskCache::setLimitBytes(qint64 bytes)
{
    {
        QMutexLocker locker(&m_mutex);
        m_limitBytes = qMax<qint64>(32LL * 1024LL * 1024LL, bytes);
        trimLocked();
    }
    emit changed();
}

void ImageDiskCache::clear()
{
    {
        QMutexLocker locker(&m_mutex);
        const QDir dir(m_directory);
        const QFileInfoList entries =
            dir.entryInfoList({ QStringLiteral("*.img") }, QDir::Files, QDir::NoSort);
        for (const QFileInfo &entry : entries) {
            QFile::remove(entry.absoluteFilePath());
        }
    }
    emit changed();
}

void ImageDiskCache::trimLocked()
{
    const QDir dir(m_directory);
    QFileInfoList entries =
        dir.entryInfoList({ QStringLiteral("*.img") }, QDir::Files, QDir::NoSort);
    if (entries.isEmpty()) {
        return;
    }

    qint64 total = 0;
    for (const QFileInfo &entry : entries) {
        total += entry.size();
    }
    if (total <= m_limitBytes) {
        return;
    }

    std::sort(entries.begin(), entries.end(), [](const QFileInfo &a, const QFileInfo &b) {
        return a.lastModified() < b.lastModified();
    });

    for (const QFileInfo &entry : entries) {
        if (total <= m_limitBytes) {
            break;
        }
        const qint64 size = entry.size();
        if (QFile::remove(entry.absoluteFilePath())) {
            total -= size;
        }
    }
}
