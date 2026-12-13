#pragma once

#include <QJsonObject>
#include <QMap>
#include <QString>
#include <QStringList>
#include <QVector>

struct MediaPerson
{
    QString id;
    QString name;
    QString role;
    QString type;
    QString imageTag;
};

struct MediaTrailer
{
    QString url;
    QString name;
};

struct MediaStreamInfo
{
    int index = -1;
    QString type;
    QString codec;
    QString language;
    QString title;
    QString displayTitle;
    QString videoRange;
    QString videoRangeType;
    QString channelLayout;
    QString profile;
    int width = 0;
    int height = 0;
    int channels = 0;
    qint64 bitrate = 0;
    bool external = false;
    bool isDefault = false;
};

struct MediaSourceInfo
{
    QString id;
    QString path;
    QString container;
    QString name;
    QString protocol;
    qint64 size = 0;
    qint64 bitrate = 0;
    qint64 runtimeTicks = 0;
    int width = 0;
    int height = 0;
    QVector<MediaStreamInfo> streams;
};

struct MediaItem
{
    QString id;
    QString playlistItemId;
    QString name;
    QString seriesName;
    QString seriesId;
    QString overview;
    QString type;
    QString collectionType;
    QString officialRating;
    QStringList genres;
    QStringList taglines;
    QStringList studios;
    QStringList productionLocations;
    QStringList airDays;
    QString premiereDate;
    QString endDate;
    QString status;
    QString seriesStudio;
    QString path;
    int childCount = 0;
    int recursiveItemCount = 0;
    int criticRating = 0;
    QMap<QString, QString> providerIds;
    QVector<MediaPerson> people;
    QVector<MediaTrailer> trailers;
    QVector<MediaSourceInfo> mediaSources;
    QVector<MediaStreamInfo> mediaStreams;

    QString primaryItemId;
    QString primaryTag;
    QString primaryImageType = QStringLiteral("Primary");
    QString posterItemId;
    QString posterTag;
    QString posterImageType = QStringLiteral("Primary");
    QString thumbItemId;
    QString thumbTag;
    QString backdropItemId;
    QString backdropTag;
    bool backdropIsPrimary = false;
    QString logoItemId;
    QString logoTag;

    int productionYear = 0;
    int indexNumber = 0;
    int parentIndexNumber = 0;
    qint64 runtimeTicks = 0;
    qint64 positionTicks = 0;
    double communityRating = 0.0;
    double playedPercentage = 0.0;
    bool played = false;
    bool favorite = false;
    int likes = 0;

    bool isEpisode() const;
    QString seasonEpisodeLabel() const;
    QString yearLabel() const;
    QString runtimeLabel() const;
    QString remainingLabel() const;
    QString ratingLabel() const;
    QString ratingState() const;
    QString criticRatingLabel() const;
    QString metaLine() const;

    QString genresLabel() const;
    QStringList qualityBadges() const;
    QStringList audioLanguages() const;
    QStringList subtitleLanguages() const;
    QString fileLine() const;
    QString releaseDateLabel() const;
    const MediaSourceInfo *primarySource() const;

    static MediaItem fromJson(const QJsonObject &object);
};
