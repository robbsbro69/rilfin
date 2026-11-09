#include "backend.h"

#include "images/imageprovider.h"

#include <QGuiApplication>
#include <QScreen>
#include <QTimer>
#include <QUrl>

#if defined(__GLIBC__)
#include <malloc.h>
#endif

Backend::Backend(QObject *parent)
    : QObject(parent)
    , m_imageCache(this)
    , m_auth(&m_config, &m_api)
    , m_home(&m_config, &m_api)
    , m_detail(&m_config, &m_api)
    , m_person(&m_config, &m_api)
    , m_player(&m_config, &m_api)
    , m_mpris(&m_config, &m_player)
    , m_library(&m_config, &m_api)
    , m_search(&m_config, &m_api)
    , m_settings(&m_config, &m_auth, &m_imageCache)
{
    m_api.setClientVersion(QStringLiteral(REEL_VERSION));
    m_api.setBaseUrl(QUrl(m_config.serverUrl()));
    m_api.setDeviceId(m_config.ensureDeviceId());
    m_api.setToken(m_config.accessToken());

    if (QScreen *screen = QGuiApplication::primaryScreen()) {
        m_images.setPixelRatio(screen->devicePixelRatio());
    }

    m_imageCache.setLimitBytes(static_cast<qint64>(m_config.imageCacheLimitMb())
                               * 1024LL * 1024LL);
    connect(&m_config, &ConfigStore::imageCacheLimitMbChanged, this, [this] {
        m_imageCache.setLimitBytes(static_cast<qint64>(m_config.imageCacheLimitMb())
                                   * 1024LL * 1024LL);
    });

    m_imageProvider = new JellyfinImageProvider(&m_imageCache);
    updateImageAuth();

    connect(&m_config, &ConfigStore::serverUrlChanged, this, &Backend::updateImageAuth);
    connect(&m_auth, &AuthManager::authenticatedChanged, this, &Backend::updateImageAuth);
    connect(&m_auth, &AuthManager::authenticatedChanged, this, [this] {
        if (m_auth.isAuthenticated()) {
            m_home.loadForUser(m_config.userId());
        } else {
            m_home.clear();
            m_detail.clear();
            m_person.clear();
            m_player.stop();
            m_search.clear();
        }
    });

    connect(&m_player, &PlaybackController::activeChanged, this, [this] {
        if (!m_player.isActive()) {
            if (m_imageProvider) {
                m_imageProvider->clearTrickplayCache();
            }
            releaseIdleMemory();
        }
    });
    connect(&m_home, &HomeController::loaded, this, &Backend::releaseIdleMemory);
    connect(&m_detail, &DetailController::favoriteChanged,
            &m_home, &HomeController::refreshFavorites);

    QTimer::singleShot(0, &m_auth, &AuthManager::restoreSession);
}

AuthManager *Backend::auth()
{
    return &m_auth;
}

HomeController *Backend::home()
{
    return &m_home;
}

DetailController *Backend::detail()
{
    return &m_detail;
}

PersonController *Backend::person()
{
    return &m_person;
}

PlaybackController *Backend::player()
{
    return &m_player;
}

LibraryController *Backend::library()
{
    return &m_library;
}

SearchController *Backend::search()
{
    return &m_search;
}

SettingsController *Backend::settings()
{
    return &m_settings;
}

ImageUrl *Backend::images()
{
    return &m_images;
}

JellyfinImageProvider *Backend::imageProvider()
{
    return m_imageProvider;
}

QString Backend::appVersion() const
{
    return QStringLiteral(REEL_VERSION);
}

void Backend::releaseIdleMemory()
{
#if defined(__GLIBC__)
    QTimer::singleShot(1500, this, [] { malloc_trim(0); });
#endif
}

void Backend::updateImageAuth()
{
    if (!m_imageProvider) {
        return;
    }
    m_imageProvider->setAuth(m_config.serverUrl(),
                             m_config.deviceId(),
                             m_config.accessToken());
}
