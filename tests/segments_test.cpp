#include "core/mediasegments.h"

#include <QCoreApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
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

    const QJsonObject root = QJsonDocument::fromJson(R"({
        "Items": [
            { "Type": "Outro", "StartTicks": 500000000, "EndTicks": 600000000 },
            { "Type": "Intro", "StartTicks": 100000000, "EndTicks": 200000000 },
            { "Type": "Recap", "StartTicks": 0, "EndTicks": 50000000 },
            { "Type": "Preview", "StartTicks": 300000000, "EndTicks": 320000000 },
            { "Type": "Intro", "StartTicks": 900, "EndTicks": 900 }
        ]
    })").object();

    const QVector<MediaSegment> segments = parseMediaSegments(root);
    if (segments.size() != 4) {
        return fail("parse", QStringLiteral("expected 4 valid segments, got %1").arg(segments.size()));
    }
    if (segments.first().type != QStringLiteral("Recap")) {
        return fail("sort", segments.first().type);
    }
    if (segments.at(1).type != QStringLiteral("Intro") || !segments.at(1).isIntro()) {
        return fail("intro", segments.at(1).type);
    }
    if (!segments.at(1).contains(150000000) || segments.at(1).contains(200000000)) {
        return fail("contains", QStringLiteral("half-open interval expected"));
    }
    if (segments.at(1).actionLabel() != QStringLiteral("Skip intro")) {
        return fail("intro label", segments.at(1).actionLabel());
    }
    if (!segments.last().isCredits()
        || segments.last().actionLabel() != QStringLiteral("Skip credits")) {
        return fail("credits label", segments.last().actionLabel());
    }
    if (!parseMediaSegments(QJsonObject()).isEmpty()) {
        return fail("empty", QStringLiteral("empty root should have no segments"));
    }

    out() << "media segment parsing: ok" << Qt::endl;
    return 0;
}
