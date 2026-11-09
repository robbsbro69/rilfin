#pragma once

#include <QJsonObject>
#include <QString>
#include <QVector>

struct MediaSegment
{
    QString type;
    qint64 startTicks = 0;
    qint64 endTicks = 0;

    bool isValid() const;
    bool contains(qint64 ticks) const;
    bool isIntro() const;
    bool isCredits() const;
    QString actionLabel() const;
};

QVector<MediaSegment> parseMediaSegments(const QJsonObject &root);
