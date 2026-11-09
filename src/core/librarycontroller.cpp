#include "librarycontroller.h"

#include "apiclient.h"
#include "configstore.h"

#include <QJsonArray>
#include <QJsonObject>
#include <QUrlQuery>

namespace {

constexpr int pageSize = 100;

} // namespace

LibraryController::LibraryController(ConfigStore *config, ApiClient *api, QObject *parent)
    : QObject(parent)
    , m_config(config)
    , m_api(api)
{
    Q_ASSERT(m_config);
    Q_ASSERT(m_api);

    connect(&m_items, &MediaItemModel::countChanged, this, &LibraryController::updateEmpty);
}

MediaItemModel *LibraryController::items()
{
    return &m_items;
}

QString LibraryController::libraryId() const
{
    return m_libraryId;
}

QString LibraryController::libraryName() const
{
    return m_libraryName;
}

QString LibraryController::collectionType() const
{
    return m_collectionType;
}

QString LibraryController::sort() const
{
    return m_sort;
}

void LibraryController::setSort(const QString &sort)
{
    const QString normalized = sort.isEmpty() ? QStringLiteral("title") : sort;
    const bool defaultDescending = normalized == QStringLiteral("dateAdded")
        || normalized == QStringLiteral("rating");
    const bool descendingChanged = m_sortDescending != defaultDescending;
    if (m_sort == normalized && !descendingChanged) {
        return;
    }
    m_sort = normalized;
    m_sortDescending = defaultDescending;
    emit sortChanged();
    if (descendingChanged) {
        emit sortDescendingChanged();
    }
    if (!m_libraryId.isEmpty()) {
        refresh();
    }
}

bool LibraryController::sortDescending() const
{
    return m_sortDescending;
}

void LibraryController::setSortDescending(bool descending)
{
    if (m_sortDescending == descending) {
        return;
    }
    m_sortDescending = descending;
    emit sortDescendingChanged();
    if (!m_libraryId.isEmpty()) {
        refresh();
    }
}

QString LibraryController::filter() const
{
    return m_filter;
}

void LibraryController::setFilter(const QString &filter)
{
    const QString normalized = filter.isEmpty() ? QStringLiteral("all") : filter;
    if (m_filter == normalized) {
        return;
    }
    m_filter = normalized;
    emit filterChanged();
    if (!m_libraryId.isEmpty()) {
        refresh();
    }
}

bool LibraryController::isLoading() const
{
    return m_loading;
}

bool LibraryController::isLoadingMore() const
{
    return m_loadingMore;
}

QString LibraryController::errorMessage() const
{
    return m_errorMessage;
}

int LibraryController::totalCount() const
{
    return m_totalCount;
}

bool LibraryController::hasMore() const
{
    return m_hasMore;
}

bool LibraryController::isEmpty() const
{
    return m_items.count() == 0;
}

void LibraryController::load(const QString &libraryId,
                              const QString &libraryName,
                              const QString &collectionType)
{
    if (libraryId.isEmpty()) {
        return;
    }

    m_libraryId = libraryId;
    m_libraryName = libraryName;
    m_collectionType = collectionType;
    emit libraryChanged();

    refresh();
}

void LibraryController::refresh()
{
    if (m_libraryId.isEmpty()) {
        return;
    }

    const int generation = ++m_generation;
    m_items.clear();
    setError(QString());
    setTotalCount(0);
    setHasMore(false);
    setLoading(true);
    setLoadingMore(false);
    fetchPage(generation, 0);
}

void LibraryController::loadMore()
{
    if (m_libraryId.isEmpty() || m_loading || m_loadingMore || !m_hasMore) {
        return;
    }

    setLoadingMore(true);
    fetchPage(m_generation, m_items.count());
}

