#include "mediaitem.h"

#include <QDate>
#include <QJsonArray>
#include <QJsonValue>
#include <QLocale>
#include <QStringList>

#include <algorithm>
#include <utility>

namespace {

QString firstString(const QJsonArray &array)
{
    if (array.isEmpty()) {
        return QString();
    }
    return array.first().toString();
}

QStringList stringList(const QJsonArray &array)
{
    QStringList values;
    for (const QJsonValue &value : array) {
        const QString text = value.toString();
        if (!text.isEmpty()) {
            values.append(text);
        }
    }
    return values;
}

QString languageName(const QString &code)
{
    const QString normalized = code.trimmed().toLower();
    static const QMap<QString, QString> names{
        { QStringLiteral("en"), QStringLiteral("English") },
        { QStringLiteral("eng"), QStringLiteral("English") },
        { QStringLiteral("ja"), QStringLiteral("Japanese") },
        { QStringLiteral("jpn"), QStringLiteral("Japanese") },
        { QStringLiteral("ko"), QStringLiteral("Korean") },
        { QStringLiteral("kor"), QStringLiteral("Korean") },
        { QStringLiteral("hi"), QStringLiteral("Hindi") },
        { QStringLiteral("hin"), QStringLiteral("Hindi") },
        { QStringLiteral("es"), QStringLiteral("Spanish") },
        { QStringLiteral("spa"), QStringLiteral("Spanish") },
        { QStringLiteral("fr"), QStringLiteral("French") },
        { QStringLiteral("fre"), QStringLiteral("French") },
        { QStringLiteral("de"), QStringLiteral("German") },
        { QStringLiteral("ger"), QStringLiteral("German") },
        { QStringLiteral("it"), QStringLiteral("Italian") },
        { QStringLiteral("ita"), QStringLiteral("Italian") },
        { QStringLiteral("pt"), QStringLiteral("Portuguese") },
        { QStringLiteral("por"), QStringLiteral("Portuguese") },
        { QStringLiteral("ru"), QStringLiteral("Russian") },
        { QStringLiteral("rus"), QStringLiteral("Russian") },
        { QStringLiteral("zh"), QStringLiteral("Chinese") },
        { QStringLiteral("chi"), QStringLiteral("Chinese") },
        { QStringLiteral("ar"), QStringLiteral("Arabic") },
        { QStringLiteral("ara"), QStringLiteral("Arabic") },
        { QStringLiteral("und"), QStringLiteral("Unknown") },
        { QStringLiteral("unknown"), QStringLiteral("Unknown") },
    };
    if (normalized.isEmpty()) {
        return QString();
    }
    return names.value(normalized, code);
}

QString formatSize(qint64 bytes)
{
    if (bytes <= 0) {
        return QString();
    }
    const double gib = static_cast<double>(bytes) / (1024.0 * 1024.0 * 1024.0);
    if (gib >= 1.0) {
        return QStringLiteral("%1 GB").arg(gib, 0, 'f', gib >= 10.0 ? 0 : 1);
    }
    const double mib = static_cast<double>(bytes) / (1024.0 * 1024.0);
    return QStringLiteral("%1 MB").arg(qRound(mib));
}

QString formatBitrate(qint64 bitsPerSecond)
{
    if (bitsPerSecond <= 0) {
        return QString();
    }
    const double mbps = static_cast<double>(bitsPerSecond) / 1000000.0;
    if (mbps < 1.0) {
        return QStringLiteral("%1 kbps").arg(qRound(mbps * 1000.0));
    }
    return QStringLiteral("%1 Mbps").arg(mbps, 0, 'f', mbps >= 10.0 ? 0 : 1);
}

QString resolutionLabelFor(int width, int height)
{
    if (width >= 3800 || height >= 2100) {
        return QStringLiteral("4K");
    }
    if (height >= 1000) {
        return QStringLiteral("1080p");
    }
    if (height >= 700) {
        return QStringLiteral("720p");
    }
    if (height > 0) {
        return QStringLiteral("%1p").arg(height);
    }
    return QString();
}

MediaStreamInfo parseStream(const QJsonObject &object)
{
    MediaStreamInfo stream;
    stream.index = object.value(QStringLiteral("Index")).toInt();
    stream.type = object.value(QStringLiteral("Type")).toString();
    stream.codec = object.value(QStringLiteral("Codec")).toString();
    stream.language = object.value(QStringLiteral("Language")).toString();
    stream.title = object.value(QStringLiteral("Title")).toString();
    stream.displayTitle = object.value(QStringLiteral("DisplayTitle")).toString();
    stream.videoRange = object.value(QStringLiteral("VideoRange")).toString();
    stream.videoRangeType = object.value(QStringLiteral("VideoRangeType")).toString();
    stream.channelLayout = object.value(QStringLiteral("ChannelLayout")).toString();
    stream.profile = object.value(QStringLiteral("Profile")).toString();
    stream.width = object.value(QStringLiteral("Width")).toInt();
    stream.height = object.value(QStringLiteral("Height")).toInt();
    stream.channels = object.value(QStringLiteral("Channels")).toInt();
    stream.bitrate = static_cast<qint64>(object.value(QStringLiteral("BitRate")).toDouble());
    stream.external = object.value(QStringLiteral("IsExternal")).toBool();
    stream.isDefault = object.value(QStringLiteral("IsDefault")).toBool();
    return stream;
}

QVector<MediaStreamInfo> parseStreams(const QJsonArray &array)
{
    QVector<MediaStreamInfo> streams;
    for (const QJsonValue &value : array) {
        const MediaStreamInfo stream = parseStream(value.toObject());
        if (stream.type.isEmpty()) {
            continue;
        }
        streams.append(stream);
    }
    return streams;
}

const MediaStreamInfo *bestVideoStream(const QVector<MediaStreamInfo> &streams)
{
    const MediaStreamInfo *best = nullptr;
    for (const MediaStreamInfo &stream : streams) {
        if (stream.type != QStringLiteral("Video")) {
            continue;
        }
        if (!best || (stream.width * stream.height) > (best->width * best->height)) {
            best = &stream;
        }
    }
    return best;
}

const MediaStreamInfo *bestAudioStream(const QVector<MediaStreamInfo> &streams)
{
    const MediaStreamInfo *best = nullptr;
    for (const MediaStreamInfo &stream : streams) {
        if (stream.type != QStringLiteral("Audio")) {
            continue;
        }
        if (!best || stream.channels > best->channels) {
            best = &stream;
        }
    }
    return best;
}

QStringList streamLanguages(const QVector<MediaStreamInfo> &streams, const QString &type)
{
    QStringList languages;
    for (const MediaStreamInfo &stream : streams) {
        if (stream.type != type) {
            continue;
        }
        const QString normalized = stream.language.trimmed().toLower();
        if (normalized.isEmpty() || normalized == QStringLiteral("und")
            || normalized == QStringLiteral("unknown")) {
            continue;
        }
        const QString name = languageName(stream.language);
        if (!name.isEmpty() && !languages.contains(name)) {
            languages.append(name);
        }
    }
    return languages;
}

} // namespace

