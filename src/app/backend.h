#pragma once

#include "core/apiclient.h"
#include "core/authmanager.h"
#include "core/configstore.h"
#include "core/detailcontroller.h"
#include "core/homecontroller.h"
#include "core/librarycontroller.h"
#include "core/liveupdates.h"
#include "core/personcontroller.h"
#include "core/playlistcontroller.h"
#include "core/playbackcontroller.h"
#include "core/searchcontroller.h"
#include "core/settingscontroller.h"
#include "app/mpriscontroller.h"
#include "images/imagecache.h"
#include "images/imageurl.h"

#include <QObject>
#include <QSet>
#include <QString>

class JellyfinImageProvider;

class Backend : public QObject
{
    Q_OBJECT
    Q_PROPERTY(AuthManager *auth READ auth CONSTANT)
    Q_PROPERTY(HomeController *home READ home CONSTANT)
    Q_PROPERTY(DetailController *detail READ detail CONSTANT)
    Q_PROPERTY(PersonController *person READ person CONSTANT)
    Q_PROPERTY(PlaylistController *playlists READ playlists CONSTANT)
    Q_PROPERTY(PlaybackController *player READ player CONSTANT)
    Q_PROPERTY(LibraryController *library READ library CONSTANT)
    Q_PROPERTY(SearchController *search READ search CONSTANT)
    Q_PROPERTY(SettingsController *settings READ settings CONSTANT)
    Q_PROPERTY(LiveUpdates *liveUpdates READ liveUpdates CONSTANT)
    Q_PROPERTY(ImageUrl *images READ images CONSTANT)
    Q_PROPERTY(QString appVersion READ appVersion CONSTANT)

public:
    explicit Backend(QObject *parent = nullptr);

    AuthManager *auth();
    HomeController *home();
    DetailController *detail();
    PersonController *person();
    PlaylistController *playlists();
    PlaybackController *player();
    LibraryController *library();
    SearchController *search();
    SettingsController *settings();
    LiveUpdates *liveUpdates();
    ImageUrl *images();
    JellyfinImageProvider *imageProvider();
    QString appVersion() const;

private:
    void updateImageAuth();
    void releaseIdleMemory();
    void scheduleLiveRefresh();
    void runLiveRefresh();
    void onLibraryChanged(const QStringList &itemsAdded,
                          const QStringList &itemsUpdated,
                          const QStringList &itemsRemoved,
                          const QStringList &foldersAdded,
                          const QStringList &foldersRemoved);
    void onUserDataChanged(const QStringList &itemIds);

    ConfigStore m_config;
    ImageDiskCache m_imageCache;
    ApiClient m_api;
    AuthManager m_auth;
    HomeController m_home;
    DetailController m_detail;
    PersonController m_person;
    PlaylistController m_playlists;
    PlaybackController m_player;
    MprisController m_mpris;
    LibraryController m_library;
    SearchController m_search;
    SettingsController m_settings;
    LiveUpdates m_liveUpdates;
    ImageUrl m_images;
    JellyfinImageProvider *m_imageProvider = nullptr;
    class QTimer *m_liveRefreshTimer = nullptr;
    QSet<QString> m_changedItems;
    bool m_pendingLibraryChange = false;
    bool m_pendingUserDataChange = false;
    bool m_deferredLiveRefresh = false;
};
