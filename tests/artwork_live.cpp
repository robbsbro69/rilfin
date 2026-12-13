#include "core/apiclient.h"
#include "core/authmanager.h"
#include "core/configstore.h"
#include "core/homecontroller.h"
#include "core/librarycontroller.h"
#include "models/mediaitemmodel.h"
#include "sessionguard.h"
#include "testenv.h"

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

} // namespace

// Covers the poster image fallback chain against a real server: an item with
// no Primary image must borrow its backdrop (and keep the Backdrop image type
// with the backdrop tag), like Jellyfin's own clients do.
int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);

    const QString username = testUser();
    const QString password = testPass();
    if (username.isEmpty() || password.isEmpty()) {
        err() << "RILFIN_TEST_USER and RILFIN_TEST_PASS must be set" << Qt::endl;
        return 2;
    }

    QTemporaryDir temporaryConfig;
    if (!temporaryConfig.isValid()) {
        return fail("temporary config", QStringLiteral("could not create directory"));
    }
    qputenv("XDG_CONFIG_HOME", temporaryConfig.path().toUtf8());

    ConfigStore config;
    ApiClient api;
    api.setClientVersion(QStringLiteral(RILFIN_VERSION));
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
    ok("home load");

    int checked = 0;
    int backdropPosters = 0;

    for (const QVariant &value : home.libraries()) {
        const QVariantMap library = value.toMap();
        const QString id = library.value(QStringLiteral("id")).toString();
        const QString name = library.value(QStringLiteral("name")).toString();
        const QString type = library.value(QStringLiteral("collectionType")).toString();
        if (id.isEmpty()) {
            continue;
        }

        LibraryController controller(&config, &api);
        controller.load(id, name, type);
        if (!waitForSignal(&controller, &LibraryController::loaded)) {
            return fail("library load", name + QStringLiteral(" timeout"));
        }
        if (!controller.errorMessage().isEmpty()) {
            return fail("library load", controller.errorMessage());
        }

        MediaItemModel *model = controller.items();
        for (const MediaItem &item : model->items()) {
            ++checked;

            if (item.posterTag.isEmpty() && !item.backdropTag.isEmpty()) {
                return fail("backdrop poster missing",
                            item.name + QStringLiteral(" (") + name + QStringLiteral(")"));
            }
            if (!item.posterTag.isEmpty() && item.posterImageType.isEmpty()) {
                return fail("poster type missing", item.name);
            }
            if (!item.primaryTag.isEmpty() && item.primaryImageType.isEmpty()) {
                return fail("primary type missing", item.name);
            }

            if (item.posterImageType != QStringLiteral("Backdrop")) {
                continue;
            }

            ++backdropPosters;
            if (!item.primaryTag.isEmpty()) {
                return fail("backdrop poster has primary", item.name);
            }
            if (item.posterItemId != item.backdropItemId
                || item.posterTag != item.backdropTag) {
                return fail("backdrop poster mismatch", item.name);
            }

            const int row = model->indexOfItemId(item.id);
            if (row < 0) {
                return fail("backdrop poster row", item.name);
            }
            const QModelIndex index = model->index(row, 0);
            if (model->data(index, MediaItemModel::ImageTypeRole).toString()
                    != QStringLiteral("Backdrop")
                || model->data(index, MediaItemModel::ImageTagRole).toString()
                    != item.backdropTag
                || model->data(index, MediaItemModel::ImageItemIdRole).toString()
                    != item.backdropItemId) {
                return fail("backdrop poster roles", item.name);
            }

            out() << "backdrop poster: " << item.name << " in " << name
                  << " (" << item.posterTag << ")" << Qt::endl;
            ok("backdrop poster fallback");
        }
    }

    if (checked == 0) {
        return fail("library items", QStringLiteral("no items checked"));
    }
    out() << "checked " << checked << " items, " << backdropPosters
          << " using a backdrop as their poster" << Qt::endl;
    ok("poster image types");

    auth.logout();
    if (!waitForSignal(&auth, &AuthManager::logoutFinished)) {
        return fail("logout", QStringLiteral("timeout"));
    }
    sessionGuard.cleanup();
    ok("logout");

    out() << "all artwork live checks passed" << Qt::endl;
    return 0;
}