bool MediaItem::isEpisode() const
{
    return type == QStringLiteral("Episode");
}

QString MediaItem::seasonEpisodeLabel() const
{
    if (parentIndexNumber > 0 && indexNumber > 0) {
        return QStringLiteral("S%1 · E%2").arg(parentIndexNumber).arg(indexNumber);
    }
    if (parentIndexNumber > 0) {
        return QStringLiteral("S%1").arg(parentIndexNumber);
    }
    if (indexNumber > 0) {
        return QStringLiteral("E%1").arg(indexNumber);
    }
    return QString();
}

QString MediaItem::yearLabel() const
{
    return productionYear > 0 ? QString::number(productionYear) : QString();
}

QString MediaItem::runtimeLabel() const
{
    if (runtimeTicks <= 0) {
        return QString();
    }
    const qint64 totalSeconds = runtimeTicks / 10000000;
    const qint64 hours = totalSeconds / 3600;
    const qint64 minutes = (totalSeconds % 3600) / 60;
    if (hours > 0) {
        return minutes > 0 ? QStringLiteral("%1h %2m").arg(hours).arg(minutes)
                           : QStringLiteral("%1h").arg(hours);
    }
    if (minutes > 0) {
        return QStringLiteral("%1m").arg(minutes);
    }
    return QStringLiteral("<1m");
}

