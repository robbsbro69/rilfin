#include "mediasegments.h"

#include <QJsonArray>
#include <QJsonValue>

#include <algorithm>

bool MediaSegment::isValid() const
{
    return !type.isEmpty() && endTicks > startTicks && startTicks >= 0;
}

bool MediaSegment::contains(qint64 ticks) const
{
    return isValid() && ticks >= startTicks && ticks < endTicks;
}

bool MediaSegment::isIntro() const
{
    const QString normalized = type.trimmed().toLower();
    return normalized == QStringLiteral("intro") || normalized == QStringLiteral("preview")
        || normalized == QStringLiteral("recap");
}

bool MediaSegment::isCredits() const
{
    const QString normalized = type.trimmed().toLower();
    return normalized == QStringLiteral("outro") || normalized == QStringLiteral("credits");
}

QString MediaSegment::actionLabel() const
{
    if (isCredits()) {
        return QStringLiteral("Skip credits");
    }
    if (isIntro()) {
        return QStringLiteral("Skip intro");
    }
    return QString();
}

QVector<MediaSegment> parseMediaSegments(const QJsonObject &root)
{
    QVector<MediaSegment> segments;
    const QJsonArray items = root.value(QStringLiteral("Items")).toArray();
    segments.reserve(items.size());
    for (const QJsonValue &value : items) {
        const QJsonObject object = value.toObject();
        MediaSegment segment;
        segment.type = object.value(QStringLiteral("Type")).toString();
        segment.startTicks = static_cast<qint64>(
            object.value(QStringLiteral("StartTicks")).toDouble());
        segment.endTicks = static_cast<qint64>(
            object.value(QStringLiteral("EndTicks")).toDouble());
        if (segment.isValid()) {
            segments.append(segment);
        }
    }
    std::sort(segments.begin(), segments.end(),
              [](const MediaSegment &a, const MediaSegment &b) {
                  return a.startTicks < b.startTicks;
              });
    return segments;
}
