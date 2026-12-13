#include "core/apiclient.h"
#include "core/authmanager.h"
#include "core/configstore.h"
#include "core/homecontroller.h"
#include "core/librarycontroller.h"
#include "core/liveupdates.h"
#include "models/mediaitemmodel.h"
#include "sessionguard.h"
#include "testenv.h"

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QTemporaryDir>
#include <QTextStream>
#include <QThread>
#include <QTimer>
#include <QScopeGuard>
#include <QUrlQuery>

#include <functional>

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

template<typename Sender, typename Signal>
bool waitForSignal(Sender *sender, Signal signal, int timeoutMs = 20000)
{
    QEventLoop loop;
    QTimer timer;
    timer.setSingleShot(true);
    bool timedOut = false;

    QObject::connect(&timer, &QTimer::timeout, &loop, [&timedOut, &loop] {
        timedOut = true;
        loop.quit();
    });
    const QMetaObject::Connection connection =
        QObject::connect(sender, signal, &loop, &QEventLoop::quit);

    timer.start(timeoutMs);
    loop.exec();
    QObject::disconnect(connection);
    return !timedOut;
}

bool waitConnected(LiveUpdates &updates, int timeoutMs)
{
    QElapsedTimer timer;
    timer.start();
    while (!updates.isConnected() && timer.elapsed() < timeoutMs) {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 100);
        QThread::msleep(25);
    }
    return updates.isConnected();
}

bool runRequest(const std::function<void(ApiClient::Callback)> &start)
{
    QEventLoop loop;
    QTimer timer;
    timer.setSingleShot(true);
    bool done = false;
    bool success = false;
    start([&](const ApiClient::Response &response) {
        done = true;
        success = response.ok();
        loop.quit();
    });
    timer.start(20000);
    QObject::connect(&timer, &QTimer::timeout, &loop, &QEventLoop::quit);
    loop.exec();
    return done && success;
}

bool prepareConfig(QTemporaryDir &temporaryConfig)
{
    if (!temporaryConfig.isValid()) {
        return false;
    }
    qputenv("XDG_CONFIG_HOME", temporaryConfig.path().toUtf8());
    qputenv("XDG_CACHE_HOME", temporaryConfig.path().toUtf8());
    return true;
}

bool signIn(AuthManager &auth)
{
    auth.login(QStringLiteral("http://localhost:8096"),
               testUser(),
               testPass());
    if (!waitForSignal(&auth, &AuthManager::loginFinished)) {
        return false;
    }
    return auth.isAuthenticated();
}

bool findLibraryItem(ConfigStore &config, ApiClient &api,
                     HomeController &home, MediaItem &item)
{
    home.loadForUser(config.userId());
    if (!waitForSignal(&home, &HomeController::loaded)) {
        return false;
    }

    LibraryController library(&config, &api);
    for (const QVariant &value : home.libraries()) {
        const QVariantMap entry = value.toMap();
        library.load(entry.value(QStringLiteral("id")).toString(),
                     entry.value(QStringLiteral("name")).toString(),
                     entry.value(QStringLiteral("collectionType")).toString());
        if (!waitForSignal(&library, &LibraryController::loaded)) {
            continue;
        }
        for (const MediaItem &candidate : library.items()->items()) {
            if (!candidate.id.isEmpty()) {
                item = candidate;
                return true;
            }
        }
    }
    return false;
}

} // namespace

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);

    if (testUser().isEmpty()
        || testPass().isEmpty()) {
        err() << "RILFIN_TEST_USER and RILFIN_TEST_PASS must be set" << Qt::endl;
        return 2;
    }

    QTemporaryDir temporaryConfig;
    if (!prepareConfig(temporaryConfig)) {
        return fail("session config", QStringLiteral("could not prepare a temporary config"));
    }

    ConfigStore config;
    ApiClient api;
    api.setClientVersion(QStringLiteral(RILFIN_VERSION));
    api.setDeviceId(config.ensureDeviceId());
    AuthManager auth(&config, &api);
    SessionGuard sessionGuard(&auth);

    if (!signIn(auth)) {
        return fail("session", QStringLiteral("could not sign in with the test account"));
    }
    ok("session");

    HomeController home(&config, &api);
    MediaItem item;
    if (!findLibraryItem(config, api, home, item)) {
        return fail("live item", QStringLiteral("no library items"));
    }
    ok("found library item");

    LiveUpdates updates(&config);
    QStringList changedItems;
    QObject::connect(&updates, &LiveUpdates::userDataChanged,
                     [&changedItems](const QStringList &ids) {
                         changedItems.append(ids);
                     });
    updates.start();
    if (!waitConnected(updates, 15000)) {
        updates.stop();
        return fail("live socket", updates.errorMessage().isEmpty()
                        ? QStringLiteral("not connected")
                        : updates.errorMessage());
    }
    ok("live socket connected");

    const bool originalFavorite = item.favorite;
    const QString path = QStringLiteral("/UserFavoriteItems/") + item.id;
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("userId"), config.userId());
    const auto restoreFavorite = qScopeGuard([&] {
        runRequest([&](ApiClient::Callback callback) {
            if (originalFavorite) {
                api.post(path, query, std::move(callback));
            } else {
                api.del(path, query, std::move(callback));
            }
        });
    });
    const bool changed = runRequest([&](ApiClient::Callback callback) {
        if (originalFavorite) {
            api.del(path, query, std::move(callback));
        } else {
            api.post(path, query, std::move(callback));
        }
    });
    if (!changed) {
        updates.stop();
        return fail("user data change", QStringLiteral("request failed"));
    }

    if (!waitForSignal(&updates, &LiveUpdates::userDataChanged, 15000)) {
        updates.stop();
        return fail("user data event", QStringLiteral("timeout"));
    }
    if (!changedItems.contains(item.id)) {
        updates.stop();
        return fail("user data event", QStringLiteral("wrong item id"));
    }
    ok("user data event received");

    updates.stop();
    ok("user data restored");

    out() << "all live update live checks passed" << Qt::endl;
    return 0;
}
