#include "playbackprofiles.h"

#include <QJsonArray>
#include <QUrl>
#include <QUrlQuery>

namespace {

constexpr int autoMaxBitrate = 120000000;

QString joinQUrlPath(const QString &basePath, const QString &path)
{
    QString base = basePath;
    while (base.endsWith(QLatin1Char('/'))) {
        base.chop(1);
    }
    QString suffix = path;
    if (!suffix.startsWith(QLatin1Char('/'))) {
        suffix.prepend(QLatin1Char('/'));
    }
    return base + suffix;
}

bool isTokenQueryKey(const QString &key)
{
    const QString normalized = key.trimmed().toLower();
    return normalized == QStringLiteral("api_key")
        || normalized == QStringLiteral("apikey")
        || normalized == QStringLiteral("api-key");
}

QJsonObject videoDirectPlayProfile()
{
    QJsonObject profile;
    profile.insert(QStringLiteral("Container"),
                   QStringLiteral("mkv,mp4,m4v,mov,webm,ts,m2ts,mpeg,mpg,avi,wmv,flv,ogv,3gp"));
    profile.insert(QStringLiteral("AudioCodec"),
                   QStringLiteral("aac,ac3,eac3,dts,truehd,flac,mp3,opus,vorbis,"
                                  "pcm_s16le,pcm_s24le,pcm_s16be,pcm_s24be"));
    profile.insert(QStringLiteral("VideoCodec"),
                   QStringLiteral("h264,hevc,vp8,vp9,av1,mpeg2video,mpeg4,vc1,wmv3"));
    profile.insert(QStringLiteral("Type"), QStringLiteral("Video"));
    return profile;
}

QJsonObject audioDirectPlayProfile()
{
    QJsonObject profile;
    profile.insert(QStringLiteral("Container"),
                   QStringLiteral("mp3,aac,m4a,flac,ogg,oga,opus,wav,webma"));
    profile.insert(QStringLiteral("AudioCodec"),
                   QStringLiteral("mp3,aac,flac,opus,vorbis,pcm_s16le,pcm_s24le"));
    profile.insert(QStringLiteral("Type"), QStringLiteral("Audio"));
    return profile;
}

QJsonArray transcodingProfiles()
{
    QJsonObject video;
    video.insert(QStringLiteral("Container"), QStringLiteral("ts"));
    video.insert(QStringLiteral("Type"), QStringLiteral("Video"));
    video.insert(QStringLiteral("VideoCodec"), QStringLiteral("h264"));
    video.insert(QStringLiteral("AudioCodec"), QStringLiteral("aac"));
    video.insert(QStringLiteral("Protocol"), QStringLiteral("hls"));
    video.insert(QStringLiteral("Context"), QStringLiteral("Streaming"));
    video.insert(QStringLiteral("MaxAudioChannels"), QStringLiteral("6"));
    video.insert(QStringLiteral("MinSegments"), 1);
    video.insert(QStringLiteral("BreakOnNonKeyFrames"), true);
    video.insert(QStringLiteral("EnableSubtitlesInManifest"), false);

    QJsonObject audio;
    audio.insert(QStringLiteral("Container"), QStringLiteral("mp3"));
    audio.insert(QStringLiteral("Type"), QStringLiteral("Audio"));
    audio.insert(QStringLiteral("AudioCodec"), QStringLiteral("mp3"));
    audio.insert(QStringLiteral("Protocol"), QStringLiteral("http"));
    audio.insert(QStringLiteral("Context"), QStringLiteral("Streaming"));

    return QJsonArray{ video, audio };
}

QJsonArray subtitleProfiles()
{
    QJsonArray profiles;
    const QStringList externalFormats{
        QStringLiteral("srt"),
        QStringLiteral("subrip"),
        QStringLiteral("ass"),
        QStringLiteral("ssa"),
        QStringLiteral("vtt"),
        QStringLiteral("webvtt"),
        QStringLiteral("mov_text"),
        QStringLiteral("tx3g"),
    };
    for (const QString &format : externalFormats) {
        QJsonObject profile;
        profile.insert(QStringLiteral("Format"), format);
        profile.insert(QStringLiteral("Method"), QStringLiteral("External"));
        profiles.append(profile);
    }

    const QStringList encodedFormats{
        QStringLiteral("pgs"),
        QStringLiteral("pgssub"),
        QStringLiteral("dvdsub"),
        QStringLiteral("dvbsub"),
    };
    for (const QString &format : encodedFormats) {
        QJsonObject profile;
        profile.insert(QStringLiteral("Format"), format);
        profile.insert(QStringLiteral("Method"), QStringLiteral("Encode"));
        profiles.append(profile);
    }
    return profiles;
}

} // namespace

QVector<PlaybackQualityPreset> playbackQualityPresets()
{
    return {
        { QStringLiteral("auto"), QStringLiteral("Auto"), 0, 0 },
        { QStringLiteral("4k-120"), QStringLiteral("4K · 120 Mbps"),
          autoMaxBitrate, 2160 },
        { QStringLiteral("1080p-20"), QStringLiteral("1080p · 20 Mbps"),
          20000000, 1080 },
        { QStringLiteral("1080p-10"), QStringLiteral("1080p · 10 Mbps"),
          10000000, 1080 },
        { QStringLiteral("720p-6"), QStringLiteral("720p · 6 Mbps"),
          6000000, 720 },
        { QStringLiteral("480p-3"), QStringLiteral("480p · 3 Mbps"),
          3000000, 480 },
    };
}

