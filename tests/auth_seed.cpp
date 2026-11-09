#include "core/apiclient.h"
#include "core/authmanager.h"
#include "core/configstore.h"

#include <QCoreApplication>
#include <QDir>
#include <QEventLoop>
#include <QTextStream>
#include <QTimer>

#include <cstdlib>

namespace {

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

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);

    const QString configDir = qEnvironmentVariable("REEL_TEST_CONFIG_DIR");
    const QString username = qEnvironmentVariable("REEL_TEST_USER");
    const QString password = qEnvironmentVariable("REEL_TEST_PASS");
    if (configDir.isEmpty() || username.isEmpty() || password.isEmpty()) {
        QTextStream(stderr) << "REEL_TEST_CONFIG_DIR, REEL_TEST_USER and REEL_TEST_PASS must be set"
                            << Qt::endl;
        return 2;
    }

    if (!QDir().mkpath(configDir)) {
        QTextStream(stderr) << "could not create config directory" << Qt::endl;
        return 1;
    }
    qputenv("XDG_CONFIG_HOME", configDir.toUtf8());

    ConfigStore config;
    ApiClient api;
    api.setClientVersion(QStringLiteral(REEL_VERSION));
    api.setDeviceId(config.ensureDeviceId());
    AuthManager auth(&config, &api);

    auth.login(QStringLiteral("http://localhost:8096"), username, password);
    if (!waitForSignal(&auth, &AuthManager::loginFinished)) {
        QTextStream(stderr) << "login timed out" << Qt::endl;
        return 1;
    }
    if (!auth.isAuthenticated()) {
        QTextStream(stderr) << "login failed: " << auth.errorCode() << Qt::endl;
        return 1;
    }

    QTextStream(stdout) << "session seeded" << Qt::endl;
    return 0;
}
