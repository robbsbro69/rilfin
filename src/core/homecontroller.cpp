#include "homecontroller.h"

#include <QDateTime>

#include "apiclient.h"
#include "configstore.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPointer>
#include <QSharedPointer>
#include <QSet>
#include <QUrlQuery>

#include <utility>

HomeController::HomeController(ConfigStore *config, ApiClient *api, QObject *parent)
    : QObject(parent)
    , m_config(config)
    , m_api(api)
{
    Q_ASSERT(m_config);
    Q_ASSERT(m_api);

    connect(m_config, &ConfigStore::libraryPreferencesChanged,
            this, &HomeController::applyLibraryPreferences);
}

MediaItemModel *HomeController::continueWatching()
{
    return &m_continueWatching;
}

MediaItemModel *HomeController::nextUp()
{
    return &m_nextUp;
}

MediaItemModel *HomeController::favorites()
{
    return &m_favorites;
}

LatestRowsModel *HomeController::latestRows()
{
    return &m_latestRows;
}

QVariantList HomeController::libraries() const
{
    return m_libraries;
}

QVariantList HomeController::allLibraries() const
{
    return m_allLibraries;
}

QVariantMap HomeController::libraryIconsMap() const
{
    QVariantMap map;
    for (const QVariant &value : m_allLibraries) {
        const QVariantMap lib = value.toMap();
        map.insert(lib.value(QStringLiteral("id")).toString(),
                   lib.value(QStringLiteral("iconKind")).toString());
    }
    return map;
}

QStringList HomeController::hiddenLibraryIds() const
{
    return m_config->hiddenLibraryIds();
}

QVariantMap HomeController::hero() const
{
    return m_hero;
}

QVariantList HomeController::heroItems() const
{
    return m_heroItems;
}

bool HomeController::isLoading() const
{
    return m_loading;
}

QString HomeController::errorMessage() const
{
    return m_errorMessage;
}

void HomeController::loadForUser(const QString &userId)
{
    loadInternal(userId, false);
}

