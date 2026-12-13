#include "playbackoptions.h"

#include <QHash>
#include <QJsonObject>
#include <QStringList>

#include <cmath>

namespace {

constexpr double minimumSpeed = 0.5;
constexpr double maximumSpeed = 2.0;
constexpr double speedStep = 0.25;

QString normalizedId(const QString &id)
{
    return id.trimmed().toLower();
}

QString numberLabel(double value)
{
    return QString::number(value, 'g', 3);
}

} // namespace

QString audioSpdifValue()
{
    return QStringLiteral("ac3,eac3,dts,dts-hd,truehd");
}

QString defaultHdrToneMappingId()
{
    return QStringLiteral("auto");
}

bool isHdrToneMappingId(const QString &id)
{
    const QString normalized = normalizedId(id);
    return normalized == QStringLiteral("auto")
        || normalized == QStringLiteral("bt.2390")
        || normalized == QStringLiteral("mobius")
        || normalized == QStringLiteral("reinhard")
        || normalized == QStringLiteral("hable")
        || normalized == QStringLiteral("clip");
}

QString hdrToneMappingValue(const QString &id)
{
    const QString normalized = normalizedId(id);
    if (isHdrToneMappingId(normalized)) {
        return normalized;
    }
    return defaultHdrToneMappingId();
}

QString hdrToneMappingLabel(const QString &id)
{
    const QString normalized = hdrToneMappingValue(id);
    static const QHash<QString, QString> labels{
        { QStringLiteral("auto"), QStringLiteral("Auto") },
        { QStringLiteral("bt.2390"), QStringLiteral("BT.2390") },
        { QStringLiteral("mobius"), QStringLiteral("Mobius") },
        { QStringLiteral("reinhard"), QStringLiteral("Reinhard") },
        { QStringLiteral("hable"), QStringLiteral("Hable") },
        { QStringLiteral("clip"), QStringLiteral("Clip (no tone map)") },
    };
    return labels.value(normalized, normalized);
}

QString hdrComputePeakValue(const QString &id)
{
    const QString normalized = hdrToneMappingValue(id);
    if (normalized == QStringLiteral("auto")) {
        return QStringLiteral("auto");
    }
    if (normalized == QStringLiteral("clip")) {
        return QStringLiteral("no");
    }
    return QStringLiteral("yes");
}

QVariantList hdrToneMappingOptions()
{
    QVariantList options;
    const QStringList ids{
        QStringLiteral("auto"),
        QStringLiteral("bt.2390"),
        QStringLiteral("mobius"),
        QStringLiteral("reinhard"),
        QStringLiteral("hable"),
        QStringLiteral("clip"),
    };
    for (const QString &id : ids) {
        QVariantMap option;
        option.insert(QStringLiteral("value"), id);
        option.insert(QStringLiteral("label"), hdrToneMappingLabel(id));
        options.append(option);
    }
    return options;
}

bool isHdrRangeType(const QString &rangeType)
{
    QString normalized = rangeType.trimmed().toUpper();
    normalized.remove(QLatin1Char(' '));
    normalized.remove(QLatin1Char('_'));
    normalized.remove(QLatin1Char('-'));
    if (normalized.isEmpty() || normalized == QStringLiteral("SDR")
        || normalized == QStringLiteral("UNKNOWN")) {
        return false;
    }
    return normalized.startsWith(QStringLiteral("HDR"))
        || normalized.contains(QStringLiteral("DOVI"))
        || normalized == QStringLiteral("HLG");
}

