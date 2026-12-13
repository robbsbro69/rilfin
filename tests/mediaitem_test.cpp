#include "models/mediaitem.h"
#include "models/mediaitemmodel.h"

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

MediaItem parse(const char *json)
{
    return MediaItem::fromJson(QJsonDocument::fromJson(json).object());
}

} // namespace

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);

    // A series with no poster at all: Jellyfin's clients use the backdrop, so
    // the tile must request the backdrop with the backdrop tag and type.
    const MediaItem backdropOnly = parse(R"({
        "Id": "series1",
        "Name": "Madam Inspector",
        "Type": "Series",
        "ImageTags": {},
        "BackdropImageTags": ["backdrop-tag"]
    })");
    if (!backdropOnly.primaryTag.isEmpty()) {
        return fail("backdrop-only primary", backdropOnly.primaryTag);
    }
    if (backdropOnly.posterItemId != QStringLiteral("series1")
        || backdropOnly.posterTag != QStringLiteral("backdrop-tag")
        || backdropOnly.posterImageType != QStringLiteral("Backdrop")) {
        return fail("backdrop-only poster",
                    backdropOnly.posterItemId + QLatin1Char('/')
                        + backdropOnly.posterTag + QLatin1Char('/')
                        + backdropOnly.posterImageType);
    }

    // An own primary image stays a poster image.
    const MediaItem withPoster = parse(R"({
        "Id": "movie1",
        "Name": "Movie",
        "Type": "Movie",
        "ImageTags": {"Primary": "poster-tag"},
        "BackdropImageTags": ["backdrop-tag"]
    })");
    if (withPoster.posterItemId != QStringLiteral("movie1")
        || withPoster.posterTag != QStringLiteral("poster-tag")
        || withPoster.posterImageType != QStringLiteral("Primary")) {
        return fail("own poster", withPoster.posterImageType);
    }

    // An inherited thumb is an image of type Thumb, not Primary.
    const MediaItem withThumb = parse(R"({
        "Id": "episode1",
        "Name": "Episode 1",
        "Type": "Episode",
        "ParentThumbItemId": "season1",
        "ParentThumbImageTag": "thumb-tag"
    })");
    if (withThumb.primaryTag != QStringLiteral("thumb-tag")
        || withThumb.primaryImageType != QStringLiteral("Thumb")
        || withThumb.posterImageType != QStringLiteral("Thumb")) {
        return fail("thumb fallback",
                    withThumb.primaryImageType + QLatin1Char('/')
                        + withThumb.posterImageType);
    }

    // Episodes prefer their series poster when they have no own primary.
    const MediaItem episode = parse(R"({
        "Id": "episode2",
        "Name": "Episode 2",
        "Type": "Episode",
        "SeriesId": "series1",
        "SeriesPrimaryImageTag": "series-tag",
        "BackdropImageTags": ["episode-backdrop"]
    })");
    if (episode.posterItemId != QStringLiteral("series1")
        || episode.posterTag != QStringLiteral("series-tag")
        || episode.posterImageType != QStringLiteral("Primary")) {
        return fail("episode poster",
                    episode.posterItemId + QLatin1Char('/') + episode.posterImageType);
    }

    // Nothing at all: no image, tile shows the placeholder.
    const MediaItem empty = parse(R"({
        "Id": "series2",
        "Name": "No artwork",
        "Type": "Series",
        "ImageTags": {}
    })");
    if (!empty.posterTag.isEmpty() || !empty.posterItemId.isEmpty()) {
        return fail("no artwork", empty.posterTag);
    }

    // The model exposes the matching type with the id and tag.
    MediaItemModel model(MediaItemModel::Presentation::Library);
    model.setItems({ backdropOnly, withPoster });
    if (model.rowCount() != 2) {
        return fail("model rows", QString::number(model.rowCount()));
    }
    const QModelIndex first = model.index(0, 0);
    if (model.data(first, MediaItemModel::ImageTypeRole).toString()
            != QStringLiteral("Backdrop")
        || model.data(first, MediaItemModel::ImageTagRole).toString()
            != QStringLiteral("backdrop-tag")
        || model.data(first, MediaItemModel::ImageItemIdRole).toString()
            != QStringLiteral("series1")) {
        return fail("model backdrop roles",
                    model.data(first, MediaItemModel::ImageTypeRole).toString());
    }
    const QModelIndex second = model.index(1, 0);
    if (model.data(second, MediaItemModel::ImageTypeRole).toString()
        != QStringLiteral("Primary")) {
        return fail("model poster role",
                    model.data(second, MediaItemModel::ImageTypeRole).toString());
    }

    out() << "all media item checks passed" << Qt::endl;
    return 0;
}
