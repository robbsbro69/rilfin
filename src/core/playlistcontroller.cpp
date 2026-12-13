#include "playlistcontroller.h"

#include "apiclient.h"
#include "configstore.h"

#include <QDateTime>
#include <QJsonArray>
#include <QJsonObject>
#include <QUrlQuery>

PlaylistController::PlaylistController(ConfigStore *config, ApiClient *api, QObject *parent)
    : QObject(parent)
    , m_config(config)
    , m_api(api)
{
    Q_ASSERT(m_config);
    Q_ASSERT(m_api);

    connect(&m_entries, &MediaItemModel::countChanged, this, &PlaylistController::entriesChanged);
}

MediaItemModel *PlaylistController::playlists()
{
    return &m_playlists;
}

MediaItemModel *PlaylistController::entries()
{
    return &m_entries;
}

QVariantList PlaylistController::playlistOptions() const
{
    return m_playlistOptions;
}

QString PlaylistController::playlistId() const
{
    return m_playlistId;
}

QString PlaylistController::playlistName() const
{
    return m_playlistName;
}

bool PlaylistController::isLoading() const
{
    return m_loading;
}

bool PlaylistController::isEntriesLoading() const
{
    return m_entriesLoading;
}

QString PlaylistController::errorMessage() const
{
    return m_errorMessage;
}

bool PlaylistController::hasPlaylists() const
{
    return m_playlists.count() > 0;
}

bool PlaylistController::isEmpty() const
{
    return m_entries.count() == 0;
}

int PlaylistController::revision() const
{
    return m_revision;
}

qint64 PlaylistController::loadedAtMs() const
{
    return m_loadedAtMs;
}

void PlaylistController::loadForUser(const QString &userId)
{
    m_userId = userId;
    refresh();
}

void PlaylistController::refresh()
{
    if (m_userId.isEmpty()) {
        return;
    }

    const int generation = ++m_listGeneration;
    setLoading(true);
    setError(QString());

    QUrlQuery query;
    query.addQueryItem(QStringLiteral("userId"), m_userId);
    query.addQueryItem(QStringLiteral("recursive"), QStringLiteral("true"));
    query.addQueryItem(QStringLiteral("includeItemTypes"), QStringLiteral("Playlist"));
    query.addQueryItem(QStringLiteral("sortBy"), QStringLiteral("SortName"));
    query.addQueryItem(QStringLiteral("sortOrder"), QStringLiteral("Ascending"));
    query.addQueryItem(QStringLiteral("enableUserData"), QStringLiteral("true"));
    query.addQueryItem(QStringLiteral("enableImages"), QStringLiteral("true"));
    query.addQueryItem(QStringLiteral("enableImageTypes"), QStringLiteral("Primary"));
    query.addQueryItem(QStringLiteral("imageTypeLimit"), QStringLiteral("1"));
    query.addQueryItem(QStringLiteral("fields"), listFields());

    m_api->get(QStringLiteral("/Items"), query,
               [this, generation](const ApiClient::Response &response) {
                   if (generation != m_listGeneration) {
                       return;
                   }
                   setLoading(false);
                   if (!response.ok()) {
                       setError(apiError(response, QStringLiteral("Couldn't load playlists.")));
                       emit playlistsLoaded();
                       return;
                   }
                   m_playlists.setItems(parseItems(
                       response.json.object().value(QStringLiteral("Items")).toArray()));
                   updateOptions();
                   bumpRevision();
                   emit playlistsChanged();
                   emit playlistsLoaded();
               });
}

void PlaylistController::loadPlaylist(const QString &playlistId, const QString &playlistName)
{
    if (playlistId.isEmpty()) {
        return;
    }
    m_playlistId = playlistId;
    m_playlistName = playlistName;
    emit playlistChanged();
    reloadEntries();
}

void PlaylistController::reloadEntries()
{
    if (m_playlistId.isEmpty() || m_userId.isEmpty()) {
        return;
    }

    const int generation = ++m_entryGeneration;
    setEntriesLoading(true);
    setError(QString());

    QUrlQuery query;
    query.addQueryItem(QStringLiteral("userId"), m_userId);
    query.addQueryItem(QStringLiteral("enableUserData"), QStringLiteral("true"));
    query.addQueryItem(QStringLiteral("enableImages"), QStringLiteral("true"));
    query.addQueryItem(QStringLiteral("enableImageTypes"), QStringLiteral("Primary,Backdrop"));
    query.addQueryItem(QStringLiteral("imageTypeLimit"), QStringLiteral("1"));
    query.addQueryItem(QStringLiteral("fields"), entryFields());

    m_api->get(QStringLiteral("/Playlists/") + m_playlistId + QStringLiteral("/Items"), query,
               [this, generation](const ApiClient::Response &response) {
                   if (generation != m_entryGeneration) {
                       return;
                   }
                   setEntriesLoading(false);
                   if (!response.ok()) {
                       setError(apiError(response, QStringLiteral("Couldn't load this playlist.")));
                       emit entriesLoaded();
                       return;
                   }
                   m_entries.setItems(parseItems(
                       response.json.object().value(QStringLiteral("Items")).toArray()));
                   bumpRevision();
                   emit entriesLoaded();
               });
}

