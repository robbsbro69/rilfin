#pragma once

#include <QJsonArray>
#include <QString>
#include <QVariantList>

struct VideoRangeInfo
{
    QString range;
    QString rangeType;
    bool hdr = false;
};

QString audioSpdifValue();

QString defaultHdrToneMappingId();
bool isHdrToneMappingId(const QString &id);
QString hdrToneMappingValue(const QString &id);
QString hdrToneMappingLabel(const QString &id);
QString hdrComputePeakValue(const QString &id);
QVariantList hdrToneMappingOptions();

bool isHdrRangeType(const QString &rangeType);
QString hdrRangeLabel(const QString &rangeType);
VideoRangeInfo detectVideoRange(const QJsonArray &mediaStreams);

QString defaultAspectMode();
bool isAspectMode(const QString &mode);
QString aspectOverrideValue(const QString &mode);
QString aspectModeLabel(const QString &mode);
QVariantList aspectModeOptions();

double clampPlaybackSpeed(double speed);
double steppedPlaybackSpeed(double speed, int direction);
QString playbackSpeedLabel(double speed);
QVariantList playbackSpeedOptions();