void HomeController::loadInternal(const QString &userId, bool retain)
{
    if (userId.isEmpty()) {
        clear();
        return;
    }

    const int generation = ++m_generation;
    m_userId = userId;
    m_pendingRequests = 0;
    m_latestPending = 0;
    setLoading(false);
    setError(QString());

    if (!retain) {
        m_heroItems.clear();
        setHeroMap({});

        m_libraries.clear();
        m_allLibraries.clear();
        emit librariesChanged();
        emit allLibrariesChanged();
        emit libraryIconsChanged();

        m_continueWatching.clear();
        m_nextUp.clear();
        m_favorites.clear();
        m_latestRows.clear();
        m_continueWatching.setLoading(true);
        m_nextUp.setLoading(true);
        m_favorites.setLoading(true);
    }

    beginRequest();
    beginRequest();
    beginRequest();
    beginRequest();

    QUrlQuery viewsQuery;
    viewsQuery.addQueryItem(QStringLiteral("userId"), userId);
    viewsQuery.addQueryItem(QStringLiteral("includeExternalContent"), QStringLiteral("false"));
    m_api->get(QStringLiteral("/UserViews"), viewsQuery,
               [this, generation, retain](const ApiClient::Response &response) {
                   if (generation != m_generation) {
                       return;
                   }

                   if (!response.ok()) {
                       setError(QStringLiteral("Couldn't load your Jellyfin libraries."));
                       endRequest();
                       return;
                   }

                   const QJsonArray views =
                       response.json.object().value(QStringLiteral("Items")).toArray();
                   QVariantList libraries;
                   QVector<QPair<QString, QString>> libraryIds;
                   for (const QJsonValue &value : views) {
                       const QJsonObject view = value.toObject();
                       const QString id = view.value(QStringLiteral("Id")).toString();
                       const QString name = view.value(QStringLiteral("Name")).toString();
                       if (id.isEmpty() || name.isEmpty()) {
                           continue;
                       }
                       const QString collectionType =
                           view.value(QStringLiteral("CollectionType")).toString();
                       const QString defaultIcon = iconForLibrary(collectionType, name);
                       const QString customIcon = m_config->libraryIcon(id);
                       QVariantMap library;
                       library.insert(QStringLiteral("id"), id);
                       library.insert(QStringLiteral("name"), name);
                       library.insert(QStringLiteral("collectionType"), collectionType);
                       library.insert(QStringLiteral("defaultIconKind"), defaultIcon);
                       library.insert(QStringLiteral("iconKind"),
                                      customIcon.isEmpty() ? defaultIcon : customIcon);
                       library.insert(QStringLiteral("itemCount"), -1);
                       libraries.append(library);
                       libraryIds.append({ id, name });
                   }
                   m_allLibraries = libraries;
                   applyLibraryPreferences();
                   emit allLibrariesChanged();
                   emit libraryIconsChanged();

                   if (retain) {
                       m_latestRows.syncLibraries(libraryIds);
                   }
                   for (const auto &library : libraryIds) {
                       MediaItemModel *model = retain
                           ? m_latestRows.modelAt(m_latestRows.indexOfLibrary(library.first))
                           : m_latestRows.addRow(library.first, library.second);
                       ++m_latestPending;
                       beginRequest();
                       fetchLatest(generation, library.first, library.second);
                       Q_UNUSED(model);
                   }
                   for (const QVariant &value : std::as_const(m_allLibraries)) {
                       const QVariantMap library = value.toMap();
                       resolveLibraryMeta(generation,
                                          library.value(QStringLiteral("id")).toString(),
                                          library.value(QStringLiteral("collectionType")).toString());
                   }
                   endRequest();
               });

    QUrlQuery resumeQuery;
    resumeQuery.addQueryItem(QStringLiteral("userId"), userId);
    resumeQuery.addQueryItem(QStringLiteral("limit"), QStringLiteral("12"));
    resumeQuery.addQueryItem(QStringLiteral("mediaTypes"), QStringLiteral("Video"));
    resumeQuery.addQueryItem(QStringLiteral("enableUserData"), QStringLiteral("true"));
    resumeQuery.addQueryItem(QStringLiteral("enableImages"), QStringLiteral("true"));
    resumeQuery.addQueryItem(QStringLiteral("enableImageTypes"),
                             QStringLiteral("Primary,Backdrop,Logo"));
    resumeQuery.addQueryItem(QStringLiteral("fields"), fieldsForItems());
    m_api->get(QStringLiteral("/UserItems/Resume"), resumeQuery,
               [this, generation](const ApiClient::Response &response) {
                   if (generation != m_generation) {
                       return;
                   }
                   if (response.ok()) {
                       const QVector<MediaItem> items = parseItems(
                           response.json.object().value(QStringLiteral("Items")).toArray());
                       m_continueWatching.setItems(items);
                       rebuildHeroItems();
                   } else {
                       m_continueWatching.clear();
                   }
                   m_continueWatching.setLoading(false);
                   endRequest();
               });

    fetchFavorites(generation, userId, true);

    QUrlQuery nextUpQuery;
    nextUpQuery.addQueryItem(QStringLiteral("userId"), userId);
    nextUpQuery.addQueryItem(QStringLiteral("limit"), QStringLiteral("12"));
    nextUpQuery.addQueryItem(QStringLiteral("enableUserData"), QStringLiteral("true"));
    nextUpQuery.addQueryItem(QStringLiteral("enableImages"), QStringLiteral("true"));
    nextUpQuery.addQueryItem(QStringLiteral("enableImageTypes"),
                             QStringLiteral("Primary,Backdrop,Logo"));
    nextUpQuery.addQueryItem(QStringLiteral("fields"), fieldsForItems());
    m_api->get(QStringLiteral("/Shows/NextUp"), nextUpQuery,
               [this, generation](const ApiClient::Response &response) {
                   if (generation != m_generation) {
                       return;
                   }
                   if (response.ok()) {
                       m_nextUp.setItems(parseItems(
                           response.json.object().value(QStringLiteral("Items")).toArray()));
                   } else {
                       m_nextUp.clear();
                   }
                   m_nextUp.setLoading(false);
                   endRequest();
               });
}