QString MediaItem::remainingLabel() const
{
    if (runtimeTicks <= 0 || positionTicks <= 0 || playedPercentage >= 100.0) {
        return QString();
    }
    const qint64 remainingSeconds = (runtimeTicks - positionTicks) / 10000000;
    if (remainingSeconds <= 0) {
        return QString();
    }
    const qint64 hours = remainingSeconds / 3600;
    const qint64 minutes = (remainingSeconds % 3600) / 60;
    if (hours > 0) {
        return minutes > 0 ? QStringLiteral("%1h %2m left").arg(hours).arg(minutes)
                           : QStringLiteral("%1h left").arg(hours);
    }
    if (minutes > 0) {
        return QStringLiteral("%1m left").arg(minutes);
    }
    return QStringLiteral("<1m left");
}

QString MediaItem::ratingState() const
{
    if (likes > 0) {
        return QStringLiteral("like");
    }
    if (likes < 0) {
        return QStringLiteral("dislike");
    }
    return QStringLiteral("none");
}

QString MediaItem::ratingLabel() const
{
    if (!officialRating.isEmpty()) {
        return officialRating;
    }
    if (communityRating > 0.0) {
        return QString::number(communityRating, 'f', 1);
    }
    return QString();
}

QString MediaItem::criticRatingLabel() const
{
    return criticRating > 0 ? QString::number(criticRating) : QString();
}

QString MediaItem::genresLabel() const
{
    return genres.join(QStringLiteral(" · "));
}

QString MediaItem::releaseDateLabel() const
{
    if (premiereDate.isEmpty()) {
        return yearLabel();
    }
    const QDate date = QDate::fromString(premiereDate.left(10), Qt::ISODate);
    if (!date.isValid()) {
        return premiereDate;
    }
    return QLocale::c().toString(date, QStringLiteral("d MMM yyyy"));
}

const MediaSourceInfo *MediaItem::primarySource() const
{
    if (mediaSources.isEmpty()) {
        return nullptr;
    }
    return &mediaSources.first();
}

QStringList MediaItem::qualityBadges() const
{
    QStringList badges;
    const QVector<MediaStreamInfo> &streams =
        mediaStreams.isEmpty() && primarySource() ? primarySource()->streams : mediaStreams;

    if (const MediaStreamInfo *video = bestVideoStream(streams)) {
        const QString resolution = resolutionLabelFor(video->width, video->height);
        if (!resolution.isEmpty()) {
            badges.append(resolution);
        }
        const QString range = (video->videoRangeType + QLatin1Char(' ')
                               + video->videoRange).toUpper();
        if (range.contains(QStringLiteral("DOVI"))
            || range.contains(QStringLiteral("DOLBYVISION"))) {
            badges.append(QStringLiteral("Dolby Vision"));
        } else if (range.contains(QStringLiteral("HDR"))) {
            badges.append(QStringLiteral("HDR"));
        }
    }

    if (const MediaStreamInfo *audio = bestAudioStream(streams)) {
        const QString layout = (audio->channelLayout + QLatin1Char(' ') + audio->profile)
                                   .toLower();
        if (layout.contains(QStringLiteral("atmos"))) {
            badges.append(QStringLiteral("Atmos"));
        } else if (audio->channels >= 6
                   || layout.contains(QStringLiteral("5.1"))) {
            badges.append(QStringLiteral("5.1"));
        }
    }

    badges.removeDuplicates();
    return badges;
}

QStringList MediaItem::audioLanguages() const
{
    const QVector<MediaStreamInfo> &streams =
        mediaStreams.isEmpty() && primarySource() ? primarySource()->streams : mediaStreams;
    return streamLanguages(streams, QStringLiteral("Audio"));
}

QStringList MediaItem::subtitleLanguages() const
{
    const QVector<MediaStreamInfo> &streams =
        mediaStreams.isEmpty() && primarySource() ? primarySource()->streams : mediaStreams;
    return streamLanguages(streams, QStringLiteral("Subtitle"));
}