QString hdrRangeLabel(const QString &rangeType)
{
    QString normalized = rangeType.trimmed().toUpper();
    normalized.remove(QLatin1Char(' '));
    normalized.remove(QLatin1Char('_'));
    normalized.remove(QLatin1Char('-'));
    if (normalized.isEmpty() || normalized == QStringLiteral("UNKNOWN")) {
        return QString();
    }
    if (normalized.startsWith(QStringLiteral("DOVI"))) {
        return QStringLiteral("Dolby Vision");
    }
    if (normalized == QStringLiteral("HDR10PLUS")) {
        return QStringLiteral("HDR10+");
    }
    if (normalized == QStringLiteral("HDR10")) {
        return QStringLiteral("HDR10");
    }
    if (normalized == QStringLiteral("HLG")) {
        return QStringLiteral("HLG");
    }
    return rangeType.trimmed();
}

VideoRangeInfo detectVideoRange(const QJsonArray &mediaStreams)
{
    VideoRangeInfo info;
    for (const QJsonValue &value : mediaStreams) {
        const QJsonObject stream = value.toObject();
        if (stream.value(QStringLiteral("Type")).toString()
            != QStringLiteral("Video")) {
            continue;
        }
        info.range = stream.value(QStringLiteral("VideoRange")).toString().trimmed();
        info.rangeType =
            stream.value(QStringLiteral("VideoRangeType")).toString().trimmed();
        info.hdr = isHdrRangeType(info.rangeType)
            || info.range.compare(QStringLiteral("HDR"), Qt::CaseInsensitive) == 0;
        break;
    }
    return info;
}

QString defaultSubtitleSize()
{
    return QStringLiteral("normal");
}

bool isSubtitleSize(const QString &size)
{
    const QString normalized = normalizedId(size);
    return normalized == QStringLiteral("small")
        || normalized == QStringLiteral("normal")
        || normalized == QStringLiteral("large");
}

double subtitleScaleValue(const QString &size)
{
    const QString normalized = isSubtitleSize(size) ? normalizedId(size)
                                                    : defaultSubtitleSize();
    if (normalized == QStringLiteral("small")) {
        return 0.8;
    }
    if (normalized == QStringLiteral("large")) {
        return 1.25;
    }
    return 1.0;
}

QString subtitleSizeLabel(const QString &size)
{
    const QString normalized = isSubtitleSize(size) ? normalizedId(size)
                                                    : defaultSubtitleSize();
    if (normalized == QStringLiteral("small")) {
        return QStringLiteral("Small");
    }
    if (normalized == QStringLiteral("large")) {
        return QStringLiteral("Large");
    }
    return QStringLiteral("Normal");
}

QVariantList subtitleSizeOptions()
{
    QVariantList options;
    const QStringList ids{
        QStringLiteral("small"),
        QStringLiteral("normal"),
        QStringLiteral("large"),
    };
    for (const QString &id : ids) {
        QVariantMap option;
        option.insert(QStringLiteral("value"), id);
        option.insert(QStringLiteral("label"), subtitleSizeLabel(id));
        options.append(option);
    }
    return options;
}

QString defaultSubtitleBackground()
{
    return QStringLiteral("translucent");
}

bool isSubtitleBackground(const QString &background)
{
    const QString normalized = normalizedId(background);
    return normalized == QStringLiteral("none")
        || normalized == QStringLiteral("translucent")
        || normalized == QStringLiteral("solid");
}

QString subtitleBackgroundValue(const QString &background)
{
    const QString normalized = isSubtitleBackground(background)
        ? normalizedId(background)
        : defaultSubtitleBackground();
    if (normalized == QStringLiteral("none")) {
        return QStringLiteral("#00000000");
    }
    if (normalized == QStringLiteral("solid")) {
        return QStringLiteral("#FF000000");
    }
    return QStringLiteral("#80000000");
}

QString subtitleBackgroundLabel(const QString &background)
{
    const QString normalized = isSubtitleBackground(background)
        ? normalizedId(background)
        : defaultSubtitleBackground();
    if (normalized == QStringLiteral("none")) {
        return QStringLiteral("None");
    }
    if (normalized == QStringLiteral("solid")) {
        return QStringLiteral("Solid");
    }
    return QStringLiteral("Translucent");
}