void HomeController::clear()
{
    ++m_generation;
    m_userId.clear();
    m_pendingRequests = 0;
    m_latestPending = 0;
    setLoading(false);
    setError(QString());
    m_heroItems.clear();
    setHeroMap({});
    m_continueWatching.clear();
    m_nextUp.clear();
    m_favorites.clear();
    m_latestRows.clear();
    m_continueWatching.setLoading(false);
    m_nextUp.setLoading(false);
    m_favorites.setLoading(false);
    m_libraries.clear();
    m_allLibraries.clear();
    m_libraryIcons.clear();
    emit librariesChanged();
    emit allLibrariesChanged();
    emit libraryIconsChanged();
}

void HomeController::refresh()
{
    if (!m_userId.isEmpty()) {
        loadInternal(m_userId, false);
    }
}

void HomeController::refreshQuietly()
{
    if (!m_userId.isEmpty()) {
        loadInternal(m_userId, true);
    }
}

int HomeController::revision() const
{
    return m_revision;
}

qint64 HomeController::loadedAtMs() const
{
    return m_loadedAtMs;
}

void HomeController::refreshFavorites()
{
    if (m_userId.isEmpty()) {
        return;
    }
    const int generation = m_generation;
    m_favorites.setLoading(true);
    fetchFavorites(generation, m_userId, false);
}

void HomeController::fetchFavorites(int generation, const QString &userId, bool partOfLoad)
{
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("userId"), userId);
    query.addQueryItem(QStringLiteral("recursive"), QStringLiteral("true"));
    query.addQueryItem(QStringLiteral("filters"), QStringLiteral("IsFavorite"));
    query.addQueryItem(QStringLiteral("includeItemTypes"),
                       QStringLiteral("Movie,Series,Episode,Video,MusicVideo"));
    query.addQueryItem(QStringLiteral("sortBy"), QStringLiteral("SortName"));
    query.addQueryItem(QStringLiteral("sortOrder"), QStringLiteral("Ascending"));
    query.addQueryItem(QStringLiteral("limit"), QStringLiteral("24"));
    query.addQueryItem(QStringLiteral("enableUserData"), QStringLiteral("true"));
    query.addQueryItem(QStringLiteral("enableImages"), QStringLiteral("true"));
    query.addQueryItem(QStringLiteral("enableImageTypes"), QStringLiteral("Primary,Backdrop"));
    query.addQueryItem(QStringLiteral("fields"), fieldsForItems());

    m_api->get(QStringLiteral("/Items"), query,
               [this, generation, partOfLoad](const ApiClient::Response &response) {
                   if (generation != m_generation) {
                       if (partOfLoad) {
                           endRequest();
                       }
                       return;
                   }
                   if (response.ok()) {
                       m_favorites.setItems(parseItems(
                           response.json.object().value(QStringLiteral("Items")).toArray()));
                   } else {
                       m_favorites.clear();
                   }
                   m_favorites.setLoading(false);
                   if (partOfLoad) {
                       endRequest();
                   }
               });
}

void HomeController::fetchLatest(int generation, const QString &libraryId,
                                 const QString &libraryName)
{
    Q_UNUSED(libraryName);

    QPointer<MediaItemModel> model = m_latestRows.modelAt(
        m_latestRows.indexOfLibrary(libraryId));
    if (!model) {
        return;
    }

    QUrlQuery query;
    query.addQueryItem(QStringLiteral("userId"), m_userId);
    query.addQueryItem(QStringLiteral("parentId"), libraryId);
    query.addQueryItem(QStringLiteral("limit"), QStringLiteral("12"));
    query.addQueryItem(QStringLiteral("groupItems"), QStringLiteral("true"));
    query.addQueryItem(QStringLiteral("enableUserData"), QStringLiteral("true"));
    query.addQueryItem(QStringLiteral("enableImages"), QStringLiteral("true"));
    query.addQueryItem(QStringLiteral("enableImageTypes"), QStringLiteral("Primary,Backdrop,Logo"));
    query.addQueryItem(QStringLiteral("includeItemTypes"),
                       QStringLiteral("Movie,Series,Episode,Video,MusicVideo"));
    query.addQueryItem(QStringLiteral("fields"), fieldsForItems());

    m_api->get(QStringLiteral("/Items/Latest"), query,
               [this, generation, model](const ApiClient::Response &response) {
                   if (generation != m_generation) {
                       return;
                   }
                   if (!model) {
                       endRequest();
                       return;
                   }

                   QVector<MediaItem> items;
                   if (response.ok() && response.json.isArray()) {
                       QSet<QString> seen;
                       const QJsonArray array = response.json.array();
                       for (const QJsonValue &value : array) {
                           const MediaItem item = MediaItem::fromJson(value.toObject());
                           if (item.id.isEmpty()) {
                               continue;
                           }
                           if (item.type == QStringLiteral("Audio")
                               || item.type == QStringLiteral("MusicAlbum")
                               || item.type == QStringLiteral("Book")
                               || item.type == QStringLiteral("AudioBook")) {
                               continue;
                           }
                           const QString key = item.isEpisode() && !item.seriesId.isEmpty()
                               ? item.seriesId
                               : item.id;
                           if (seen.contains(key)) {
                               continue;
                           }
                           seen.insert(key);
                           items.append(item);
                           if (items.size() >= 16) {
                               break;
                           }
                       }
                   }
                   model->setItems(items);
                   model->setLoading(false);
                   if (m_latestPending > 0) {
                       --m_latestPending;
                   }
                   rebuildHeroItems();
                   endRequest();
               });
}

