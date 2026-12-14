#pragma once

#include <QJsonObject>
#include <QString>
#include <QVariantList>
#include <QVector>

struct PlaybackQualityPreset
{
    QString id;
    QString label;
    int maxBitrate = 0;
    int maxHeight = 0;
};

QVector<PlaybackQualityPreset> playbackQualityPresets();
QVariantList playbackQualityOptions();
PlaybackQualityPreset playbackQualityPreset(const QString &id);
QString defaultPlaybackQualityId();
bool isPlaybackQualityId(const QString &id);

QJsonObject buildDeviceProfile(const QString &qualityId, bool directPlayOnly);
QJsonObject buildPlaybackInfoRequest(const QString &userId,
                                     const QString &qualityId,
                                     qint64 startTicks,
                                     bool directPlayOnly);

QString playbackMethodForSource(bool supportsDirectPlay,
                                bool supportsDirectStream,
                                bool supportsTranscoding,
                                bool directPlayOnly);

QString resolveTranscodingUrl(const QString &serverUrl, const QString &transcodingUrl);
