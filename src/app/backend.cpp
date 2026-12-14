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
    , m_playlists(&m_config, &m_api)
    , m_player(&m_config, &m_api)
    , m_mpris(&m_config, &m_player)
    , m_library(&m_config, &m_api)
    , m_search(&m_config, &m_api)
    , m_settings(&m_config, &m_auth, &m_imageCache)
    , m_liveUpdates(&m_config)
    , m_liveRefreshTimer(new QTimer(this))
{
    m_api.setClientVersion(QStringLiteral(RILFIN_VERSION));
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
            m_playlists.loadForUser(m_config.userId());
            m_liveUpdates.start();
        } else {
            m_liveUpdates.stop();
            m_home.clear();
            m_detail.clear();
            m_person.clear();
            m_playlists.clear();
            m_player.stop();
            m_search.clear();
        }
    });

    m_liveRefreshTimer->setSingleShot(true);
    m_liveRefreshTimer->setInterval(1200);
    connect(m_liveRefreshTimer, &QTimer::timeout, this, &Backend::runLiveRefresh);
    connect(&m_liveUpdates, &LiveUpdates::libraryChanged, this,
            &Backend::onLibraryChanged);
    connect(&m_liveUpdates, &LiveUpdates::userDataChanged, this,
            &Backend::onUserDataChanged);
    connect(&m_config, &ConfigStore::serverUrlChanged, this, [this] {
        m_liveUpdates.stop();
        if (m_auth.isAuthenticated()) {
            m_liveUpdates.start();
        }
    });

    connect(&m_player, &PlaybackController::activeChanged, this, [this] {
        if (!m_player.isActive()) {
            if (m_imageProvider) {
                m_imageProvider->clearTrickplayCache();
            }
            releaseIdleMemory();
            if (m_deferredLiveRefresh) {
                m_deferredLiveRefresh = false;
                runLiveRefresh();
            }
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

PlaylistController *Backend::playlists()
{
    return &m_playlists;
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

LiveUpdates *Backend::liveUpdates()
{
    return &m_liveUpdates;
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
    return QStringLiteral(RILFIN_VERSION);
}

void Backend::releaseIdleMemory()
{
#if defined(__GLIBC__)
    QTimer::singleShot(1500, this, [] { malloc_trim(0); });
#endif
}

void Backend::onLibraryChanged(const QStringList &itemsAdded,
                               const QStringList &itemsUpdated,
                               const QStringList &itemsRemoved,
                               const QStringList &foldersAdded,
                               const QStringList &foldersRemoved)
{
    Q_UNUSED(foldersAdded)
    Q_UNUSED(foldersRemoved)
    m_pendingLibraryChange = true;
    for (const QString &id : itemsAdded) {
        m_changedItems.insert(id);
    }
    for (const QString &id : itemsUpdated) {
        m_changedItems.insert(id);
    }
    for (const QString &id : itemsRemoved) {
        m_changedItems.insert(id);
    }
    scheduleLiveRefresh();
}

void Backend::onUserDataChanged(const QStringList &itemIds)
{
    m_pendingUserDataChange = true;
    for (const QString &id : itemIds) {
        m_changedItems.insert(id);
    }
    scheduleLiveRefresh();
}

void Backend::scheduleLiveRefresh()
{
    if (m_player.isActive()) {
        m_deferredLiveRefresh = true;
        return;
    }
    m_liveRefreshTimer->start();
}

void Backend::runLiveRefresh()
{
    if (m_player.isActive()) {
        m_deferredLiveRefresh = true;
        return;
    }

    const bool libraryChanged = m_pendingLibraryChange;
    const bool userDataChanged = m_pendingUserDataChange;
    const QSet<QString> changedItems = m_changedItems;
    m_pendingLibraryChange = false;
    m_pendingUserDataChange = false;
    m_changedItems.clear();

    if (!libraryChanged && !userDataChanged) {
        return;
    }

    m_home.refreshQuietly();
    if (libraryChanged) {
        m_library.refreshQuietly();
        m_playlists.refresh();
    }

    const QString detailId =
        m_detail.item().value(QStringLiteral("id")).toString();
    if (!detailId.isEmpty() && changedItems.contains(detailId)) {
        m_detail.refresh();
    }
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