QString HomeController::iconForLibrary(const QString &collectionType, const QString &name)
{
    if (name.contains(QStringLiteral("anime"), Qt::CaseInsensitive)) {
        return QStringLiteral("sparkle");
    }
    if (collectionType == QStringLiteral("movies")
        || collectionType == QStringLiteral("homevideos")
        || collectionType == QStringLiteral("musicvideos")) {
        return QStringLiteral("film-slate");
    }
    if (collectionType == QStringLiteral("tvshows")
        || collectionType == QStringLiteral("livetv")
        || name.contains(QStringLiteral("series"), Qt::CaseInsensitive)
        || name.contains(QStringLiteral("shows"), Qt::CaseInsensitive)) {
        return QStringLiteral("television-simple");
    }
    if (collectionType == QStringLiteral("boxsets")) {
        return QStringLiteral("stack");
    }
    if (collectionType == QStringLiteral("playlists")) {
        return QStringLiteral("queue");
    }
    if (collectionType == QStringLiteral("music")) {
        return QStringLiteral("music");
    }
    if (collectionType == QStringLiteral("books")) {
        return QStringLiteral("book");
    }
    if (collectionType == QStringLiteral("photos")) {
        return QStringLiteral("image");
    }
    return QStringLiteral("squares-four");
}

void HomeController::updateLibraryMeta(const QString &libraryId, const QString &key,
                                       const QVariant &value)
{
    for (int i = 0; i < m_allLibraries.size(); ++i) {
        QVariantMap library = m_allLibraries.at(i).toMap();
        if (library.value(QStringLiteral("id")).toString() != libraryId) {
            continue;
        }
        if (library.value(key) == value) {
            return;
        }
        library.insert(key, value);
        m_allLibraries[i] = library;
        if (key == QStringLiteral("iconKind")) {
            emit libraryIconsChanged();
        }
        applyLibraryPreferences();
        return;
    }
}

