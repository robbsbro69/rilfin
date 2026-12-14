#include "seasonutils.h"

#include <QJsonObject>
#include <QJsonValue>

QVariantList seasonsFromJson(const QJsonArray &array)
{
    QVariantList seasons;
    for (const QJsonValue &value : array) {
        const QJsonObject object = value.toObject();
        const QString id = object.value(QStringLiteral("Id")).toString();
        if (id.isEmpty()) {
            continue;
        }

        // Jellyfin can keep an empty season after its episodes are deleted.
        // Skip it, but only when the server explicitly reports a zero count;
        // a missing count means unknown and must not hide a valid season.
        const QJsonValue childCount = object.value(QStringLiteral("ChildCount"));
        if (!childCount.isUndefined() && !childCount.isNull()
            && childCount.toInt(-1) == 0) {
            continue;
        }

        const QJsonObject imageTags = object.value(QStringLiteral("ImageTags")).toObject();
        const QJsonObject userData = object.value(QStringLiteral("UserData")).toObject();

        QVariantMap season;
        season.insert(QStringLiteral("id"), id);
        season.insert(QStringLiteral("name"), object.value(QStringLiteral("Name")).toString());
        season.insert(QStringLiteral("indexNumber"),
                      object.value(QStringLiteral("IndexNumber")).toInt());
        season.insert(QStringLiteral("imageItemId"), id);
        season.insert(QStringLiteral("imageTag"),
                      imageTags.value(QStringLiteral("Primary")).toString());
        season.insert(QStringLiteral("watched"),
                      userData.value(QStringLiteral("Played")).toBool());
        seasons.append(season);
    }
    return seasons;
}
