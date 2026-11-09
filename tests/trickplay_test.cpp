#include "core/trickplay.h"

#include <QCoreApplication>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTextStream>

namespace {

QTextStream &out()
{
    static QTextStream stream(stdout);
    return stream;
}

QTextStream &err()
{
    static QTextStream stream(stderr);
    return stream;
}

int fail(const char *name, const QString &detail)
{
    err() << name << ": FAIL (" << detail << ")" << Qt::endl;
    return 1;
}

} // namespace

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);

    const QJsonObject item = QJsonDocument::fromJson(R"({
        "Trickplay": {
            "sourceA": {
                "640": {
                    "Width": 640, "Height": 360, "TileWidth": 4, "TileHeight": 4,
                    "ThumbnailCount": 40, "Interval": 10000
                },
                "320": {
                    "Width": 320, "Height": 180, "TileWidth": 5, "TileHeight": 5,
                    "ThumbnailCount": 40, "Interval": 10000
                }
            },
            "sourceB": {
                "160": {
                    "Width": 160, "Height": 90, "TileWidth": 5, "TileHeight": 5,
                    "ThumbnailCount": 10, "Interval": 5000
                }
            }
        }
    })").object();

    QString sourceId;
    const TrickplayInfo info = parseTrickplayInfo(item, QStringLiteral("sourceA"), &sourceId);
    if (sourceId != QStringLiteral("sourceA")) {
        return fail("source", sourceId);
    }
    if (info.width != 320 || info.height != 180 || info.tileWidth != 5 || info.tileHeight != 5
        || info.thumbnailCount != 40 || info.intervalMs != 10000) {
        return fail("parse", QStringLiteral("unexpected values"));
    }
    if (info.thumbnailIndexForSeconds(25.0) != 2) {
        return fail("thumbnail index", QString::number(info.thumbnailIndexForSeconds(25.0)));
    }
    if (info.tileIndexForThumbnail(24) != 0 || info.tileIndexForThumbnail(25) != 1) {
        return fail("tile index", QStringLiteral("unexpected tile"));
    }
    if (info.cellRectForThumbnail(25) != QRect(0, 0, 320, 180)) {
        return fail("cell rect", QStringLiteral("unexpected rect"));
    }
    if (info.tilePixelWidth() != 1600 || info.tilePixelHeight() != 900) {
        return fail("tile pixels", QStringLiteral("unexpected tile size"));
    }

    QString fallbackSource;
    const TrickplayInfo fallback =
        parseTrickplayInfo(item, QStringLiteral("missing"), &fallbackSource);
    if (fallbackSource != QStringLiteral("sourceA") || !fallback.isValid()) {
        return fail("fallback", QStringLiteral("missing source should use the first manifest"));
    }

    const TrickplayInfo empty = parseTrickplayInfo(QJsonObject(), QString());
    if (empty.isValid()) {
        return fail("empty", QStringLiteral("empty manifest should be invalid"));
    }

    out() << "trickplay parsing: ok" << Qt::endl;
    return 0;
}