void HomeController::applyLibraryPreferences()
{
    if (m_allLibraries.isEmpty()) {
        if (!m_libraries.isEmpty()) {
            m_libraries.clear();
            emit librariesChanged();
        }
        return;
    }

    bool changed = false;
    bool iconsChanged = false;
    bool orderChanged = false;
    for (int i = 0; i < m_allLibraries.size(); ++i) {
        QVariantMap library = m_allLibraries.at(i).toMap();
        const QString id = library.value(QStringLiteral("id")).toString();
        const QString customIcon = m_config->libraryIcon(id);
        const QString defaultIcon = m_libraryIcons.value(
            id, library.value(QStringLiteral("defaultIconKind")).toString());
        const QString effectiveIcon = customIcon.isEmpty() ? defaultIcon : customIcon;
        if (library.value(QStringLiteral("iconKind")).toString() != effectiveIcon) {
            library.insert(QStringLiteral("iconKind"), effectiveIcon);
            m_allLibraries[i] = library;
            changed = true;
            iconsChanged = true;
        }
    }
    const QStringList order = m_config->libraryOrderIds();
    if (!order.isEmpty()) {
        QVariantList ordered;
        QSet<QString> used;
        for (const QString &id : order) {
            for (const QVariant &value : std::as_const(m_allLibraries)) {
                const QVariantMap library = value.toMap();
                if (library.value(QStringLiteral("id")).toString() == id
                    && !used.contains(id)) {
                    ordered.append(library);
                    used.insert(id);
                    break;
                }
            }
        }
        for (const QVariant &value : std::as_const(m_allLibraries)) {
            const QString id = value.toMap().value(QStringLiteral("id")).toString();
            if (!used.contains(id)) {
                ordered.append(value);
                used.insert(id);
            }
        }
        if (ordered != m_allLibraries) {
            m_allLibraries = ordered;
            changed = true;
            orderChanged = true;
        }
    }

    const QStringList hidden = m_config->hiddenLibraryIds();
    QVariantList visible;
    for (const QVariant &value : std::as_const(m_allLibraries)) {
        const QVariantMap library = value.toMap();
        const QString id = library.value(QStringLiteral("id")).toString();
        if (hidden.contains(id)) {
            continue;
        }
        if (library.value(QStringLiteral("itemCount"), -1).toInt() == 0) {
            continue;
        }
        visible.append(library);
    }
    if (visible != m_libraries) {
        m_libraries = visible;
        changed = true;
    }
    if (orderChanged) {
        emit allLibrariesChanged();
    }
    if (iconsChanged) {
        emit libraryIconsChanged();
    }
    if (changed) {
        emit librariesChanged();
    }
}

void HomeController::setLibraryHidden(const QString &libraryId, bool hidden)
{
    if (libraryId.isEmpty()) {
        return;
    }
    QStringList ids = m_config->hiddenLibraryIds();
    const bool currentlyHidden = ids.contains(libraryId);
    if (hidden == currentlyHidden) {
        return;
    }
    if (hidden) {
        ids.append(libraryId);
    } else {
        ids.removeAll(libraryId);
    }
    m_config->setHiddenLibraryIds(ids);
    QString error;
    if (!m_config->save(&error)) {
        setError(error);
    }
}

void HomeController::moveLibrary(const QString &libraryId, int delta)
{
    if (libraryId.isEmpty() || delta == 0) {
        return;
    }
    QStringList ids;
    for (const QVariant &value : std::as_const(m_allLibraries)) {
        ids.append(value.toMap().value(QStringLiteral("id")).toString());
    }
    const int index = ids.indexOf(libraryId);
    const int target = index + delta;
    if (index < 0 || target < 0 || target >= ids.size()) {
        return;
    }
    ids.move(index, target);
    m_config->setLibraryOrderIds(ids);
    QString error;
    if (!m_config->save(&error)) {
        setError(error);
    }
}

void HomeController::setLibraryIcon(const QString &libraryId, const QString &iconName)
{
    if (libraryId.isEmpty()) {
        return;
    }
    m_config->setLibraryIcon(libraryId, iconName);
    QString error;
    if (!m_config->save(&error)) {
        setError(error);
    }
}

