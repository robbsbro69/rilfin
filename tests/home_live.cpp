#include "core/apiclient.h"
#include "core/authmanager.h"
#include "core/configstore.h"
#include "sessionguard.h"
#include "core/homecontroller.h"
#include "models/latestrowsmodel.h"
#include "models/mediaitemmodel.h"

#include <QCoreApplication>
#include <QEventLoop>
#include <QTemporaryDir>
#include <QTextStream>
#include <QTimer>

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
bool waitForSignal(Sender *sender, Signal signal, int timeoutMs = 30000)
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

int itemsWithImages(const MediaItemModel *model)
{
    int count = 0;
    for (const MediaItem &item : model->items()) {
        if (!item.primaryTag.isEmpty() || !item.posterTag.isEmpty()) {
            ++count;
        }
    }
    return count;
}

} // namespace

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);

    const QString username = qEnvironmentVariable("REEL_TEST_USER");
    const QString password = qEnvironmentVariable("REEL_TEST_PASS");
    if (username.isEmpty() || password.isEmpty()) {
        err() << "REEL_TEST_USER and REEL_TEST_PASS must be set" << Qt::endl;
        return 2;
    }

    QTemporaryDir temporaryConfig;
    if (!temporaryConfig.isValid()) {
        return fail("temporary config", QStringLiteral("could not create directory"));
    }
    qputenv("XDG_CONFIG_HOME", temporaryConfig.path().toUtf8());

    ConfigStore config;
    ApiClient api;
    api.setClientVersion(QStringLiteral(REEL_VERSION));
    api.setDeviceId(config.ensureDeviceId());
    AuthManager auth(&config, &api);
    SessionGuard sessionGuard(&auth);

    auth.login(QStringLiteral("http://localhost:8096"), username, password);
    if (!waitForSignal(&auth, &AuthManager::loginFinished)) {
        return fail("login", QStringLiteral("timeout"));
    }
    if (!auth.isAuthenticated()) {
        return fail("login", auth.errorCode());
    }
    ok("login");

    HomeController home(&config, &api);
    home.loadForUser(config.userId());
    if (!waitForSignal(&home, &HomeController::loaded)) {
        return fail("home load", QStringLiteral("timeout"));
    }
    ok("home load finished");

    if (home.errorMessage() != QString()) {
        return fail("home libraries", home.errorMessage());
    }

    const QVariantList libraries = home.libraries();
    if (libraries.isEmpty()) {
        return fail("libraries", QStringLiteral("none returned"));
    }
    out() << "libraries: " << libraries.size() << Qt::endl;
    for (const QVariant &value : libraries) {
        const QVariantMap library = value.toMap();
        out() << "  - " << library.value(QStringLiteral("name")).toString()
              << " [" << library.value(QStringLiteral("collectionType")).toString() << "]"
              << Qt::endl;
    }
    ok("libraries loaded");

    const int continueCount = home.continueWatching()->count();
    const int nextUpCount = home.nextUp()->count();
    out() << "continue watching: " << continueCount << Qt::endl;
    out() << "next up: " << nextUpCount << Qt::endl;

    bool anyItems = continueCount > 0 || nextUpCount > 0;
    bool anyImages = itemsWithImages(home.continueWatching()) > 0
        || itemsWithImages(home.nextUp()) > 0;

    for (int i = 0; i < home.latestRows()->rowCount(); ++i) {
        MediaItemModel *model = home.latestRows()->modelAt(i);
        if (!model) {
            return fail("latest rows", QStringLiteral("missing model"));
        }
        out() << "latest row " << i << ": " << model->count() << " items"
              << " (" << itemsWithImages(model) << " with images)" << Qt::endl;
        anyItems = anyItems || model->count() > 0;
        anyImages = anyImages || itemsWithImages(model) > 0;
    }

    if (!anyItems) {
        return fail("home rows", QStringLiteral("all rows are empty"));
    }
    ok("home rows have data");

    if (!anyImages) {
        return fail("home artwork", QStringLiteral("no image tags returned"));
    }
    ok("home artwork metadata present");

    if (home.hero().value(QStringLiteral("title")).toString().isEmpty()) {
        return fail("hero", QStringLiteral("no title"));
    }
    ok("hero populated");

    auth.logout();
    if (!waitForSignal(&auth, &AuthManager::logoutFinished)) {
        return fail("logout", QStringLiteral("timeout"));
    }
    ok("logout");

    out() << "all home live checks passed" << Qt::endl;
    return 0;
}
