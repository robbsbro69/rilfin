#include "chapters.h"

#include <QJsonArray>

#include <algorithm>

QVector<VideoChapter> parseChapters(const QJsonObject &itemJson)
{
    QVector<VideoChapter> chapters;
    for (const QJsonValue &value :
         itemJson.value(QStringLiteral("Chapters")).toArray()) {
        const QJsonObject object = value.toObject();
        VideoChapter chapter;
        chapter.startTicks =
            static_cast<qint64>(object.value(QStringLiteral("StartPositionTicks"))
                                    .toDouble());
        chapter.name = object.value(QStringLiteral("Name")).toString().trimmed();
        chapter.imageTag = object.value(QStringLiteral("ImageTag")).toString();
        if (chapter.startTicks >= 0) {
            chapters.append(chapter);
        }
    }

    std::sort(chapters.begin(), chapters.end(),
              [](const VideoChapter &left, const VideoChapter &right) {
                  return left.startTicks < right.startTicks;
              });
    return chapters;
}

int chapterIndexAt(const QVector<VideoChapter> &chapters, qint64 ticks)
{
    int index = -1;
    for (int i = 0; i < chapters.size(); ++i) {
        if (chapters.at(i).startTicks <= ticks) {
            index = i;
        } else {
            break;
        }
    }
    return index;
}