void PlaylistController::createPlaylist(const QString &name)
{
    const QString trimmed = name.trimmed();
    if (trimmed.isEmpty()) {
        emit operationFinished(false, QStringLiteral("Enter a playlist name."));
        return;
    }

    QJsonObject body;
    body.insert(QStringLiteral("Name"), trimmed);
    body.insert(QStringLiteral("UserId"), m_userId);
    body.insert(QStringLiteral("MediaType"), QStringLiteral("Video"));

    m_api->post(QStringLiteral("/Playlists"), body,
                [this](const ApiClient::Response &response) {
                    if (!response.ok()) {
                        finishMutation(false,
                                       apiError(response,
                                                QStringLiteral("Couldn't create the playlist.")),
                                       false);
                        return;
                    }
                    const QString id = response.json.object().value(QStringLiteral("Id")).toString();
                    refresh();
                    emit created(id);
                    finishMutation(true, QString(), false);
                });
}

void PlaylistController::createPlaylistWithItem(const QString &name, const QString &itemId)
{
    const QString trimmed = name.trimmed();
    if (trimmed.isEmpty()) {
        emit operationFinished(false, QStringLiteral("Enter a playlist name."));
        return;
    }
    if (itemId.isEmpty()) {
        emit operationFinished(false, QStringLiteral("This item can't be added."));
        return;
    }

    QJsonObject body;
    body.insert(QStringLiteral("Name"), trimmed);
    QJsonArray ids;
    ids.append(itemId);
    body.insert(QStringLiteral("Ids"), ids);
    body.insert(QStringLiteral("UserId"), m_userId);
    body.insert(QStringLiteral("MediaType"), QStringLiteral("Video"));

    m_api->post(QStringLiteral("/Playlists"), body,
                [this](const ApiClient::Response &response) {
                    if (!response.ok()) {
                        finishMutation(false,
                                       apiError(response,
                                                QStringLiteral("Couldn't create the playlist.")),
                                       false);
                        return;
                    }
                    const QString id = response.json.object().value(QStringLiteral("Id")).toString();
                    refresh();
                    emit created(id);
                    finishMutation(true, QString(), false);
                });
}

void PlaylistController::deletePlaylist(const QString &playlistId)
{
    if (playlistId.isEmpty()) {
        return;
    }

    m_api->del(QStringLiteral("/Items/") + playlistId,
               [this, playlistId](const ApiClient::Response &response) {
                   if (!response.ok()) {
                       finishMutation(false,
                                      apiError(response,
                                               QStringLiteral("Couldn't delete the playlist.")),
                                      false);
                       return;
                   }
                   if (playlistId == m_playlistId) {
                       m_playlistId.clear();
                       m_playlistName.clear();
                       m_entries.clear();
                       emit playlistChanged();
                   }
                   refresh();
                   finishMutation(true, QString(), false);
               });
}

void PlaylistController::addItemToPlaylist(const QString &playlistId, const QString &itemId)
{
    if (playlistId.isEmpty() || itemId.isEmpty()) {
        emit operationFinished(false, QStringLiteral("This item can't be added."));
        return;
    }

    QUrlQuery query;
    query.addQueryItem(QStringLiteral("ids"), itemId);
    query.addQueryItem(QStringLiteral("userId"), m_userId);

    m_api->post(QStringLiteral("/Playlists/") + playlistId + QStringLiteral("/Items"), query,
                [this, playlistId](const ApiClient::Response &response) {
                    if (!response.ok()) {
                        finishMutation(false,
                                       apiError(response,
                                                QStringLiteral("Couldn't add the item.")), false);
                        return;
                    }
                    refresh();
                    finishMutation(true, QString(), playlistId == m_playlistId);
                });
}

void PlaylistController::removeEntry(int row)
{
    if (row < 0 || row >= m_entries.items().size()) {
        return;
    }
    const QString entryId = m_entries.items().at(row).playlistItemId;
    if (entryId.isEmpty() || m_playlistId.isEmpty()) {
        emit operationFinished(false, QStringLiteral("This item can't be removed."));
        return;
    }

    QUrlQuery query;
    query.addQueryItem(QStringLiteral("entryIds"), entryId);

    m_api->del(QStringLiteral("/Playlists/") + m_playlistId + QStringLiteral("/Items"), query,
               [this](const ApiClient::Response &response) {
                   if (!response.ok()) {
                       finishMutation(false,
                                      apiError(response,
                                               QStringLiteral("Couldn't remove the item.")),
                                      false);
                       return;
                   }
                   refresh();
                   finishMutation(true, QString(), true);
               });
}

