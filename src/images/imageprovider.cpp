#include "imageprovider.h"

#include "core/apiclient.h"
#include "imagecache.h"

#include <QMetaObject>
#include <QMutexLocker>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QQuickTextureFactory>
#include <QStringList>
#include <QThread>
#include <QTimer>
#include <QUrlQuery>

#include <utility>

namespace {

int primaryCacheBudgetKb()
{
    bool ok = false;
    const int value = qEnvironmentVariableIntValue("RILFIN_IMAGE_CACHE_KB", &ok);
    if (!ok) {
        return 12 * 1024;
    }
    return qBound(0, value, 64 * 1024);
}

QUrl buildImageUrl(const QString &serverUrl,
                   const QString &itemId,
                   const QString &imageType,
                   int imageIndex,
                   int width,
                   int height,
                   int quality,
                   const QString &tag)
{
    QUrl url(serverUrl);
    QString basePath = url.path();
    while (basePath.endsWith('/')) {
        basePath.chop(1);
    }
    url.setPath(basePath
                + QStringLiteral("/Items/%1/Images/%2/%3")
                      .arg(itemId, imageType)
                      .arg(imageIndex));

    QUrlQuery query;
    query.addQueryItem(QStringLiteral("fillWidth"), QString::number(width));
    query.addQueryItem(QStringLiteral("fillHeight"), QString::number(height));
    query.addQueryItem(QStringLiteral("quality"), QString::number(quality));
    if (!tag.isEmpty()) {
        query.addQueryItem(QStringLiteral("tag"), tag);
    }
    url.setQuery(query);
    return url;
}

QUrl buildTrickplayUrl(const QString &serverUrl,
                       const QString &itemId,
                       const QString &mediaSourceId,
                       int width,
                       int index)
{
    QUrl url(serverUrl);
    QString basePath = url.path();
    while (basePath.endsWith('/')) {
        basePath.chop(1);
    }
    url.setPath(basePath
                + QStringLiteral("/Videos/%1/Trickplay/%2/%3.jpg")
                      .arg(itemId)
                      .arg(width)
                      .arg(index));
    if (!mediaSourceId.isEmpty()) {
        QUrlQuery query;
        query.addQueryItem(QStringLiteral("mediaSourceId"), mediaSourceId);
        url.setQuery(query);
    }
    return url;
}

} // namespace

ImageLoader::ImageLoader(ImageDiskCache *cache, QObject *parent)
    : QObject(parent)
    , m_cache(cache)
{
}

void ImageLoader::start()
{
    m_manager = new QNetworkAccessManager(this);
}

void ImageLoader::fetch(quint64 requestId,
                        const QString &cacheKey,
                        const QUrl &url,
                        const QByteArray &authorization)
{
    if (!m_manager) {
        emit finished(requestId, QImage(), QStringLiteral("Image loader is not running."));
        return;
    }

    if (m_cache) {
        const QByteArray cached = m_cache->read(cacheKey);
        if (!cached.isEmpty()) {
            const QImage image = QImage::fromData(cached);
            if (!image.isNull()) {
                emit finished(requestId, image, QString());
                return;
            }
        }
    }

    QNetworkRequest request(url);
    request.setRawHeader("Authorization", authorization);
    request.setRawHeader("Accept", "image/*");
    request.setTransferTimeout(20000);

    QNetworkReply *reply = m_manager->get(request);
    m_pending.insert(reply, requestId);
    connect(reply, &QNetworkReply::finished, this, [this, reply, cacheKey] {
        const quint64 requestId = m_pending.take(reply);
        QImage image;
        QString error;

        if (reply->error() == QNetworkReply::NoError) {
            const QByteArray data = reply->readAll();
            image = QImage::fromData(data);
            if (image.isNull()) {
                error = QStringLiteral("Invalid image data.");
            } else if (m_cache) {
                m_cache->write(cacheKey, data);
            }
        } else {
            error = reply->errorString();
        }

        reply->deleteLater();
        emit finished(requestId, image, error);
    });
}