void HomeController::resolveLibraryMeta(int generation, const QString &libraryId,
                                        const QString &collectionType)
{
    if (libraryId.isEmpty()) {
        return;
    }

    QString includeTypes;
    if (collectionType == QStringLiteral("boxsets")) {
        includeTypes = QStringLiteral("BoxSet");
    } else if (collectionType == QStringLiteral("playlists")) {
        includeTypes = QStringLiteral("Playlist");
    } else if (collectionType == QStringLiteral("music")) {
        includeTypes = QStringLiteral("Audio,MusicAlbum,MusicVideo");
    } else if (collectionType == QStringLiteral("books")) {
        includeTypes = QStringLiteral("Book,AudioBook");
    } else if (collectionType == QStringLiteral("photos")) {
        includeTypes = QStringLiteral("Photo");
    } else {
        includeTypes = QStringLiteral("Movie,Series,Episode,Video,MusicVideo,BoxSet");
    }

    const bool resolveIcon = collectionType.isEmpty();
    struct Counts
    {
        int total = -1;
        int movies = 0;
        int series = 0;
        int remaining = 3;
    };
    auto counts = QSharedPointer<Counts>::create();
    counts->remaining = resolveIcon ? 3 : 1;

    const auto finish = [this, generation, libraryId, collectionType, counts, resolveIcon] {
        if (--counts->remaining > 0) {
            return;
        }
        if (generation != m_generation) {
            return;
        }
        if (counts->total >= 0) {
            updateLibraryMeta(libraryId, QStringLiteral("itemCount"), counts->total);
        }
        if (resolveIcon) {
            QString name;
            for (const QVariant &value : std::as_const(m_allLibraries)) {
                const QVariantMap library = value.toMap();
                if (library.value(QStringLiteral("id")).toString() == libraryId) {
                    name = library.value(QStringLiteral("name")).toString();
                    break;
                }
            }
            QString icon = iconForLibrary(collectionType, name);
            if (icon == QStringLiteral("squares-four")) {
                if (counts->movies > counts->series) {
                    icon = QStringLiteral("film-slate");
                } else if (counts->series > 0) {
                    icon = QStringLiteral("television-simple");
                }
            }
            m_libraryIcons.insert(libraryId, icon);
            updateLibraryMeta(libraryId, QStringLiteral("defaultIconKind"), icon);
            const QString custom = m_config->libraryIcon(libraryId);
            updateLibraryMeta(libraryId, QStringLiteral("iconKind"),
                              custom.isEmpty() ? icon : custom);
        }
    };

    const auto request = [this, generation, libraryId, counts, finish](
                             const QString &includeItemTypes, int kind) {
        QUrlQuery query;
        query.addQueryItem(QStringLiteral("userId"), m_userId);
        query.addQueryItem(QStringLiteral("parentId"), libraryId);
        query.addQueryItem(QStringLiteral("recursive"), QStringLiteral("true"));
        query.addQueryItem(QStringLiteral("includeItemTypes"), includeItemTypes);
        query.addQueryItem(QStringLiteral("limit"), QStringLiteral("0"));
        query.addQueryItem(QStringLiteral("enableImages"), QStringLiteral("false"));
        query.addQueryItem(QStringLiteral("enableTotalRecordCount"), QStringLiteral("true"));
        m_api->get(QStringLiteral("/Items"), query,
                   [this, generation, counts, kind, finish](const ApiClient::Response &response) {
                       if (generation != m_generation) {
                           counts->remaining = 0;
                           return;
                       }
                       const int total = response.ok()
                           ? response.json.object()
                                 .value(QStringLiteral("TotalRecordCount"))
                                 .toInt()
                           : 0;
                       if (kind == 0) {
                           counts->total = total;
                       } else if (kind == 1) {
                           counts->movies = total;
                       } else {
                           counts->series = total;
                       }
                       finish();
                   });
    };

    request(includeTypes, 0);
    if (resolveIcon) {
        request(QStringLiteral("Movie"), 1);
        request(QStringLiteral("Series"), 2);
    }
}

void HomeController::beginRequest()
{
    ++m_pendingRequests;
    if (m_pendingRequests == 1) {
        setLoading(true);
    }
}

void HomeController::endRequest()
{
    if (m_pendingRequests <= 0) {
        return;
    }
    --m_pendingRequests;
    if (m_pendingRequests == 0) {
        setLoading(false);
        m_loadedAtMs = QDateTime::currentMSecsSinceEpoch();
        ++m_revision;
        emit revisionChanged();
        emit loaded();
    }
}

void HomeController::setLoading(bool loading)
{
    if (m_loading == loading) {
        return;
    }
    m_loading = loading;
    emit loadingChanged();
}

void HomeController::setError(const QString &errorMessage)
{
    if (m_errorMessage == errorMessage) {
        return;
    }
    m_errorMessage = errorMessage;
    emit errorMessageChanged();
}

void HomeController::setHeroMap(const QVariantMap &hero)
{
    if (m_hero == hero) {
        return;
    }
    m_hero = hero;
    emit heroChanged();
}

