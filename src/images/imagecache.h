#pragma once

#include <QByteArray>
#include <QMutex>
#include <QObject>
#include <QString>

class ImageDiskCache : public QObject
{
    Q_OBJECT

public:
    explicit ImageDiskCache(QObject *parent = nullptr);

    QString directory() const;

    QByteArray read(const QString &key);
    void write(const QString &key, const QByteArray &data);

    qint64 sizeBytes() const;
    qint64 limitBytes() const;
    void setLimitBytes(qint64 bytes);
    void clear();

signals:
    void changed();

private:
    QString pathForKey(const QString &key) const;
    void trimLocked();

    mutable QMutex m_mutex;
    QString m_directory;
    qint64 m_limitBytes = 512LL * 1024LL * 1024LL;
};
