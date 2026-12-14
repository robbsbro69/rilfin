#include "imageurl.h"

#include <QUrl>

#include <algorithm>

ImageUrl::ImageUrl(QObject *parent)
    : QObject(parent)
{
}

qreal ImageUrl::pixelRatio() const
{
    return m_pixelRatio;
}

void ImageUrl::setPixelRatio(qreal pixelRatio)
{
    if (qFuzzyCompare(m_pixelRatio, pixelRatio)) {
        return;
    }
    m_pixelRatio = pixelRatio;
    emit pixelRatioChanged();
}

QString ImageUrl::build(const QString &itemId,
                        const QString &imageType,
                        int imageIndex,
                        const QString &tag,
                        int width,
                        int height,
                        int quality) const
{
    if (itemId.isEmpty() || imageType.isEmpty() || width <= 0 || height <= 0) {
        return QString();
    }

    const int pixelWidth = std::max(1, qRound(width * m_pixelRatio));
    const int pixelHeight = std::max(1, qRound(height * m_pixelRatio));
    const int pixelQuality = std::clamp(quality, 1, 100);

    const auto encode = [](const QString &value) {
        return QString::fromLatin1(QUrl::toPercentEncoding(value));
    };

    return QStringLiteral("image://jellyfin/%1/%2/%3/%4/%5/%6/%7")
        .arg(encode(itemId),
             encode(imageType),
             QString::number(imageIndex),
             QString::number(pixelWidth),
             QString::number(pixelHeight),
             QString::number(pixelQuality),
             encode(tag));
}
