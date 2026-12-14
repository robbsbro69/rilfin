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

QString defaultSubtitleSize();
bool isSubtitleSize(const QString &size);
double subtitleScaleValue(const QString &size);
QString subtitleSizeLabel(const QString &size);
QVariantList subtitleSizeOptions();

QString defaultSubtitleBackground();
bool isSubtitleBackground(const QString &background);
QString subtitleBackgroundValue(const QString &background);
QString subtitleBackgroundLabel(const QString &background);
QVariantList subtitleBackgroundOptions();

QString defaultSubtitlePosition();
bool isSubtitlePosition(const QString &position);
int subtitlePositionValue(const QString &position);
QString subtitlePositionLabel(const QString &position);
QVariantList subtitlePositionOptions();

double clampSubtitleDelay(double delay);
double steppedSubtitleDelay(double delay, double delta);
QString subtitleDelayLabel(double delay);

double defaultSubtitleSpeed();
double clampSubtitleSpeed(double speed);
double steppedSubtitleSpeed(double speed, int direction);
QString subtitleSpeedLabel(double speed);

int upNextLeadSeconds();
bool shouldPromptUpNext(double position, double duration, bool hasNext);

QString defaultTimeDisplay();
bool isTimeDisplay(const QString &mode);
QString normalizeTimeDisplay(const QString &mode);
QString timeDisplayLabel(const QString &mode);
QString nextTimeDisplay(const QString &mode);
QVariantList timeDisplayOptions();

QString defaultAspectMode();
bool isAspectMode(const QString &mode);
QString aspectOverrideValue(const QString &mode);
QString aspectModeLabel(const QString &mode);
QVariantList aspectModeOptions();

double clampPlaybackSpeed(double speed);
double steppedPlaybackSpeed(double speed, int direction);
QString playbackSpeedLabel(double speed);
QVariantList playbackSpeedOptions();
