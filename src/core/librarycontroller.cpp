#include "librarycontroller.h"

#include "apiclient.h"
#include "configstore.h"

#include <QDateTime>
#include <QJsonArray>
#include <QJsonObject>
#include <QUrlQuery>

#include <algorithm>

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

int LibraryController::revision() const
{
    return m_revision;
}

qint64 LibraryController::loadedAtMs() const
{
    return m_loadedAtMs;
}

QStringList LibraryController::availableGenres() const
{
    return m_availableGenres;
}

QStringList LibraryController::availableTags() const
{
    return m_availableTags;
}

QStringList LibraryController::availableYears() const
{
    return m_availableYears;
}

QStringList LibraryController::availableOfficialRatings() const
{
    return m_availableOfficialRatings;
}

QStringList LibraryController::selectedGenres() const
{
    return m_selectedGenres;
}

QStringList LibraryController::selectedTags() const
{
    return m_selectedTags;
}

QStringList LibraryController::selectedYears() const
{
    return m_selectedYears;
}

QStringList LibraryController::selectedOfficialRatings() const
{
    return m_selectedOfficialRatings;
}

double LibraryController::minCommunityRating() const
{
    return m_minCommunityRating;
}

int LibraryController::activeFilterCount() const
{
    return m_selectedGenres.size() + m_selectedTags.size() + m_selectedYears.size()
        + m_selectedOfficialRatings.size() + (m_minCommunityRating > 0.0 ? 1 : 0);
}

bool LibraryController::filtersActive() const
{
    return activeFilterCount() > 0;
}

void LibraryController::load(const QString &libraryId,
                              const QString &libraryName,
                              const QString &collectionType)
{
    if (libraryId.isEmpty()) {
        return;
    }

    const bool changedLibrary = m_libraryId != libraryId;
    m_libraryId = libraryId;
    m_libraryName = libraryName;
    m_collectionType = collectionType;
    if (changedLibrary) {
        m_availableGenres.clear();
        m_availableTags.clear();
        m_availableYears.clear();
        m_availableOfficialRatings.clear();
        resetFilters();
        emit filtersChanged();
        fetchFilters(libraryId);
    }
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
    fetchPage(generation, 0, pageSize);
}

void LibraryController::refreshQuietly()
{
    if (m_libraryId.isEmpty() || m_loading) {
        return;
    }

    const int generation = ++m_generation;
    setError(QString());
    setLoading(true);
    setLoadingMore(false);
    const int limit = qMax(pageSize, qMin(m_items.count(), 1000));
    fetchPage(generation, 0, limit);
}

void LibraryController::loadMore()
{
    if (m_libraryId.isEmpty() || m_loading || m_loadingMore || !m_hasMore) {
        return;
    }

    setLoadingMore(true);
    fetchPage(m_generation, m_items.count(), pageSize);
}

void LibraryController::fetchPage(int generation, int startIndex, int limit)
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
    query.addQueryItem(QStringLiteral("limit"), QString::number(limit));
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
    addFilterQuery(query);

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
                   m_loadedAtMs = QDateTime::currentMSecsSinceEpoch();
                   ++m_revision;
                   emit revisionChanged();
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

void LibraryController::refreshFilters()
{
    if (!m_libraryId.isEmpty()) {
        fetchFilters(m_libraryId);
    }
}

void LibraryController::setSelectedGenres(const QStringList &values)
{
    QStringList normalized;
    for (const QString &value : values) {
        const QString trimmed = value.trimmed();
        if (!trimmed.isEmpty()) {
            normalized.append(trimmed);
        }
    }
    if (m_selectedGenres == normalized) {
        return;
    }
    m_selectedGenres = normalized;
    emit filtersChanged();
    if (!m_libraryId.isEmpty()) {
        refresh();
    }
}

void LibraryController::setSelectedTags(const QStringList &values)
{
    QStringList normalized;
    for (const QString &value : values) {
        const QString trimmed = value.trimmed();
        if (!trimmed.isEmpty()) {
            normalized.append(trimmed);
        }
    }
    if (m_selectedTags == normalized) {
        return;
    }
    m_selectedTags = normalized;
    emit filtersChanged();
    if (!m_libraryId.isEmpty()) {
        refresh();
    }
}

void LibraryController::setSelectedYears(const QStringList &values)
{
    QStringList normalized;
    for (const QString &value : values) {
        const QString trimmed = value.trimmed();
        if (!trimmed.isEmpty()) {
            normalized.append(trimmed);
        }
    }
    if (m_selectedYears == normalized) {
        return;
    }
    m_selectedYears = normalized;
    emit filtersChanged();
    if (!m_libraryId.isEmpty()) {
        refresh();
    }
}

void LibraryController::setSelectedOfficialRatings(const QStringList &values)
{
    QStringList normalized;
    for (const QString &value : values) {
        const QString trimmed = value.trimmed();
        if (!trimmed.isEmpty()) {
            normalized.append(trimmed);
        }
    }
    if (m_selectedOfficialRatings == normalized) {
        return;
    }
    m_selectedOfficialRatings = normalized;
    emit filtersChanged();
    if (!m_libraryId.isEmpty()) {
        refresh();
    }
}

void LibraryController::setMinCommunityRating(double rating)
{
    const double normalized = qBound(0.0, rating, 10.0);
    if (qFuzzyCompare(m_minCommunityRating + 1.0, normalized + 1.0)) {
        return;
    }
    m_minCommunityRating = normalized;
    emit filtersChanged();
    if (!m_libraryId.isEmpty()) {
        refresh();
    }
}

