#pragma once

#include <QJsonObject>
#include <QString>
#include <QVector>

struct VideoChapter
{
    qint64 startTicks = 0;
    QString name;
    QString imageTag;
};

QVector<VideoChapter> parseChapters(const QJsonObject &itemJson);
int chapterIndexAt(const QVector<VideoChapter> &chapters, qint64 ticks);