QVariantList subtitleBackgroundOptions()
{
    QVariantList options;
    const QStringList ids{
        QStringLiteral("none"),
        QStringLiteral("translucent"),
        QStringLiteral("solid"),
    };
    for (const QString &id : ids) {
        QVariantMap option;
        option.insert(QStringLiteral("value"), id);
        option.insert(QStringLiteral("label"), subtitleBackgroundLabel(id));
        options.append(option);
    }
    return options;
}

QString defaultSubtitlePosition()
{
    return QStringLiteral("bottom");
}

bool isSubtitlePosition(const QString &position)
{
    const QString normalized = normalizedId(position);
    return normalized == QStringLiteral("bottom")
        || normalized == QStringLiteral("raised");
}

int subtitlePositionValue(const QString &position)
{
    return isSubtitlePosition(position) && normalizedId(position) == QStringLiteral("raised")
        ? 88
        : 100;
}

QString subtitlePositionLabel(const QString &position)
{
    return isSubtitlePosition(position) && normalizedId(position) == QStringLiteral("raised")
        ? QStringLiteral("Raised")
        : QStringLiteral("Bottom");
}

QVariantList subtitlePositionOptions()
{
    QVariantList options;
    const QStringList ids{
        QStringLiteral("bottom"),
        QStringLiteral("raised"),
    };
    for (const QString &id : ids) {
        QVariantMap option;
        option.insert(QStringLiteral("value"), id);
        option.insert(QStringLiteral("label"), subtitlePositionLabel(id));
        options.append(option);
    }
    return options;
}

double clampSubtitleDelay(double delay)
{
    if (!std::isfinite(delay)) {
        return 0.0;
    }
    return qBound(-300.0, delay, 300.0);
}

double steppedSubtitleDelay(double delay, double delta)
{
    const double next = clampSubtitleDelay(delay) + delta;
    return clampSubtitleDelay(std::round(next * 10.0) / 10.0);
}

QString subtitleDelayLabel(double delay)
{
    const double clamped = clampSubtitleDelay(delay);
    const double rounded = std::round(clamped * 10.0) / 10.0;
    if (qFuzzyIsNull(rounded)) {
        return QStringLiteral("0.0 s");
    }
    return QStringLiteral("%1%2 s")
        .arg(rounded > 0.0 ? QStringLiteral("+") : QStringLiteral("-"))
        .arg(QString::number(std::abs(rounded), 'f', 1));
}

double defaultSubtitleSpeed()
{
    return 1.0;
}

double clampSubtitleSpeed(double speed)
{
    if (!std::isfinite(speed)) {
        return defaultSubtitleSpeed();
    }
    return qBound(0.5, speed, 2.0);
}

double steppedSubtitleSpeed(double speed, int direction)
{
    constexpr double speedStep = 0.01;
    const double base = clampSubtitleSpeed(speed);
    const double step = direction < 0 ? -speedStep : direction > 0 ? speedStep : 0.0;
    return clampSubtitleSpeed(std::round((base + step) / speedStep) * speedStep);
}

QString subtitleSpeedLabel(double speed)
{
    return QString::number(clampSubtitleSpeed(speed), 'f', 2)
        + QStringLiteral("×");
}

int upNextLeadSeconds()
{
    return 20;
}

bool shouldPromptUpNext(double position, double duration, bool hasNext)
{
    if (!hasNext || duration <= 0.0 || position < 0.0) {
        return false;
    }
    const double remaining = duration - position;
    return remaining > 0.0 && remaining <= static_cast<double>(upNextLeadSeconds());
}

QString defaultTimeDisplay()
{
    return QStringLiteral("endsAt");
}

QString normalizeTimeDisplay(const QString &mode)
{
    const QString normalized = normalizedId(mode);
    if (normalized == QStringLiteral("remaining")) {
        return QStringLiteral("remaining");
    }
    if (normalized == QStringLiteral("total")) {
        return QStringLiteral("total");
    }
    return defaultTimeDisplay();
}

