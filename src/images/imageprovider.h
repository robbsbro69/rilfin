#pragma once

#include <QByteArray>
#include <QCache>
#include <QHash>
#include <QImage>
#include <QMutex>
#include <QObject>
#include <QPointer>
#include <QQuickAsyncImageProvider>
#include <QQuickImageResponse>
#include <QSize>
#include <QString>
#include <QUrl>

#include <atomic>

class QNetworkAccessManager;
class QNetworkReply;
class QQuickTextureFactory;
class QThread;
class JellyfinImageProvider;
class ImageDiskCache;

class ImageLoader : public QObject
{
    Q_OBJECT

public:
    explicit ImageLoader(ImageDiskCache *cache, QObject *parent = nullptr);

    void start();
    void fetch(quint64 requestId,
               const QString &cacheKey,
               const QUrl &url,
               const QByteArray &authorization);

signals:
    void finished(quint64 requestId, const QImage &image, const QString &error);

private:
    QNetworkAccessManager *m_manager = nullptr;
    ImageDiskCache *m_cache = nullptr;
    QHash<QNetworkReply *, quint64> m_pending;
};

class CachedImageResponse : public QQuickImageResponse
{
    Q_OBJECT

public:
    explicit CachedImageResponse(const QImage &image);

    QQuickTextureFactory *textureFactory() const override;

private:
    QImage m_image;
};

class ErrorImageResponse : public QQuickImageResponse
{
    Q_OBJECT

public:
    explicit ErrorImageResponse(const QString &error);

    QQuickTextureFactory *textureFactory() const override;
    QString errorString() const override;

private:
    QString m_error;
};

class JellyfinImageProvider : public QQuickAsyncImageProvider
{
public:
    struct CacheStats
    {
        int costKb = 0;
        int count = 0;
        int limitKb = 0;
        int trickplayCostKb = 0;
        int trickplayCount = 0;
        int trickplayLimitKb = 0;
        int requests = 0;
        int finished = 0;
        int errors = 0;
    };

    explicit JellyfinImageProvider(ImageDiskCache *cache);
    ~JellyfinImageProvider() override;

    QQuickImageResponse *requestImageResponse(const QString &id,
                                              const QSize &requestedSize) override;

    void setAuth(const QString &serverUrl, const QString &deviceId, const QString &token);
    void cacheImage(const QString &id, const QImage &image);
    void clearTrickplayCache();
    void noteFinished(bool ok);
    CacheStats cacheStats() const;

private:
    struct Auth
    {
        QString serverUrl;
        QString deviceId;
        QString token;
    };

    mutable QMutex m_mutex;
    QCache<QString, QImage> m_cache;
    QCache<QString, QImage> m_trickplayCache;
    Auth m_auth;
    QThread *m_thread = nullptr;
    ImageLoader *m_loader = nullptr;
    ImageDiskCache *m_diskCache = nullptr;
    std::atomic<quint64> m_nextRequestId{ 1 };
    std::atomic<int> m_requests{ 0 };
    std::atomic<int> m_finished{ 0 };
    std::atomic<int> m_errors{ 0 };
};

class JellyfinImageResponse : public QQuickImageResponse
{
    Q_OBJECT

public:
    JellyfinImageResponse(quint64 requestId,
                          QString cacheKey,
                          QPointer<JellyfinImageProvider> provider,
                          ImageLoader *loader);

    QQuickTextureFactory *textureFactory() const override;
    QString errorString() const override;
    void cancel() override;

private:
    QString m_cacheKey;
    QPointer<JellyfinImageProvider> m_provider;
    QImage m_image;
    QString m_error;
    bool m_canceled = false;
};
