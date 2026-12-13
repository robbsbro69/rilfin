#include "core/seasonutils.h"

#include <QCoreApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QTextStream>

namespace {

QTextStream &out()
{
    static QTextStream stream(stdout);
    return stream;
}

QTextStream &err()
{
    static QTextStream stream(stderr);
    return stream;
}

int fail(const char *name, const QString &detail)
{
    err() << name << ": FAIL (" << detail << ")" << Qt::endl;
    return 1;
}

} // namespace

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);

    const QJsonArray items = QJsonDocument::fromJson(R"([
        {"Id": "season6", "Name": "Season 6", "IndexNumber": 6, "ChildCount": 0},
        {"Id": "season7", "Name": "Season 7", "IndexNumber": 7, "ChildCount": 23,
         "ImageTags": {"Primary": "tag7"}, "UserData": {"Played": true}},
        {"Id": "specials", "Name": "Specials", "IndexNumber": 0, "ChildCount": 3},
        {"Id": "season8", "Name": "Season 8", "IndexNumber": 8},
        {"Id": "season9", "Name": "Season 9", "IndexNumber": 9, "ChildCount": null},
        {"Id": "", "Name": "Broken", "IndexNumber": 10, "ChildCount": 4}
    ])").array();

    const QVariantList seasons = seasonsFromJson(items);
    if (seasons.size() != 4) {
        return fail("season count", QString::number(seasons.size()));
    }

    QStringList ids;
    for (const QVariant &value : seasons) {
        ids.append(value.toMap().value(QStringLiteral("id")).toString());
    }
    const QStringList expected = { QStringLiteral("season7"), QStringLiteral("specials"),
                                   QStringLiteral("season8"), QStringLiteral("season9") };
    if (ids != expected) {
        return fail("season ids", ids.join(QStringLiteral(",")));
    }
    if (ids.contains(QStringLiteral("season6"))) {
        return fail("empty season", QStringLiteral("season 6 was not filtered"));
    }

    const QVariantMap season7 = seasons.at(0).toMap();
    if (season7.value(QStringLiteral("name")).toString() != QStringLiteral("Season 7")
        || season7.value(QStringLiteral("indexNumber")).toInt() != 7
        || season7.value(QStringLiteral("imageItemId")).toString() != QStringLiteral("season7")
        || season7.value(QStringLiteral("imageTag")).toString() != QStringLiteral("tag7")
        || !season7.value(QStringLiteral("watched")).toBool()) {
        return fail("season fields", QStringLiteral("unexpected values"));
    }

    if (seasonsFromJson(QJsonArray()).isEmpty() == false) {
        return fail("empty input", QStringLiteral("expected no seasons"));
    }

    out() << "all season checks passed" << Qt::endl;
    return 0;
}
