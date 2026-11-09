#include "core/apiclient.h"
#include "core/authmanager.h"
#include "core/configstore.h"
#include "core/detailcontroller.h"
#include "core/personcontroller.h"
#include "models/mediaitemmodel.h"
#include "sessionguard.h"

#include <QCoreApplication>
#include <QEventLoop>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QTextStream>
#include <QTimer>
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

bool fetch(ApiClient &api, const QString &path, const QUrlQuery &query, QJsonDocument *document)
{
    QEventLoop loop;
    QTimer timer;
    timer.setSingleShot(true);
    bool done = false;
    bool success = false;
    QObject::connect(&timer, &QTimer::timeout, &loop, &QEventLoop::quit);
    api.get(path, query, [&](const ApiClient::Response &response) {
        if (response.ok()) {
            *document = response.json;
            success = true;
        }
        done = true;
        loop.quit();
    });
    timer.start(30000);
    loop.exec();
    return done && success;
}

QStringList movieIds(ApiClient &api, const QString &userId)
{
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("userId"), userId);
    query.addQueryItem(QStringLiteral("recursive"), QStringLiteral("true"));
    query.addQueryItem(QStringLiteral("includeItemTypes"), QStringLiteral("Movie"));
    query.addQueryItem(QStringLiteral("limit"), QStringLiteral("30"));
    query.addQueryItem(QStringLiteral("fields"), QStringLiteral("Id"));

    QJsonDocument document;
    if (!fetch(api, QStringLiteral("/Items"), query, &document)) {
        return {};
    }
    QStringList ids;
    for (const QJsonValue &value :
         document.object().value(QStringLiteral("Items")).toArray()) {
        const QString id = value.toObject().value(QStringLiteral("Id")).toString();
        if (!id.isEmpty()) {
            ids.append(id);
        }
    }
    return ids;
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

    DetailController detail(&config, &api);
    QString personId;
    QString personName;
    for (const QString &movieId : movieIds(api, config.userId())) {
        detail.load(movieId);
        if (!waitForSignal(&detail, &DetailController::loaded)) {
            return fail("load movie", QStringLiteral("timeout"));
        }
        const QVariantList cast = detail.item().value(QStringLiteral("cast")).toList();
        if (!cast.isEmpty()) {
            const QVariantMap first = cast.first().toMap();
            personId = first.value(QStringLiteral("id")).toString();
            personName = first.value(QStringLiteral("name")).toString();
            break;
        }
    }
    if (personId.isEmpty()) {
        return fail("find person", QStringLiteral("no cast returned"));
    }
    ok("person from cast");

    PersonController person(&config, &api);
    person.load(personId);
    if (!waitForSignal(&person, &PersonController::loaded)) {
        return fail("load person", QStringLiteral("timeout"));
    }
    if (person.errorMessage() != QString()) {
        return fail("load person", person.errorMessage());
    }
    if (person.person().value(QStringLiteral("name")).toString() != personName) {
        return fail("person name", person.person().value(QStringLiteral("name")).toString());
    }
    if (person.person().value(QStringLiteral("overview")).toString().isEmpty()) {
        return fail("person biography", QStringLiteral("empty overview"));
    }
    if (person.titles()->count() == 0) {
        return fail("person titles", QStringLiteral("no library titles"));
    }
    ok("person biography and library titles");

    auth.logout();
    if (!waitForSignal(&auth, &AuthManager::logoutFinished)) {
        return fail("logout", QStringLiteral("timeout"));
    }
    ok("logout");

    out() << "all person live checks passed" << Qt::endl;
    return 0;
}