CachedImageResponse::CachedImageResponse(const QImage &image)
    : m_image(image)
{
    QTimer::singleShot(0, this, [this] { emit finished(); });
}

QQuickTextureFactory *CachedImageResponse::textureFactory() const
{
    return QQuickTextureFactory::textureFactoryForImage(m_image);
}

ErrorImageResponse::ErrorImageResponse(const QString &error)
    : m_error(error)
{
    QTimer::singleShot(0, this, [this] { emit finished(); });
}

QQuickTextureFactory *ErrorImageResponse::textureFactory() const
{
    return QQuickTextureFactory::textureFactoryForImage(QImage());
}

QString ErrorImageResponse::errorString() const
{
    return m_error;
}

JellyfinImageProvider::JellyfinImageProvider(ImageDiskCache *diskCache)
    : m_cache(primaryCacheBudgetKb())
    , m_trickplayCache(24 * 1024)
    , m_diskCache(diskCache)
{
    m_thread = new QThread(this);
    m_loader = new ImageLoader(m_diskCache);
    m_loader->moveToThread(m_thread);
    connect(m_thread, &QThread::started, m_loader, &ImageLoader::start);
    m_thread->start();
}

JellyfinImageProvider::~JellyfinImageProvider()
{
    if (!m_thread) {
        return;
    }

    if (m_thread->isRunning()) {
        QMetaObject::invokeMethod(
            m_loader, [loader = m_loader] { delete loader; }, Qt::BlockingQueuedConnection);
        m_loader = nullptr;
        m_thread->quit();
        m_thread->wait();
    } else {
        delete m_loader;
        m_loader = nullptr;
    }
}

QQuickImageResponse *JellyfinImageProvider::requestImageResponse(const QString &id,
                                                                 const QSize &requestedSize)
{
    Q_UNUSED(requestedSize);

    const QStringList parts = id.split(QLatin1Char('/'), Qt::KeepEmptyParts);
    const bool trickplay = !parts.isEmpty() && parts.first() == QStringLiteral("trickplay");
    const auto decode = [](const QString &value) {
        return QUrl::fromPercentEncoding(value.toUtf8());
    };

    QString itemId;
    QString imageType;
    QString tag;
    QString mediaSourceId;
    int imageIndex = 0;
    int width = 0;
    int height = 0;
    int quality = 0;

    if (trickplay) {
        if (parts.size() < 5) {
            return new ErrorImageResponse(QStringLiteral("Invalid image request."));
        }
        itemId = decode(parts.at(1));
        mediaSourceId = decode(parts.at(2));
        width = parts.at(3).toInt();
        imageIndex = parts.at(4).toInt();
        if (itemId.isEmpty() || width <= 0 || imageIndex < 0) {
            return new ErrorImageResponse(QStringLiteral("Invalid image request."));
        }
    } else {
        if (parts.size() < 7) {
            return new ErrorImageResponse(QStringLiteral("Invalid image request."));
        }
        itemId = decode(parts.at(0));
        imageType = decode(parts.at(1));
        imageIndex = parts.at(2).toInt();
        width = parts.at(3).toInt();
        height = parts.at(4).toInt();
        quality = parts.at(5).toInt();
        tag = decode(parts.mid(6).join(QLatin1Char('/')));
        if (itemId.isEmpty() || imageType.isEmpty() || width <= 0 || height <= 0) {
            return new ErrorImageResponse(QStringLiteral("Invalid image request."));
        }
    }

    Auth auth;
    {
        QMutexLocker locker(&m_mutex);
        QCache<QString, QImage> &cache = trickplay ? m_trickplayCache : m_cache;
        if (QImage *cached = cache.object(id)) {
            return new CachedImageResponse(*cached);
        }
        auth = m_auth;
    }

    if (auth.serverUrl.isEmpty() || auth.token.isEmpty()) {
        return new ErrorImageResponse(QStringLiteral("Not signed in."));
    }

    const QUrl url = trickplay
        ? buildTrickplayUrl(auth.serverUrl, itemId, mediaSourceId, width, imageIndex)
        : buildImageUrl(auth.serverUrl, itemId, imageType, imageIndex, width, height,
                        quality, tag);
    const QByteArray authorization = ApiClient::makeAuthorizationHeader(
        auth.deviceId, auth.token, QStringLiteral(RILFIN_VERSION));
    const quint64 requestId = m_nextRequestId.fetch_add(1);
    m_requests.fetch_add(1);

    auto *response = new JellyfinImageResponse(requestId, id, this, m_loader);
    QMetaObject::invokeMethod(
        m_loader,
        [loader = m_loader, requestId, id, url, authorization] {
            loader->fetch(requestId, id, url, authorization);
        },
        Qt::QueuedConnection);
    return response;
}