bool isTimeDisplay(const QString &mode)
{
    const QString normalized = normalizedId(mode);
    return normalized == QStringLiteral("endsat")
        || normalized == QStringLiteral("remaining")
        || normalized == QStringLiteral("total");
}

QString timeDisplayLabel(const QString &mode)
{
    const QString normalized = normalizeTimeDisplay(mode);
    if (normalized == QStringLiteral("remaining")) {
        return QStringLiteral("Remaining");
    }
    if (normalized == QStringLiteral("total")) {
        return QStringLiteral("Duration");
    }
    return QStringLiteral("Ends at");
}

QString nextTimeDisplay(const QString &mode)
{
    const QString normalized = normalizeTimeDisplay(mode);
    if (normalized == QStringLiteral("endsAt")) {
        return QStringLiteral("remaining");
    }
    if (normalized == QStringLiteral("remaining")) {
        return QStringLiteral("total");
    }
    return QStringLiteral("endsAt");
}

QVariantList timeDisplayOptions()
{
    QVariantList options;
    const QStringList ids{
        QStringLiteral("endsAt"),
        QStringLiteral("remaining"),
        QStringLiteral("total"),
    };
    for (const QString &id : ids) {
        QVariantMap option;
        option.insert(QStringLiteral("value"), id);
        option.insert(QStringLiteral("label"), timeDisplayLabel(id));
        options.append(option);
    }
    return options;
}

QString defaultAspectMode()
{
    return QStringLiteral("auto");
}

bool isAspectMode(const QString &mode)
{
    const QString normalized = normalizedId(mode);
    return normalized == QStringLiteral("auto")
        || normalized == QStringLiteral("16:9")
        || normalized == QStringLiteral("4:3")
        || normalized == QStringLiteral("2.35:1");
}

QString aspectOverrideValue(const QString &mode)
{
    const QString normalized = normalizedId(mode);
    if (normalized == QStringLiteral("auto")) {
        return QStringLiteral("-2");
    }
    if (isAspectMode(normalized)) {
        return normalized;
    }
    return QStringLiteral("-2");
}

QString aspectModeLabel(const QString &mode)
{
    const QString normalized = normalizedId(mode);
    if (!isAspectMode(normalized) || normalized == QStringLiteral("auto")) {
        return QStringLiteral("Auto");
    }
    return normalized;
}

QVariantList aspectModeOptions()
{
    QVariantList options;
    const QStringList ids{
        QStringLiteral("auto"),
        QStringLiteral("16:9"),
        QStringLiteral("4:3"),
        QStringLiteral("2.35:1"),
    };
    for (const QString &id : ids) {
        QVariantMap option;
        option.insert(QStringLiteral("value"), id);
        option.insert(QStringLiteral("label"), aspectModeLabel(id));
        options.append(option);
    }
    return options;
}

double clampPlaybackSpeed(double speed)
{
    if (!std::isfinite(speed)) {
        return 1.0;
    }
    return qBound(minimumSpeed, speed, maximumSpeed);
}

double steppedPlaybackSpeed(double speed, int direction)
{
    const double base = clampPlaybackSpeed(speed);
    const double step = direction < 0 ? -speedStep : direction > 0 ? speedStep : 0.0;
    return clampPlaybackSpeed(std::round((base + step) / speedStep) * speedStep);
}

QString playbackSpeedLabel(double speed)
{
    return numberLabel(clampPlaybackSpeed(speed)) + QStringLiteral("×");
}

QVariantList playbackSpeedOptions()
{
    QVariantList options;
    for (double speed = minimumSpeed; speed <= maximumSpeed + 0.001; speed += speedStep) {
        QVariantMap option;
        option.insert(QStringLiteral("value"), speed);
        option.insert(QStringLiteral("label"), playbackSpeedLabel(speed));
        options.append(option);
    }
    return options;
}