QString MediaItem::fileLine() const
{
    const MediaSourceInfo *source = primarySource();
    QStringList parts;
    if (source) {
        const QVector<MediaStreamInfo> &streams =
            mediaStreams.isEmpty() ? source->streams : mediaStreams;
        if (const MediaStreamInfo *video = bestVideoStream(streams)) {
            const QString resolution = resolutionLabelFor(video->width, video->height);
            if (!resolution.isEmpty()) {
                parts.append(resolution);
            }
            if (!video->codec.isEmpty()) {
                parts.append(video->codec.toUpper());
            }
        }
        if (const MediaStreamInfo *audio = bestAudioStream(streams)) {
            if (!audio->codec.isEmpty()) {
                parts.append(audio->codec.toUpper());
            }
        }
        if (!source->container.isEmpty()) {
            parts.append(source->container.toUpper());
        }
        const QString size = formatSize(source->size);
        if (!size.isEmpty()) {
            parts.append(size);
        }
        const QString bitrate = formatBitrate(source->bitrate);
        if (!bitrate.isEmpty()) {
            parts.append(bitrate);
        }
    }
    return parts.join(QStringLiteral(" · "));
}

QString MediaItem::metaLine() const
{
    QStringList parts;
    const QString year = yearLabel();
    const QString runtime = runtimeLabel();
    const QString rating = ratingLabel();
    if (!year.isEmpty()) {
        parts.append(year);
    }
    if (!runtime.isEmpty()) {
        parts.append(runtime);
    }
    if (!rating.isEmpty()) {
        parts.append(rating);
    }
    return parts.join(QStringLiteral(" · "));
}

