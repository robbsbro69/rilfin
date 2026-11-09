#include "core/apiclient.h"
#include "core/authmanager.h"
#include "core/configstore.h"
#include "sessionguard.h"

#include <QCoreApplication>
#include <QDir>
#include <QEventLoop>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QTextStream>
#include <QTimer>

#include <cstdlib>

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

bool pass(const char *name)
{
    out() << name << ": ok" << Qt::endl;
    return true;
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

bool readConfigJson(const ConfigStore &config, QJsonObject *object, QByteArray *raw = nullptr)
{
    QFile file(config.configFilePath());
    if (!file.open(QIODevice::ReadOnly)) {
        return false;
    }
    const QByteArray data = file.readAll();
    if (raw) {
        *raw = data;
    }
    const QJsonDocument document = QJsonDocument::fromJson(data);
    if (!document.isObject()) {
        return false;
    }
    *object = document.object();
    return true;
}

bool configModeIsPrivate(const ConfigStore &config)
{
    const QFileInfo info(config.configFilePath());
    const QFileDevice::Permissions permissions = info.permissions();
    const QFileDevice::Permissions expected =
        QFileDevice::ReadOwner | QFileDevice::WriteOwner
        | QFileDevice::ReadUser | QFileDevice::WriteUser;
    if (permissions != expected) {
        err() << "mode check: path=" << info.filePath()
              << " exists=" << info.exists()
              << " perms=" << QString::number(static_cast<int>(permissions), 16)
              << " expected=" << QString::number(static_cast<int>(expected), 16)
              << Qt::endl;
    }
    return permissions == expected;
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
        err() << "could not create a temporary config directory" << Qt::endl;
        return 1;
    }
    qputenv("XDG_CONFIG_HOME", temporaryConfig.path().toUtf8());

    ConfigStore config;
    ApiClient api;
    api.setClientVersion(QStringLiteral(REEL_VERSION));
    api.setDeviceId(config.ensureDeviceId());
    AuthManager auth(&config, &api);
    SessionGuard sessionGuard(&auth);

    if (!configModeIsPrivate(config)) {
        return fail("initial config mode 0600", config.configFilePath());
    }
    pass("initial config mode 0600");

    const QString deviceId = config.deviceId();
    if (deviceId.isEmpty()) {
        return fail("stable device id", QStringLiteral("empty"));
    }

    auth.login(QStringLiteral("http://127.0.0.1:1"), username, password);
    if (!waitForSignal(&auth, &AuthManager::loginFinished)) {
        return fail("server unreachable", QStringLiteral("timeout"));
    }
    if (auth.isAuthenticated() || auth.errorCode() != QStringLiteral("unreachable")) {
        return fail("server unreachable", auth.errorCode());
    }
    pass("server unreachable is distinct");

    auth.login(QStringLiteral("http://localhost:8096"), username, password);
    if (!waitForSignal(&auth, &AuthManager::loginFinished)) {
        return fail("valid login", QStringLiteral("timeout"));
    }
    if (!auth.isAuthenticated() || auth.errorCode() != QString())
        return fail("valid login", auth.errorCode());
    pass("valid login");

    if (!config.hasSession()) {
        return fail("session persisted", QStringLiteral("no session in memory"));
    }
    if (config.deviceId() != deviceId) {
        return fail("stable device id", QStringLiteral("changed after login"));
    }
    pass("stable device id");

    QJsonObject stored;
    QByteArray rawConfig;
    if (!readConfigJson(config, &stored, &rawConfig)) {
        return fail("config readable", QStringLiteral("invalid JSON"));
    }
    if (stored.value(QStringLiteral("accessToken")).toString().isEmpty()
        || stored.value(QStringLiteral("userId")).toString().isEmpty()) {
        return fail("session persisted", QStringLiteral("missing token or user id"));
    }
    if (stored.contains(QStringLiteral("password"))
        || stored.contains(QStringLiteral("Pw"))
        || rawConfig.contains(password.toUtf8())) {
        return fail("password not persisted", QStringLiteral("password found in config"));
    }
    if (!configModeIsPrivate(config)) {
        return fail("config mode 0600 after login", config.configFilePath());
    }
    pass("session persisted with mode 0600");
    pass("password not persisted");

    ConfigStore restoredConfig;
    ApiClient restoredApi;
    restoredApi.setClientVersion(QStringLiteral(REEL_VERSION));
    restoredApi.setDeviceId(restoredConfig.ensureDeviceId());
    AuthManager restoredAuth(&restoredConfig, &restoredApi);
    SessionGuard restoredGuard(&restoredAuth);
    restoredAuth.restoreSession();
    if (!waitForSignal(&restoredAuth, &AuthManager::restoreFinished)) {
        return fail("restore session", QStringLiteral("timeout"));
    }
    if (!restoredAuth.isAuthenticated()) {
        return fail("restore session", restoredAuth.errorCode());
    }
    if (restoredConfig.deviceId() != deviceId) {
        return fail("stable device id", QStringLiteral("changed after restore"));
    }
    pass("session restore via /Users/Me");

    restoredAuth.logout();
    if (!waitForSignal(&restoredAuth, &AuthManager::logoutFinished)) {
        return fail("logout", QStringLiteral("timeout"));
    }
    if (restoredAuth.isAuthenticated() || restoredConfig.hasSession()) {
        return fail("logout", QStringLiteral("session still present"));
    }

    QJsonObject afterLogout;
    if (!readConfigJson(restoredConfig, &afterLogout)) {
        return fail("logout", QStringLiteral("config unreadable"));
    }
    if (!afterLogout.value(QStringLiteral("accessToken")).toString().isEmpty()) {
        return fail("logout", QStringLiteral("token still persisted"));
    }
    if (!configModeIsPrivate(restoredConfig)) {
        return fail("config mode 0600 after logout", restoredConfig.configFilePath());
    }
    pass("logout clears session");
    pass("config mode 0600 after logout");

    restoredAuth.login(QStringLiteral("http://localhost:8096"), username, password + QStringLiteral("-wrong"));
    if (!waitForSignal(&restoredAuth, &AuthManager::loginFinished)) {
        return fail("wrong password", QStringLiteral("timeout"));
    }
    if (restoredAuth.isAuthenticated()
        || restoredAuth.errorCode() != QStringLiteral("invalid_credentials")) {
        return fail("wrong password", restoredAuth.errorCode());
    }
    pass("wrong password is distinct");

    out() << "all auth live checks passed" << Qt::endl;
    return 0;
}