void JellyfinImageProvider::setAuth(const QString &serverUrl,
                                    const QString &deviceId,
                                    const QString &token)
{
    QMutexLocker locker(&m_mutex);
    if (m_auth.serverUrl == serverUrl && m_auth.deviceId == deviceId && m_auth.token == token) {
        return;
    }
    m_auth.serverUrl = serverUrl;
    m_auth.deviceId = deviceId;
    m_auth.token = token;
    m_cache.clear();
    m_trickplayCache.clear();
}

void JellyfinImageProvider::noteFinished(bool ok)
{
    m_finished.fetch_add(1);
    if (!ok) {
        m_errors.fetch_add(1);
    }
}

void JellyfinImageProvider::cacheImage(const QString &id, const QImage &image)
{
    if (image.isNull()) {
        return;
    }

    const int cost = qMax(1, static_cast<int>(image.sizeInBytes() / 1024));
    if (cost > 8192) {
        return;
    }

    QMutexLocker locker(&m_mutex);
    QCache<QString, QImage> &cache =
        id.startsWith(QStringLiteral("trickplay/")) ? m_trickplayCache : m_cache;
    if (&cache == &m_cache && cost > 2048) {
        return;
    }
    cache.insert(id, new QImage(image), cost);
}

void JellyfinImageProvider::clearTrickplayCache()
{
    QMutexLocker locker(&m_mutex);
    m_trickplayCache.clear();
}

JellyfinImageProvider::CacheStats JellyfinImageProvider::cacheStats() const
{
    QMutexLocker locker(&m_mutex);
    CacheStats stats;
    stats.costKb = m_cache.totalCost();
    stats.count = m_cache.size();
    stats.limitKb = m_cache.maxCost();
    stats.trickplayCostKb = m_trickplayCache.totalCost();
    stats.trickplayCount = m_trickplayCache.size();
    stats.trickplayLimitKb = m_trickplayCache.maxCost();
    stats.requests = m_requests.load();
    stats.finished = m_finished.load();
    stats.errors = m_errors.load();
    return stats;
}

JellyfinImageResponse::JellyfinImageResponse(quint64 requestId,
                                             QString cacheKey,
                                             QPointer<JellyfinImageProvider> provider,
                                             ImageLoader *loader)
    : m_cacheKey(std::move(cacheKey))
    , m_provider(std::move(provider))
{
    connect(loader, &ImageLoader::finished, this,
            [this, requestId](quint64 id, const QImage &image, const QString &error) {
                if (id != requestId || m_canceled) {
                    return;
                }
                if (image.isNull()) {
                    m_error = error;
                } else {
                    m_image = image;
                    if (m_provider) {
                        m_provider->cacheImage(m_cacheKey, image);
                    }
                }
                if (m_provider) {
                    m_provider->noteFinished(!image.isNull());
                }
                emit finished();
            },
            Qt::QueuedConnection);
}

QQuickTextureFactory *JellyfinImageResponse::textureFactory() const
{
    return QQuickTextureFactory::textureFactoryForImage(m_image);
}

QString JellyfinImageResponse::errorString() const
{
    return m_error;
}

void JellyfinImageResponse::cancel()
{
    m_canceled = true;
}
