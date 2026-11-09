#include "trickplay.h"

#include <QJsonValue>
#include <QStringList>

#include <algorithm>

bool TrickplayInfo::isValid() const
{
    return width > 0 && height > 0 && tileWidth > 0 && tileHeight > 0
        && thumbnailCount > 0 && intervalMs > 0;
}

int TrickplayInfo::thumbnailsPerTile() const
{
    return tileWidth * tileHeight;
}

int TrickplayInfo::tilePixelWidth() const
{
    return width * tileWidth;
}

int TrickplayInfo::tilePixelHeight() const
{
    return height * tileHeight;
}

int TrickplayInfo::thumbnailIndexForSeconds(double seconds) const
{
    if (!isValid()) {
        return 0;
    }
    const int index = static_cast<int>((qMax(0.0, seconds) * 1000.0) / intervalMs);
    return std::clamp(index, 0, thumbnailCount - 1);
}

int TrickplayInfo::tileIndexForThumbnail(int thumbnailIndex) const
{
    if (!isValid()) {
        return 0;
    }
    const int clamped = std::clamp(thumbnailIndex, 0, thumbnailCount - 1);
    return clamped / thumbnailsPerTile();
}

QRect TrickplayInfo::cellRectForThumbnail(int thumbnailIndex) const
{
    if (!isValid()) {
        return {};
    }
    const int clamped = std::clamp(thumbnailIndex, 0, thumbnailCount - 1);
    const int column = clamped % tileWidth;
    const int row = (clamped / tileWidth) % tileHeight;
    return QRect(column * width, row * height, width, height);
}

TrickplayInfo parseTrickplayInfo(const QJsonObject &item,
                                 const QString &mediaSourceId,
                                 QString *resolvedSourceId)
{
    if (resolvedSourceId) {
        resolvedSourceId->clear();
    }

    const QJsonObject manifest = item.value(QStringLiteral("Trickplay")).toObject();
    if (manifest.isEmpty()) {
        return {};
    }

    QString sourceId = mediaSourceId;
    if (sourceId.isEmpty() || !manifest.contains(sourceId)) {
        sourceId = manifest.keys().value(0);
    }
    if (sourceId.isEmpty()) {
        return {};
    }

    const QJsonObject widths = manifest.value(sourceId).toObject();
    if (widths.isEmpty()) {
        return {};
    }

    QList<int> available;
    for (const QString &key : widths.keys()) {
        bool ok = false;
        const int width = key.toInt(&ok);
        if (ok && width > 0) {
            available.append(width);
        }
    }
    if (available.isEmpty()) {
        return {};
    }
    std::sort(available.begin(), available.end());

    int chosen = available.first();
    for (int width : std::as_const(available)) {
        if (width <= 400) {
            chosen = width;
        }
    }

    const QJsonObject object = widths.value(QString::number(chosen)).toObject();
    TrickplayInfo info;
    info.width = object.value(QStringLiteral("Width")).toInt(chosen);
    info.height = object.value(QStringLiteral("Height")).toInt();
    info.tileWidth = object.value(QStringLiteral("TileWidth")).toInt();
    info.tileHeight = object.value(QStringLiteral("TileHeight")).toInt();
    info.thumbnailCount = object.value(QStringLiteral("ThumbnailCount")).toInt();
    info.intervalMs = object.value(QStringLiteral("Interval")).toInt();
    if (!info.isValid()) {
        return {};
    }

    if (resolvedSourceId) {
        *resolvedSourceId = sourceId;
    }
    return info;
}
