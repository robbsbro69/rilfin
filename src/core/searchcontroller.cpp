#include "searchcontroller.h"

#include "apiclient.h"
#include "configstore.h"

#include <QJsonArray>
#include <QJsonObject>
#include <QTimer>
#include <QUrlQuery>

SearchController::SearchController(ConfigStore *config, ApiClient *api, QObject *parent)
    : QObject(parent)
    , m_config(config)
    , m_api(api)
    , m_debounce(new QTimer(this))
{
    Q_ASSERT(m_config);
    Q_ASSERT(m_api);

    m_debounce->setSingleShot(true);
    m_debounce->setInterval(250);
    connect(m_debounce, &QTimer::timeout, this, [this] {
        execute(++m_generation);
    });
    connect(&m_results, &MediaItemModel::countChanged, this, &SearchController::updateState);
}

MediaItemModel *SearchController::results()
{
    return &m_results;
}

QString SearchController::query() const
{
    return m_query;
}

bool SearchController::isLoading() const
{
    return m_loading;
}

QString SearchController::errorMessage() const
{
    return m_errorMessage;
}

bool SearchController::hasSearched() const
{
    return m_searched;
}

bool SearchController::isEmpty() const
{
    return m_searched && !m_loading && m_errorMessage.isEmpty() && m_results.count() == 0;
}

int SearchController::resultCount() const
{
    return m_results.count();
}

void SearchController::setQuery(const QString &query)
{
    const QString trimmed = query.trimmed();
    if (m_query == trimmed) {
        return;
    }
    m_query = trimmed;
    emit queryChanged();

    ++m_generation;
    setError(QString());

    if (m_query.isEmpty()) {
        m_debounce->stop();
        m_results.clear();
        setLoading(false);
        setSearched(false);
        updateState();
        return;
    }

    setLoading(true);
    m_debounce->start();
}

void SearchController::clear()
{
    m_debounce->stop();
    ++m_generation;
    m_query.clear();
    m_errorMessage.clear();
    m_results.clear();
    m_loading = false;
    m_searched = false;
    emit queryChanged();
    emit errorMessageChanged();
    emit loadingChanged();
    emit searchedChanged();
    updateState();
}

void SearchController::execute(int generation)
{
    if (generation != m_generation || m_query.isEmpty()) {
        return;
    }

    QUrlQuery query;
    query.addQueryItem(QStringLiteral("userId"), m_config->userId());
    query.addQueryItem(QStringLiteral("searchTerm"), m_query);
    query.addQueryItem(QStringLiteral("recursive"), QStringLiteral("true"));
    query.addQueryItem(QStringLiteral("includeItemTypes"),
                       QStringLiteral("Movie,Series,Episode,Video,MusicVideo,BoxSet"));
    query.addQueryItem(QStringLiteral("sortBy"), QStringLiteral("SortName"));
    query.addQueryItem(QStringLiteral("sortOrder"), QStringLiteral("Ascending"));
    query.addQueryItem(QStringLiteral("limit"), QStringLiteral("100"));
    query.addQueryItem(QStringLiteral("enableUserData"), QStringLiteral("true"));
    query.addQueryItem(QStringLiteral("enableImages"), QStringLiteral("true"));
    query.addQueryItem(QStringLiteral("enableImageTypes"), QStringLiteral("Primary,Backdrop"));
    query.addQueryItem(QStringLiteral("imageTypeLimit"), QStringLiteral("1"));
    query.addQueryItem(
        QStringLiteral("fields"),
        QStringLiteral("Overview,ProductionYear,PremiereDate,RunTimeTicks,OfficialRating,"
                       "CommunityRating,ImageTags,BackdropImageTags,ParentBackdropImageTags,"
                       "ParentBackdropItemId,ParentPrimaryImageItemId,ParentPrimaryImageTag,"
                       "ParentThumbImageTag,ParentThumbItemId,SeriesPrimaryImageTag,SeriesId,"
                       "SeriesName,IndexNumber,ParentIndexNumber,SeasonName,UserData,Type"));

    m_api->get(QStringLiteral("/Items"), query,
               [this, generation](const ApiClient::Response &response) {
                   if (generation != m_generation) {
                       return;
                   }

                   setLoading(false);
                   setSearched(true);

                   if (!response.ok()) {
                       m_results.clear();
                       setError(response.error == ApiClient::Error::Network
                                    || response.error == ApiClient::Error::Timeout
                                ? QStringLiteral("Can't reach the Jellyfin server.")
                                : QStringLiteral("Search failed. Try again."));
                       updateState();
                       emit loaded();
                       return;
                   }

                   const QJsonArray array = response.json.object()
                                                .value(QStringLiteral("Items"))
                                                .toArray();
                   QVector<MediaItem> items;
                   items.reserve(array.size());
                   for (const QJsonValue &value : array) {
                       const MediaItem item = MediaItem::fromJson(value.toObject());
                       if (!item.id.isEmpty()) {
                           items.append(item);
                       }
                   }
                   m_results.setItems(items);
                   setError(QString());
                   updateState();
                   emit loaded();
               });
}

void SearchController::setLoading(bool loading)
{
    if (m_loading == loading) {
        return;
    }
    m_loading = loading;
    emit loadingChanged();
    updateState();
}

void SearchController::setError(const QString &error)
{
    if (m_errorMessage == error) {
        return;
    }
    m_errorMessage = error;
    emit errorMessageChanged();
}

void SearchController::setSearched(bool searched)
{
    if (m_searched == searched) {
        return;
    }
    m_searched = searched;
    emit searchedChanged();
    updateState();
}

void SearchController::updateState()
{
    emit emptyChanged();
    emit resultCountChanged();
}