QVariantList playbackQualityOptions()
{
    QVariantList options;
    for (const PlaybackQualityPreset &preset : playbackQualityPresets()) {
        QVariantMap option;
        option.insert(QStringLiteral("value"), preset.id);
        option.insert(QStringLiteral("label"), preset.label);
        options.append(option);
    }
    return options;
}

PlaybackQualityPreset playbackQualityPreset(const QString &id)
{
    const QVector<PlaybackQualityPreset> presets = playbackQualityPresets();
    for (const PlaybackQualityPreset &preset : presets) {
        if (preset.id == id) {
            return preset;
        }
    }
    return presets.first();
}

QString defaultPlaybackQualityId()
{
    return QStringLiteral("auto");
}

bool isPlaybackQualityId(const QString &id)
{
    for (const PlaybackQualityPreset &preset : playbackQualityPresets()) {
        if (preset.id == id) {
            return true;
        }
    }
    return false;
}

QJsonObject buildDeviceProfile(const QString &qualityId, bool directPlayOnly)
{
    const PlaybackQualityPreset quality = playbackQualityPreset(qualityId);

    QJsonObject profile;
    profile.insert(QStringLiteral("Name"), QStringLiteral("Rilfin"));
    profile.insert(QStringLiteral("MaxStreamingBitrate"),
                   quality.maxBitrate > 0 ? quality.maxBitrate : autoMaxBitrate);
    profile.insert(QStringLiteral("MaxStaticBitrate"),
                   quality.maxBitrate > 0 ? quality.maxBitrate : autoMaxBitrate);
    profile.insert(QStringLiteral("DirectPlayProfiles"),
                   QJsonArray{ videoDirectPlayProfile(), audioDirectPlayProfile() });
    profile.insert(QStringLiteral("SubtitleProfiles"), subtitleProfiles());

    if (!directPlayOnly) {
        profile.insert(QStringLiteral("TranscodingProfiles"), transcodingProfiles());
    }

    if (quality.maxHeight > 0) {
        QJsonObject condition;
        condition.insert(QStringLiteral("Condition"), QStringLiteral("LessThanEqual"));
        condition.insert(QStringLiteral("Property"), QStringLiteral("Height"));
        condition.insert(QStringLiteral("Value"), QString::number(quality.maxHeight));
        condition.insert(QStringLiteral("IsRequired"), false);

        QJsonObject codecProfile;
        codecProfile.insert(QStringLiteral("Type"), QStringLiteral("Video"));
        codecProfile.insert(QStringLiteral("Conditions"), QJsonArray{ condition });

        profile.insert(QStringLiteral("CodecProfiles"), QJsonArray{ codecProfile });
    }

    return profile;
}

QJsonObject buildPlaybackInfoRequest(const QString &userId,
                                     const QString &qualityId,
                                     qint64 startTicks,
                                     bool directPlayOnly)
{
    const PlaybackQualityPreset quality = playbackQualityPreset(qualityId);

    QJsonObject body;
    if (!userId.isEmpty()) {
        body.insert(QStringLiteral("UserId"), userId);
    }
    if (quality.maxBitrate > 0) {
        body.insert(QStringLiteral("MaxStreamingBitrate"), quality.maxBitrate);
    }
    if (startTicks > 0) {
        body.insert(QStringLiteral("StartTimeTicks"), startTicks);
    }
    body.insert(QStringLiteral("DeviceProfile"), buildDeviceProfile(qualityId, directPlayOnly));
    body.insert(QStringLiteral("EnableDirectPlay"), true);
    body.insert(QStringLiteral("EnableDirectStream"), !directPlayOnly);
    body.insert(QStringLiteral("EnableTranscoding"), !directPlayOnly);
    body.insert(QStringLiteral("AllowVideoStreamCopy"), !directPlayOnly);
    body.insert(QStringLiteral("AllowAudioStreamCopy"), !directPlayOnly);
    body.insert(QStringLiteral("AutoOpenLiveStream"), false);
    body.insert(QStringLiteral("AlwaysBurnInSubtitleWhenTranscoding"), false);
    return body;
}

QString playbackMethodForSource(bool supportsDirectPlay,
                                bool supportsDirectStream,
                                bool supportsTranscoding,
                                bool directPlayOnly)
{
    if (directPlayOnly) {
        return supportsDirectPlay ? QStringLiteral("DirectPlay") : QString();
    }
    if (supportsDirectPlay) {
        return QStringLiteral("DirectPlay");
    }
    if (supportsDirectStream) {
        return QStringLiteral("DirectStream");
    }
    if (supportsTranscoding) {
        return QStringLiteral("Transcode");
    }
    return QString();
}

QString resolveTranscodingUrl(const QString &serverUrl, const QString &transcodingUrl)
{
    if (transcodingUrl.trimmed().isEmpty()) {
        return QString();
    }

    QUrl url(transcodingUrl, QUrl::TolerantMode);
    if (url.isRelative()) {
        QUrl base(serverUrl);
        if (!base.isValid()) {
            return QString();
        }
        url.setScheme(base.scheme());
        url.setHost(base.host());
        url.setPort(base.port());
        url.setPath(joinQUrlPath(base.path(), url.path()));
        url.setQuery(url.query());
    }

    QUrlQuery query(url);
    QList<QPair<QString, QString>> kept;
    for (const QPair<QString, QString> &item : query.queryItems(QUrl::FullyDecoded)) {
        if (!isTokenQueryKey(item.first)) {
            kept.append(item);
        }
    }
    query.setQueryItems(kept);
    url.setQuery(query);

    return url.toString(QUrl::FullyEncoded);
}