void PlaylistController::moveEntry(int fromRow, int toRow)
{
    const QVector<MediaItem> &items = m_entries.items();
    if (fromRow < 0 || fromRow >= items.size() || toRow < 0 || toRow >= items.size()
        || fromRow == toRow || m_playlistId.isEmpty()) {
        return;
    }
    const QString entryId = items.at(fromRow).playlistItemId;
    if (entryId.isEmpty()) {
        emit operationFinished(false, QStringLiteral("This item can't be moved."));
        return;
    }

    m_api->post(QStringLiteral("/Playlists/") + m_playlistId + QStringLiteral("/Items/")
                    + entryId + QStringLiteral("/Move/") + QString::number(toRow),
                [this](const ApiClient::Response &response) {
                    if (!response.ok()) {
                        finishMutation(false,
                                       apiError(response,
                                                QStringLiteral("Couldn't move the item.")),
                                       false);
                        return;
                    }
                    finishMutation(true, QString(), true);
                });
}

void PlaylistController::moveEntryUp(int row)
{
    moveEntry(row, row - 1);
}

void PlaylistController::moveEntryDown(int row)
{
    moveEntry(row, row + 1);
}

QString PlaylistController::playlistIdAt(int row) const
{
    if (row < 0 || row >= m_playlists.items().size()) {
        return QString();
    }
    return m_playlists.items().at(row).id;
}

QString PlaylistController::playlistNameAt(int row) const
{
    if (row < 0 || row >= m_playlists.items().size()) {
        return QString();
    }
    return m_playlists.items().at(row).name;
}

QString PlaylistController::entryPlaylistItemIdAt(int row) const
{
    if (row < 0 || row >= m_entries.items().size()) {
        return QString();
    }
    return m_entries.items().at(row).playlistItemId;
}

QStringList PlaylistController::entryItemIds() const
{
    QStringList ids;
    for (const MediaItem &item : m_entries.items()) {
        if (!item.id.isEmpty()) {
            ids.append(item.id);
        }
    }
    return ids;
}

void PlaylistController::clear()
{
    ++m_listGeneration;
    ++m_entryGeneration;
    m_userId.clear();
    m_playlistId.clear();
    m_playlistName.clear();
    m_playlistOptions.clear();
    m_playlists.clear();
    m_entries.clear();
    setLoading(false);
    setEntriesLoading(false);
    setError(QString());
    emit playlistsChanged();
    emit playlistChanged();
}

void PlaylistController::setLoading(bool loading)
{
    if (m_loading == loading) {
        return;
    }
    m_loading = loading;
    emit loadingChanged();
}

void PlaylistController::setEntriesLoading(bool loading)
{
    if (m_entriesLoading == loading) {
        return;
    }
    m_entriesLoading = loading;
    emit entriesLoadingChanged();
}

void PlaylistController::setError(const QString &error)
{
    if (m_errorMessage == error) {
        return;
    }
    m_errorMessage = error;
    emit errorMessageChanged();
}

void PlaylistController::updateOptions()
{
    QVariantList options;
    for (const MediaItem &item : m_playlists.items()) {
        QVariantMap option;
        option.insert(QStringLiteral("id"), item.id);
        option.insert(QStringLiteral("name"), item.name);
        option.insert(QStringLiteral("count"), item.childCount);
        options.append(option);
    }
    m_playlistOptions = options;
    emit playlistsChanged();
}

void PlaylistController::bumpRevision()
{
    m_loadedAtMs = QDateTime::currentMSecsSinceEpoch();
    ++m_revision;
    emit revisionChanged();
}

void PlaylistController::finishMutation(bool ok,
                                        const QString &message,
                                        bool refreshEntries)
{
    if (!ok) {
        setError(message);
    } else {
        setError(QString());
    }
    if (refreshEntries && ok) {
        reloadEntries();
    }
    emit operationFinished(ok, message);
}

QString PlaylistController::apiError(const ApiClient::Response &response,
                                     const QString &fallback)
{
    switch (response.error) {
    case ApiClient::Error::Network:
    case ApiClient::Error::Timeout:
        return QStringLiteral("Can't reach the Jellyfin server.");
    case ApiClient::Error::Unauthorized:
        return QStringLiteral("Your session expired. Sign in again.");
    case ApiClient::Error::NotFound:
        return QStringLiteral("This playlist is no longer available.");
    case ApiClient::Error::InvalidResponse:
        return QStringLiteral("The server sent an unexpected response.");
    case ApiClient::Error::Server:
    case ApiClient::Error::None:
        break;
    }
    return response.message.isEmpty() ? fallback : response.message;
}

QVector<MediaItem> PlaylistController::parseItems(const QJsonArray &array)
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

QString PlaylistController::listFields()
{
    return QStringLiteral(
        "ChildCount,Overview,ImageTags,PrimaryImageAspectRatio,Type,CollectionType,UserData");
}

QString PlaylistController::entryFields()
{
    return QStringLiteral(
        "Overview,ProductionYear,PremiereDate,RunTimeTicks,OfficialRating,CommunityRating,"
        "ImageTags,BackdropImageTags,ParentBackdropImageTags,ParentBackdropItemId,"
        "ParentLogoImageTag,ParentLogoItemId,ParentPrimaryImageItemId,ParentPrimaryImageTag,"
        "ParentThumbImageTag,ParentThumbItemId,SeriesPrimaryImageTag,SeriesId,SeriesName,"
        "SeasonName,IndexNumber,ParentIndexNumber,UserData,Type,CollectionType,Genres");
}