void HomeController::rebuildHeroItems()
{
    QVariantList heroes;
    QSet<QString> seen;
    const auto add = [&heroes, &seen](const MediaItem &item) {
        if (heroes.size() >= 5 || item.id.isEmpty()) {
            return;
        }
        const QString key = item.isEpisode() && !item.seriesId.isEmpty()
            ? item.seriesId
            : item.id;
        if (seen.contains(key)) {
            return;
        }
        seen.insert(key);
        heroes.append(heroFromItem(item));
    };

    for (const MediaItem &item : m_continueWatching.items()) {
        add(item);
    }
    for (int i = 0; i < m_latestRows.rowCount(); ++i) {
        const MediaItemModel *model = m_latestRows.modelAt(i);
        if (!model) {
            continue;
        }
        for (const MediaItem &item : model->items()) {
            add(item);
        }
    }
    for (const MediaItem &item : m_nextUp.items()) {
        add(item);
    }

    if (m_heroItems == heroes) {
        return;
    }
    m_heroItems = heroes;
    m_hero = heroes.isEmpty() ? QVariantMap() : heroes.first().toMap();
    emit heroChanged();
}

QVector<MediaItem> HomeController::parseItems(const QJsonArray &array)
{
    QVector<MediaItem> items;
    items.reserve(array.size());
    for (const QJsonValue &value : array) {
        const MediaItem item = MediaItem::fromJson(value.toObject());
        if (!item.id.isEmpty()) {
            items.append(item);
        }
    }
    return items;
}

QVariantMap HomeController::heroFromItem(const MediaItem &item)
{
    QVariantMap hero;
    hero.insert(QStringLiteral("itemId"), item.id);
    hero.insert(QStringLiteral("title"),
                item.isEpisode() && !item.seriesName.isEmpty() ? item.seriesName : item.name);
    QString eyebrow;
    const bool resume = item.positionTicks > 0 && item.playedPercentage < 100.0;
    if (resume) {
        eyebrow = QStringLiteral("Continue watching");
        const QString label = item.seasonEpisodeLabel();
        if (!label.isEmpty()) {
            eyebrow += QStringLiteral(" · ") + label;
        } else {
            const QString remaining = item.remainingLabel();
            if (!remaining.isEmpty()) {
                eyebrow += QStringLiteral(" · ") + remaining;
            }
        }
    } else if (item.isEpisode()) {
        const QString label = item.seasonEpisodeLabel();
        eyebrow = label.isEmpty() ? item.name : label + QStringLiteral(" · ") + item.name;
    }
    hero.insert(QStringLiteral("episodeTitle"), eyebrow);
    hero.insert(QStringLiteral("eyebrow"), eyebrow);
    hero.insert(QStringLiteral("remaining"), item.remainingLabel());
    hero.insert(QStringLiteral("meta"), item.metaLine());
    hero.insert(QStringLiteral("overview"), item.overview);
    hero.insert(QStringLiteral("primaryItemId"), item.primaryItemId);
    hero.insert(QStringLiteral("primaryTag"), item.primaryTag);
    hero.insert(QStringLiteral("backdropItemId"), item.backdropItemId);
    hero.insert(QStringLiteral("backdropTag"), item.backdropTag);
    hero.insert(QStringLiteral("backdropIsPrimary"), item.backdropIsPrimary);
    hero.insert(QStringLiteral("logoItemId"), item.logoItemId);
    hero.insert(QStringLiteral("logoTag"), item.logoTag);
    hero.insert(QStringLiteral("resume"), resume);
    hero.insert(QStringLiteral("progress"), item.playedPercentage / 100.0);
    hero.insert(QStringLiteral("year"), item.yearLabel());
    hero.insert(QStringLiteral("runtime"), item.runtimeLabel());
    hero.insert(QStringLiteral("rating"), item.ratingLabel());
    return hero;
}

QString HomeController::fieldsForItems()
{
    return QStringLiteral(
        "Overview,ProductionYear,PremiereDate,RunTimeTicks,OfficialRating,CommunityRating,"
        "ImageTags,BackdropImageTags,ParentBackdropImageTags,ParentBackdropItemId,"
        "ParentLogoImageTag,ParentLogoItemId,ParentPrimaryImageItemId,ParentPrimaryImageTag,"
        "ParentThumbImageTag,ParentThumbItemId,SeriesPrimaryImageTag,SeriesId,SeriesName,"
        "IndexNumber,ParentIndexNumber,SeasonName,UserData,Type,CollectionType,MediaType");
}
