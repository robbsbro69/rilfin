#pragma once

#include <QJsonObject>
#include <QRect>
#include <QString>

struct TrickplayInfo
{
    int width = 0;
    int height = 0;
    int tileWidth = 0;
    int tileHeight = 0;
    int thumbnailCount = 0;
    int intervalMs = 0;

    bool isValid() const;
    int thumbnailsPerTile() const;
    int tilePixelWidth() const;
    int tilePixelHeight() const;
    int thumbnailIndexForSeconds(double seconds) const;
    int tileIndexForThumbnail(int thumbnailIndex) const;
    QRect cellRectForThumbnail(int thumbnailIndex) const;
};

TrickplayInfo parseTrickplayInfo(const QJsonObject &item,
                                 const QString &mediaSourceId,
                                 QString *resolvedSourceId = nullptr);