void LibraryController::fetchPage(int generation, int startIndex)
{
    m_requestedStart = startIndex;

    QUrlQuery query;
    query.addQueryItem(QStringLiteral("userId"), m_config->userId());
    query.addQueryItem(QStringLiteral("parentId"), m_libraryId);
    query.addQueryItem(QStringLiteral("recursive"), QStringLiteral("true"));
    query.addQueryItem(QStringLiteral("includeItemTypes"), includeItemTypes());
    query.addQueryItem(QStringLiteral("sortBy"), sortBy());
    query.addQueryItem(QStringLiteral("sortOrder"), sortOrder());
    query.addQueryItem(QStringLiteral("startIndex"), QString::number(startIndex));
    query.addQueryItem(QStringLiteral("limit"), QString::number(pageSize));
    query.addQueryItem(QStringLiteral("enableUserData"), QStringLiteral("true"));
    query.addQueryItem(QStringLiteral("enableImages"), QStringLiteral("true"));
    query.addQueryItem(QStringLiteral("enableImageTypes"), QStringLiteral("Primary,Backdrop"));
    query.addQueryItem(QStringLiteral("imageTypeLimit"), QStringLiteral("1"));
    query.addQueryItem(QStringLiteral("enableTotalRecordCount"), QStringLiteral("true"));
    query.addQueryItem(QStringLiteral("fields"), fieldsForItems());
    if (m_filter == QStringLiteral("watched")) {
        query.addQueryItem(QStringLiteral("isPlayed"), QStringLiteral("true"));
    } else if (m_filter == QStringLiteral("unwatched")) {
        query.addQueryItem(QStringLiteral("isPlayed"), QStringLiteral("false"));
    }

    m_api->get(QStringLiteral("/Items"), query,
               [this, generation, startIndex](const ApiClient::Response &response) {
                   if (generation != m_generation) {
                       return;
                   }

                   setLoading(false);
                   setLoadingMore(false);

                   if (!response.ok()) {
                       setError(response.error == ApiClient::Error::Network
                                    || response.error == ApiClient::Error::Timeout
                                ? QStringLiteral("Can't reach the Jellyfin server.")
                                : QStringLiteral("Couldn't load this library."));
                       updateEmpty();
                       emit hasMoreChanged();
                       emit loaded();
                       return;
                   }

                   const QJsonObject root = response.json.object();
                   const QVector<MediaItem> items = parseItems(
                       root.value(QStringLiteral("Items")).toArray());
                   if (startIndex == 0) {
                       m_items.setItems(items);
                   } else {
                       m_items.appendItems(items);
                   }

                   const int total =
                       root.value(QStringLiteral("TotalRecordCount")).toInt(m_items.count());
                   setTotalCount(total);
                   setHasMore(m_items.count() < total && !items.isEmpty());
                   setError(QString());
                   updateEmpty();
                   emit loaded();
               });
}

void LibraryController::setLoading(bool loading)
{
    if (m_loading == loading) {
        return;
    }
    m_loading = loading;
    emit loadingChanged();
}

void LibraryController::setLoadingMore(bool loadingMore)
{
    if (m_loadingMore == loadingMore) {
        return;
    }
    m_loadingMore = loadingMore;
    emit loadingMoreChanged();
}

void LibraryController::setError(const QString &error)
{
    if (m_errorMessage == error) {
        return;
    }
    m_errorMessage = error;
    emit errorMessageChanged();
}

void LibraryController::setTotalCount(int total)
{
    if (m_totalCount == total) {
        return;
    }
    m_totalCount = total;
    emit totalCountChanged();
}

void LibraryController::setHasMore(bool more)
{
    if (m_hasMore == more) {
        return;
    }
    m_hasMore = more;
    emit hasMoreChanged();
}

void LibraryController::updateEmpty()
{
    emit emptyChanged();
}

QString LibraryController::sortBy() const
{
    if (m_sort == QStringLiteral("dateAdded")) {
        return QStringLiteral("DateCreated");
    }
    if (m_sort == QStringLiteral("year")) {
        return QStringLiteral("ProductionYear");
    }
    if (m_sort == QStringLiteral("rating")) {
        return QStringLiteral("CommunityRating");
    }
    return QStringLiteral("SortName");
}

QString LibraryController::sortOrder() const
{
    return m_sortDescending ? QStringLiteral("Descending") : QStringLiteral("Ascending");
}

QString LibraryController::includeItemTypes() const
{
    if (m_collectionType == QStringLiteral("boxsets")) {
        return QStringLiteral("BoxSet,Series,Movie");
    }
    if (m_collectionType == QStringLiteral("playlists")) {
        return QStringLiteral("Playlist");
    }
    if (m_collectionType == QStringLiteral("tvshows")) {
        return QStringLiteral("Series");
    }
    if (m_collectionType == QStringLiteral("movies")) {
        return QStringLiteral("Movie");
    }
    return QStringLiteral("Movie,Series,Video,MusicVideo");
}

QVector<MediaItem> LibraryController::parseItems(const QJsonArray &array)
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

QString LibraryController::fieldsForItems()
{
    return QStringLiteral(
        "Overview,ProductionYear,PremiereDate,RunTimeTicks,OfficialRating,CommunityRating,"
        "ImageTags,BackdropImageTags,ParentBackdropImageTags,ParentBackdropItemId,"
        "ParentLogoImageTag,ParentLogoItemId,ParentPrimaryImageItemId,ParentPrimaryImageTag,"
        "ParentThumbImageTag,ParentThumbItemId,SeriesPrimaryImageTag,SeriesId,SeriesName,"
        "IndexNumber,ParentIndexNumber,SeasonName,UserData,Type,CollectionType,Genres");
}