void LibraryController::applyFilters(const QStringList &genres,
                                     const QStringList &tags,
                                     const QStringList &years,
                                     const QStringList &officialRatings,
                                     double minCommunityRating)
{
    const auto normalized = [](const QStringList &values) {
        QStringList result = values;
        result.removeDuplicates();
        return result;
    };
    const QStringList nextGenres = normalized(genres);
    const QStringList nextTags = normalized(tags);
    const QStringList nextYears = normalized(years);
    const QStringList nextRatings = normalized(officialRatings);
    const double nextMinRating = qBound(0.0, minCommunityRating, 10.0);

    const bool changed = m_selectedGenres != nextGenres
        || m_selectedTags != nextTags
        || m_selectedYears != nextYears
        || m_selectedOfficialRatings != nextRatings
        || !qFuzzyCompare(m_minCommunityRating + 1.0, nextMinRating + 1.0);
    if (!changed) {
        return;
    }

    m_selectedGenres = nextGenres;
    m_selectedTags = nextTags;
    m_selectedYears = nextYears;
    m_selectedOfficialRatings = nextRatings;
    m_minCommunityRating = nextMinRating;
    emit filtersChanged();
    if (!m_libraryId.isEmpty()) {
        refresh();
    }
}

void LibraryController::clearFilters()
{
    const bool hadSelection = filtersActive();
    resetFilters();
    if (hadSelection && !m_libraryId.isEmpty()) {
        refresh();
    }
}

void LibraryController::resetFilters()
{
    if (m_selectedGenres.isEmpty() && m_selectedTags.isEmpty()
        && m_selectedYears.isEmpty() && m_selectedOfficialRatings.isEmpty()
        && qFuzzyIsNull(m_minCommunityRating)) {
        return;
    }
    m_selectedGenres.clear();
    m_selectedTags.clear();
    m_selectedYears.clear();
    m_selectedOfficialRatings.clear();
    m_minCommunityRating = 0.0;
    emit filtersChanged();
}

void LibraryController::addFilterQuery(QUrlQuery &query) const
{
    if (!m_selectedGenres.isEmpty()) {
        query.addQueryItem(QStringLiteral("genres"), m_selectedGenres.join(QLatin1Char(',')));
    }
    if (!m_selectedTags.isEmpty()) {
        query.addQueryItem(QStringLiteral("tags"), m_selectedTags.join(QLatin1Char(',')));
    }
    if (!m_selectedYears.isEmpty()) {
        query.addQueryItem(QStringLiteral("years"), m_selectedYears.join(QLatin1Char(',')));
    }
    if (!m_selectedOfficialRatings.isEmpty()) {
        query.addQueryItem(QStringLiteral("officialRatings"),
                           m_selectedOfficialRatings.join(QLatin1Char(',')));
    }
    if (m_minCommunityRating > 0.0) {
        query.addQueryItem(QStringLiteral("minCommunityRating"),
                           QString::number(m_minCommunityRating, 'f', 1));
    }
}

void LibraryController::fetchFilters(const QString &libraryId)
{
    if (libraryId.isEmpty()) {
        return;
    }
    const int generation = ++m_filterGeneration;
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("userId"), m_config->userId());
    query.addQueryItem(QStringLiteral("parentId"), libraryId);
    query.addQueryItem(QStringLiteral("includeItemTypes"), includeItemTypes());

    m_api->get(QStringLiteral("/Items/Filters"), query,
               [this, generation, libraryId](const ApiClient::Response &response) {
                   if (generation != m_filterGeneration || libraryId != m_libraryId
                       || !response.ok()) {
                       return;
                   }
                   const QJsonObject root = response.json.object();

                   QStringList genres;
                   for (const QJsonValue &value :
                        root.value(QStringLiteral("Genres")).toArray()) {
                       const QString genre = value.toString();
                       if (!genre.isEmpty() && !genres.contains(genre)) {
                           genres.append(genre);
                       }
                   }
                   genres.sort(Qt::CaseInsensitive);

                   QStringList tags;
                   for (const QJsonValue &value :
                        root.value(QStringLiteral("Tags")).toArray()) {
                       const QString tag = value.toString();
                       if (!tag.isEmpty() && !tags.contains(tag)) {
                           tags.append(tag);
                       }
                   }
                   tags.sort(Qt::CaseInsensitive);

                   QStringList ratings;
                   for (const QJsonValue &value :
                        root.value(QStringLiteral("OfficialRatings")).toArray()) {
                       const QString rating = value.toString();
                       if (!rating.isEmpty() && !ratings.contains(rating)) {
                           ratings.append(rating);
                       }
                   }
                   ratings.sort(Qt::CaseInsensitive);

                   QStringList years;
                   for (const QJsonValue &value :
                        root.value(QStringLiteral("Years")).toArray()) {
                       const int year = value.toInt();
                       if (year > 0) {
                           years.append(QString::number(year));
                       }
                   }
                   std::sort(years.begin(), years.end(),
                             [](const QString &a, const QString &b) {
                                 return a.toInt() > b.toInt();
                             });

                   m_availableGenres = genres;
                   m_availableTags = tags;
                   m_availableYears = years;
                   m_availableOfficialRatings = ratings;
                   emit filtersChanged();
               });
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
