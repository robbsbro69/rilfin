#include "core/liveupdates.h"

#include <QJsonArray>
#include <QJsonObject>
#include <QTextStream>
#include <QUrlQuery>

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

void ok(const char *name)
{
    out() << name << ": ok" << Qt::endl;
}

int fail(const char *name, const QString &detail)
{
    err() << name << ": FAIL";
    if (!detail.isEmpty()) {
        err() << " (" << detail << ")";
    }
    err() << Qt::endl;
    return 1;
}

QJsonObject libraryMessage(const char *itemsAddedKey, const char *foldersKey)
{
    QJsonArray added;
    added.append(QStringLiteral("item-1"));
    added.append(QStringLiteral("item-2"));
    QJsonArray updated;
    updated.append(QStringLiteral("item-3"));
    QJsonArray removed;
    removed.append(QStringLiteral("item-4"));
    QJsonArray folders;
    folders.append(QStringLiteral("folder-1"));

    QJsonObject data;
    data.insert(QString::fromLatin1(itemsAddedKey), added);
    data.insert(QStringLiteral("ItemsUpdated"), updated);
    data.insert(QStringLiteral("ItemsRemoved"), removed);
    data.insert(QString::fromLatin1(foldersKey), folders);

    QJsonObject message;
    message.insert(QStringLiteral("MessageType"), QStringLiteral("LibraryChanged"));
    message.insert(QStringLiteral("Data"), data);
    return message;
}

} // namespace

int main()
{
    {
        const QUrl http = LiveUpdates::socketUrl(QStringLiteral("http://localhost:8096"),
                                                 QStringLiteral("device-1"));
        if (http.scheme() != QStringLiteral("ws")
            || http.path() != QStringLiteral("/socket")) {
            return fail("socket url http", http.toString());
        }
        const QUrlQuery query(http);
        if (query.queryItemValue(QStringLiteral("deviceId")) != QStringLiteral("device-1")
            || query.hasQueryItem(QStringLiteral("api_key"))
            || query.hasQueryItem(QStringLiteral("AccessToken"))) {
            return fail("socket url auth", http.toString());
        }
        const QUrl https = LiveUpdates::socketUrl(QStringLiteral("https://media.example/base/"),
                                                  QStringLiteral("device-2"));
        if (https.scheme() != QStringLiteral("wss")
            || https.path() != QStringLiteral("/base/socket")) {
            return fail("socket url https", https.toString());
        }
        ok("socket url");
    }

    {
        const LiveUpdates::Event event =
            LiveUpdates::parseMessage(libraryMessage("ItemsAdded", "FoldersAddedTo"));
        if (event.type != LiveUpdates::EventType::LibraryChanged
            || event.itemsAdded != QStringList{ QStringLiteral("item-1"),
                                                QStringLiteral("item-2") }
            || event.itemsUpdated != QStringList{ QStringLiteral("item-3") }
            || event.itemsRemoved != QStringList{ QStringLiteral("item-4") }
            || event.foldersAdded != QStringList{ QStringLiteral("folder-1") }) {
            return fail("library changed parse", QStringLiteral("wrong fields"));
        }
        const LiveUpdates::Event alias =
            LiveUpdates::parseMessage(libraryMessage("ItemsAdded", "FoldersAdded"));
        if (alias.foldersAdded != QStringList{ QStringLiteral("folder-1") }) {
            return fail("library changed alias", QStringLiteral("folders alias ignored"));
        }
        ok("library changed parse");
    }

    {
        QJsonArray list;
        QJsonObject first;
        first.insert(QStringLiteral("ItemId"), QStringLiteral("a"));
        QJsonObject second;
        second.insert(QStringLiteral("ItemId"), QStringLiteral("b"));
        QJsonObject missing;
        list.append(first);
        list.append(missing);
        list.append(second);
        QJsonObject data;
        data.insert(QStringLiteral("UserDataList"), list);
        QJsonObject message;
        message.insert(QStringLiteral("MessageType"), QStringLiteral("UserDataChanged"));
        message.insert(QStringLiteral("Data"), data);

        const LiveUpdates::Event event = LiveUpdates::parseMessage(message);
        if (event.type != LiveUpdates::EventType::UserDataChanged
            || event.itemIds != QStringList{ QStringLiteral("a"), QStringLiteral("b") }) {
            return fail("user data parse", event.itemIds.join(','));
        }
        ok("user data parse");
    }

    {
        QJsonObject force;
        force.insert(QStringLiteral("MessageType"), QStringLiteral("ForceKeepAlive"));
        force.insert(QStringLiteral("Data"), 60);
        const LiveUpdates::Event event = LiveUpdates::parseMessage(force);
        if (event.type != LiveUpdates::EventType::ForceKeepAlive
            || event.keepAliveSeconds != 60) {
            return fail("force keepalive parse", QString::number(event.keepAliveSeconds));
        }

        QJsonObject keepAlive;
        keepAlive.insert(QStringLiteral("MessageType"), QStringLiteral("KeepAlive"));
        if (LiveUpdates::parseMessage(keepAlive).type
            != LiveUpdates::EventType::KeepAlive) {
            return fail("keepalive parse", QStringLiteral("wrong type"));
        }
        QJsonObject unknown;
        unknown.insert(QStringLiteral("MessageType"), QStringLiteral("SomethingElse"));
        if (LiveUpdates::parseMessage(unknown).type
            != LiveUpdates::EventType::Unknown) {
            return fail("unknown message", QStringLiteral("not ignored"));
        }
        ok("keepalive and unknown messages");
    }

    out() << "all live update checks passed" << Qt::endl;
    return 0;
}