MediaItem MediaItem::fromJson(const QJsonObject &object)
{
    MediaItem item;
    item.id = object.value(QStringLiteral("Id")).toString();
    item.playlistItemId = object.value(QStringLiteral("PlaylistItemId")).toString();
    item.name = object.value(QStringLiteral("Name")).toString();
    item.seriesName = object.value(QStringLiteral("SeriesName")).toString();
    item.seriesId = object.value(QStringLiteral("SeriesId")).toString();
    item.overview = object.value(QStringLiteral("Overview")).toString();
    item.type = object.value(QStringLiteral("Type")).toString();
    item.collectionType = object.value(QStringLiteral("CollectionType")).toString();
    item.officialRating = object.value(QStringLiteral("OfficialRating")).toString();
    item.premiereDate = object.value(QStringLiteral("PremiereDate")).toString();
    item.endDate = object.value(QStringLiteral("EndDate")).toString();
    item.status = object.value(QStringLiteral("Status")).toString();
    item.seriesStudio = object.value(QStringLiteral("SeriesStudio")).toString();
    item.path = object.value(QStringLiteral("Path")).toString();
    item.productionYear = object.value(QStringLiteral("ProductionYear")).toInt();
    item.indexNumber = object.value(QStringLiteral("IndexNumber")).toInt();
    item.parentIndexNumber = object.value(QStringLiteral("ParentIndexNumber")).toInt();
    item.runtimeTicks = static_cast<qint64>(object.value(QStringLiteral("RunTimeTicks")).toDouble());
    item.communityRating = object.value(QStringLiteral("CommunityRating")).toDouble();
    item.criticRating = object.value(QStringLiteral("CriticRating")).toInt();
    item.childCount = object.value(QStringLiteral("ChildCount")).toInt();
    item.recursiveItemCount = object.value(QStringLiteral("RecursiveItemCount")).toInt();

    item.genres = stringList(object.value(QStringLiteral("Genres")).toArray());
    item.taglines = stringList(object.value(QStringLiteral("Taglines")).toArray());
    item.productionLocations =
        stringList(object.value(QStringLiteral("ProductionLocations")).toArray());
    item.airDays = stringList(object.value(QStringLiteral("AirDays")).toArray());

    for (const QJsonValue &value : object.value(QStringLiteral("Studios")).toArray()) {
        const QString name = value.toObject().value(QStringLiteral("Name")).toString();
        if (!name.isEmpty() && !item.studios.contains(name)) {
            item.studios.append(name);
        }
    }

    for (const QJsonValue &value : object.value(QStringLiteral("People")).toArray()) {
        const QJsonObject personObject = value.toObject();
        MediaPerson person;
        person.id = personObject.value(QStringLiteral("Id")).toString();
        person.name = personObject.value(QStringLiteral("Name")).toString();
        person.role = personObject.value(QStringLiteral("Role")).toString();
        person.type = personObject.value(QStringLiteral("Type")).toString();
        person.imageTag = personObject.value(QStringLiteral("PrimaryImageTag")).toString();
        if (!person.name.isEmpty()) {
            item.people.append(person);
        }
    }

    for (const QJsonValue &value : object.value(QStringLiteral("RemoteTrailers")).toArray()) {
        const QJsonObject trailerObject = value.toObject();
        MediaTrailer trailer;
        trailer.url = trailerObject.value(QStringLiteral("Url")).toString();
        trailer.name = trailerObject.value(QStringLiteral("Name")).toString();
        if (!trailer.url.isEmpty()) {
            item.trailers.append(trailer);
        }
    }

    const QJsonObject providerIds = object.value(QStringLiteral("ProviderIds")).toObject();
    for (auto it = providerIds.begin(); it != providerIds.end(); ++it) {
        item.providerIds.insert(it.key(), it.value().toString());
    }

    for (const QJsonValue &value : object.value(QStringLiteral("MediaSources")).toArray()) {
        const QJsonObject sourceObject = value.toObject();
        MediaSourceInfo source;
        source.id = sourceObject.value(QStringLiteral("Id")).toString();
        source.path = sourceObject.value(QStringLiteral("Path")).toString();
        source.container = sourceObject.value(QStringLiteral("Container")).toString();
        source.name = sourceObject.value(QStringLiteral("Name")).toString();
        source.protocol = sourceObject.value(QStringLiteral("Protocol")).toString();
        source.size = static_cast<qint64>(sourceObject.value(QStringLiteral("Size")).toDouble());
        source.bitrate =
            static_cast<qint64>(sourceObject.value(QStringLiteral("Bitrate")).toDouble());
        source.runtimeTicks =
            static_cast<qint64>(sourceObject.value(QStringLiteral("RunTimeTicks")).toDouble());
        source.streams =
            parseStreams(sourceObject.value(QStringLiteral("MediaStreams")).toArray());
        for (const MediaStreamInfo &stream : std::as_const(source.streams)) {
            if (stream.type == QStringLiteral("Video")) {
                source.width = stream.width;
                source.height = stream.height;
                break;
            }
        }
        if (!source.id.isEmpty() || !source.path.isEmpty()) {
            item.mediaSources.append(source);
        }
    }
    item.mediaStreams = parseStreams(object.value(QStringLiteral("MediaStreams")).toArray());

    const QJsonObject userData = object.value(QStringLiteral("UserData")).toObject();
    item.positionTicks = static_cast<qint64>(
        userData.value(QStringLiteral("PlaybackPositionTicks")).toDouble());
    item.played = userData.value(QStringLiteral("Played")).toBool();
    item.favorite = userData.value(QStringLiteral("IsFavorite")).toBool();
    const QJsonValue likes = userData.value(QStringLiteral("Likes"));
    if (!likes.isUndefined() && !likes.isNull()) {
        item.likes = likes.toBool() ? 1 : -1;
    }
    item.playedPercentage = userData.value(QStringLiteral("PlayedPercentage")).toDouble();
    if (item.playedPercentage <= 0.0 && item.runtimeTicks > 0 && item.positionTicks > 0) {
        item.playedPercentage =
            (static_cast<double>(item.positionTicks) / static_cast<double>(item.runtimeTicks))
            * 100.0;
    }
    item.playedPercentage = qBound(0.0, item.playedPercentage, 100.0);

    const QJsonObject imageTags = object.value(QStringLiteral("ImageTags")).toObject();
    const QString ownPrimary = imageTags.value(QStringLiteral("Primary")).toString();
    const QString ownLogo = imageTags.value(QStringLiteral("Logo")).toString();
    const QString seriesPrimary = object.value(QStringLiteral("SeriesPrimaryImageTag")).toString();
    const QString parentPrimaryItemId =
        object.value(QStringLiteral("ParentPrimaryImageItemId")).toString();
    const QString parentPrimaryTag =
        object.value(QStringLiteral("ParentPrimaryImageTag")).toString();
    const QString parentThumbItemId =
        object.value(QStringLiteral("ParentThumbItemId")).toString();
    const QString parentThumbTag = object.value(QStringLiteral("ParentThumbImageTag")).toString();

    if (!ownPrimary.isEmpty()) {
        item.primaryItemId = item.id;
        item.primaryTag = ownPrimary;
        item.primaryImageType = QStringLiteral("Primary");
    } else if (!seriesPrimary.isEmpty() && !item.seriesId.isEmpty()) {
        item.primaryItemId = item.seriesId;
        item.primaryTag = seriesPrimary;
        item.primaryImageType = QStringLiteral("Primary");
    } else if (!parentPrimaryTag.isEmpty()) {
        item.primaryItemId = parentPrimaryItemId;
        item.primaryTag = parentPrimaryTag;
        item.primaryImageType = QStringLiteral("Primary");
    } else if (!parentThumbTag.isEmpty()) {
        item.primaryItemId = parentThumbItemId;
        item.primaryTag = parentThumbTag;
        item.primaryImageType = QStringLiteral("Thumb");
    }

    if (item.isEpisode() && !seriesPrimary.isEmpty() && !item.seriesId.isEmpty()) {
        item.posterItemId = item.seriesId;
        item.posterTag = seriesPrimary;
        item.posterImageType = QStringLiteral("Primary");
    } else if (!item.primaryTag.isEmpty()) {
        item.posterItemId = item.primaryItemId;
        item.posterTag = item.primaryTag;
        item.posterImageType = item.primaryImageType;
    }

    if (!parentThumbTag.isEmpty() && !parentThumbItemId.isEmpty()) {
        item.thumbItemId = parentThumbItemId;
        item.thumbTag = parentThumbTag;
    }

    const QJsonArray backdrops = object.value(QStringLiteral("BackdropImageTags")).toArray();
    if (!backdrops.isEmpty()) {
        item.backdropItemId = item.id;
        item.backdropTag = firstString(backdrops);
    } else {
        const QString parentBackdropItemId =
            object.value(QStringLiteral("ParentBackdropItemId")).toString();
        const QJsonArray parentBackdrops =
            object.value(QStringLiteral("ParentBackdropImageTags")).toArray();
        if (!parentBackdrops.isEmpty()) {
            item.backdropItemId = parentBackdropItemId;
            item.backdropTag = firstString(parentBackdrops);
        }
    }
    if (item.backdropTag.isEmpty()) {
        item.backdropItemId = item.primaryItemId;
        item.backdropTag = item.primaryTag;
        item.backdropIsPrimary = !item.primaryTag.isEmpty();
    }

    // Jellyfin's own clients fall back to a backdrop (and then a thumb) when an
    // item has no poster, so a series that only has artwork of another type
    // still shows a tile instead of a placeholder. Keep the image type with the
    // item id and tag: the tag only matches the image of that type.
    if (item.posterTag.isEmpty() && !item.backdropTag.isEmpty()) {
        item.posterItemId = item.backdropItemId;
        item.posterTag = item.backdropTag;
        item.posterImageType = item.backdropIsPrimary ? QStringLiteral("Primary")
                                                      : QStringLiteral("Backdrop");
    }
    if (item.posterTag.isEmpty() && !item.thumbTag.isEmpty()) {
        item.posterItemId = item.thumbItemId;
        item.posterTag = item.thumbTag;
        item.posterImageType = QStringLiteral("Thumb");
    }

    if (!ownLogo.isEmpty()) {
        item.logoItemId = item.id;
        item.logoTag = ownLogo;
    } else if (!object.value(QStringLiteral("ParentLogoImageTag")).toString().isEmpty()) {
        item.logoItemId = object.value(QStringLiteral("ParentLogoItemId")).toString();
        item.logoTag = object.value(QStringLiteral("ParentLogoImageTag")).toString();
    }

    return item;
}
