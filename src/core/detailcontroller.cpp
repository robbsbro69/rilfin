#include "detailcontroller.h"

#include "apiclient.h"
#include "configstore.h"
#include "models/mediaitem.h"
#include "seasonutils.h"

#include <QDateTime>
#include <QJsonArray>
#include <QJsonObject>
#include <QUrlQuery>

#include <algorithm>
#include <utility>

#include <QHash>
#include <QStringList>

namespace {

QString apiError(const ApiClient::Response &response, const QString &fallback)
{
    switch (response.error) {
    case ApiClient::Error::Network:
    case ApiClient::Error::Timeout:
        return QStringLiteral("Can't reach the Jellyfin server.");
    case ApiClient::Error::Unauthorized:
        return QStringLiteral("Your session expired. Sign in again.");
    case ApiClient::Error::NotFound:
        return QStringLiteral("This item is no longer available.");
    case ApiClient::Error::InvalidResponse:
        return QStringLiteral("The server sent an unexpected response.");
    case ApiClient::Error::Server:
    case ApiClient::Error::None:
        break;
    }
    return response.message.isEmpty() ? fallback : response.message;
}

} // namespace

DetailController::DetailController(ConfigStore *config, ApiClient *api, QObject *parent)
    : QObject(parent)
    , m_config(config)
    , m_api(api)
{
    Q_ASSERT(m_config);
    Q_ASSERT(m_api);

    connect(&m_episodes, &MediaItemModel::countChanged, this, &DetailController::episodesChanged);
    connect(&m_similar, &MediaItemModel::countChanged, this, &DetailController::similarChanged);
    connect(&m_collectionItems, &MediaItemModel::countChanged,
            this, &DetailController::collectionItemsChanged);
}

QVariantMap DetailController::item() const
{
    return m_item;
}

QVariantList DetailController::seasons() const
{
    return m_seasons;
}

MediaItemModel *DetailController::episodes()
{
    return &m_episodes;
}

MediaItemModel *DetailController::similar()
{
    return &m_similar;
}

MediaItemModel *DetailController::collectionItems()
{
    return &m_collectionItems;
}

QString DetailController::selectedSeasonId() const
{
    return m_selectedSeasonId;
}

bool DetailController::isLoading() const
{
    return m_loading;
}

QString DetailController::errorMessage() const
{
    return m_errorMessage;
}

bool DetailController::isWatched() const
{
    return m_watched;
}

bool DetailController::isFavorite() const
{
    return m_favorite;
}

QString DetailController::ratingState() const
{
    return m_ratingState;
}

bool DetailController::hasSeasons() const
{
    return !m_seasons.isEmpty();
}

bool DetailController::hasEpisodes() const
{
    return m_episodes.count() > 0;
}

bool DetailController::hasSimilar() const
{
    return m_similar.count() > 0;
}

bool DetailController::hasCollectionItems() const
{
    return m_collectionItems.count() > 0;
}

int DetailController::revision() const
{
    return m_revision;
}

qint64 DetailController::loadedAtMs() const
{
    return m_loadedAtMs;
}

bool DetailController::playEnabled() const
{
    return !m_playItemId.isEmpty();
}

QString DetailController::playItemId() const
{
    return m_playItemId;
}

qint64 DetailController::playStartTicks() const
{
    return m_playStartTicks;
}

QString DetailController::playLabel() const
{
    return m_playLabel;
}

QString DetailController::playRemaining() const
{
    return m_playRemaining;
}

double DetailController::playProgress() const
{
    return m_playProgress;
}

QString DetailController::trailerUrl() const
{
    return m_trailerUrl;
}

void DetailController::load(const QString &itemId)
{
    if (itemId.isEmpty()) {
        clear();
        return;
    }

    const int generation = ++m_generation;
    m_itemId = itemId;
    m_seriesId.clear();
    m_selectedSeasonId.clear();
    m_trailerUrl.clear();
    setItemMap({});
    setSeasons({});
    m_episodes.clear();
    m_episodes.setLoading(true);
    m_similar.clear();
    m_similar.setLoading(true);
    m_collectionItems.clear();
    setWatched(false);
    setFavorite(false);
    setRatingStateValue(QStringLiteral("none"));
    setError(QString());
    setPlayState(QString(), 0, QStringLiteral("Play"), QString(), 0.0);
    setLoading(true);

    QUrlQuery query;
    query.addQueryItem(QStringLiteral("userId"), m_config->userId());
    query.addQueryItem(QStringLiteral("fields"), fieldsForItems());

    m_api->get(QStringLiteral("/Items/") + itemId, query,
               [this, generation](const ApiClient::Response &response) {
                   if (generation != m_generation) {
                       return;
                   }
                   if (!response.ok()) {
                       setError(apiError(response, QStringLiteral("Couldn't load this item.")));
                       m_episodes.setLoading(false);
                       m_similar.setLoading(false);
                       setLoading(false);
                       markLoaded();
                       return;
                   }

                   const MediaItem item = MediaItem::fromJson(response.json.object());
                   if (item.id.isEmpty()) {
                       setError(QStringLiteral("The server sent an unexpected response."));
                       m_episodes.setLoading(false);
                       setLoading(false);
                       markLoaded();
                       return;
                   }

                   setItemMap(itemMapFor(item));
                   setWatched(item.played);
                   setFavorite(item.favorite);
                   setRatingStateValue(item.ratingState());
                   m_trailerUrl = item.trailers.isEmpty()
                       ? QString()
                       : item.trailers.first().url;
                   fetchSimilar(generation, item.id);
                   if (item.type == QStringLiteral("BoxSet")) {
                       fetchCollectionItems(generation, item.id);
                   }

                   if (item.type == QStringLiteral("Series")) {
                       m_seriesId = item.id;
                       fetchSeasons(generation, item.id);
                       return;
                   }

                   if (item.type == QStringLiteral("Season") && !item.seriesId.isEmpty()) {
                       m_seriesId = item.seriesId;
                       m_selectedSeasonId = item.id;
                       emit selectedSeasonIdChanged();
                       updatePlayStateFromItem(item);
                       fetchEpisodes(generation, item.seriesId, item.id);
                       return;
                   }

                   m_episodes.setLoading(false);
                   if (item.type != QStringLiteral("BoxSet")) {
                       updatePlayStateFromItem(item);
                   } else {
                       setPlayState(QString(), 0, QStringLiteral("Play"), QString(), 0.0);
                   }
                   setLoading(false);
                   markLoaded();
               });
}

void DetailController::selectSeason(const QString &seasonId)
{
    if (seasonId.isEmpty() || seasonId == m_selectedSeasonId || m_seriesId.isEmpty()) {
        return;
    }

    const int generation = ++m_generation;
    m_selectedSeasonId = seasonId;
    emit selectedSeasonIdChanged();
    m_episodes.clear();
    m_episodes.setLoading(true);
    setPlayState(QString(), 0, QStringLiteral("Play"), QString(), 0.0);
    setError(QString());
    setLoading(true);
    fetchEpisodes(generation, m_seriesId, seasonId);
}

void DetailController::toggleWatched()
{
    if (m_itemId.isEmpty()) {
        return;
    }

    const QString itemId = m_itemId;
    const bool target = !m_watched;

    QUrlQuery query;
    query.addQueryItem(QStringLiteral("userId"), m_config->userId());

    const auto callback = [this, itemId, target](const ApiClient::Response &response) {
        if (itemId != m_itemId) {
            return;
        }
        if (!response.ok()) {
            setError(apiError(response, QStringLiteral("Couldn't update the watched state.")));
            return;
        }
        setWatched(target);
        QVariantMap updated = m_item;
        updated.insert(QStringLiteral("watched"), target);
        setItemMap(updated);
    };

    if (target) {
        m_api->post(QStringLiteral("/UserPlayedItems/") + itemId, query, callback);
    } else {
        m_api->del(QStringLiteral("/UserPlayedItems/") + itemId, query, callback);
    }
}

void DetailController::toggleFavorite()
{
    if (m_itemId.isEmpty()) {
        return;
    }

    const QString itemId = m_itemId;
    const bool target = !m_favorite;

    QUrlQuery query;
    query.addQueryItem(QStringLiteral("userId"), m_config->userId());

    const auto callback = [this, itemId, target](const ApiClient::Response &response) {
        if (itemId != m_itemId) {
            return;
        }
        if (!response.ok()) {
            setError(apiError(response, QStringLiteral("Couldn't update the favorite.")));
            return;
        }
        setFavorite(target);
        QVariantMap updated = m_item;
        updated.insert(QStringLiteral("favorite"), target);
        setItemMap(updated);
    };

    if (target) {
        m_api->post(QStringLiteral("/UserFavoriteItems/") + itemId, query, callback);
    } else {
        m_api->del(QStringLiteral("/UserFavoriteItems/") + itemId, query, callback);
    }
}

void DetailController::setRatingState(const QString &state)
{
    if (m_itemId.isEmpty()) {
        return;
    }
    QString normalized = state.trimmed().toLower();
    if (normalized != QStringLiteral("like") && normalized != QStringLiteral("dislike")) {
        normalized = QStringLiteral("none");
    }
    if (normalized == m_ratingState) {
        return;
    }

    const QString itemId = m_itemId;
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("userId"), m_config->userId());

    const auto callback = [this, itemId, normalized](const ApiClient::Response &response) {
        if (itemId != m_itemId) {
            return;
        }
        if (!response.ok()) {
            setError(apiError(response, QStringLiteral("Couldn't update the rating.")));
            return;
        }
        setRatingStateValue(normalized);
        QVariantMap updated = m_item;
        updated.insert(QStringLiteral("ratingState"), normalized);
        setItemMap(updated);
    };

    if (normalized == QStringLiteral("none")) {
        m_api->del(QStringLiteral("/UserItems/") + itemId + QStringLiteral("/Rating"),
                   query, callback);
    } else {
        query.addQueryItem(QStringLiteral("likes"),
                           normalized == QStringLiteral("like")
                               ? QStringLiteral("true") : QStringLiteral("false"));
        m_api->post(QStringLiteral("/UserItems/") + itemId + QStringLiteral("/Rating"),
                    query, callback);
    }
}

void DetailController::requestPlay()
{
    if (playEnabled()) {
        emit playRequested(m_playItemId, m_playStartTicks);
    }
}

void DetailController::requestPlayItem(const QString &itemId, qint64 startTicks)
{
    if (!itemId.isEmpty()) {
        emit playRequested(itemId, startTicks);
    }
}

void DetailController::clear()
{
    ++m_generation;
    const bool hadSeason = !m_selectedSeasonId.isEmpty();
    m_itemId.clear();
    m_seriesId.clear();
    m_selectedSeasonId.clear();
    m_trailerUrl.clear();
    setItemMap({});
    setSeasons({});
    m_episodes.clear();
    m_episodes.setLoading(false);
    m_similar.clear();
    m_similar.setLoading(false);
    m_collectionItems.clear();
    setWatched(false);
    setFavorite(false);
    setError(QString());
    setPlayState(QString(), 0, QStringLiteral("Play"), QString(), 0.0);
    setLoading(false);
    if (hadSeason) {
        emit selectedSeasonIdChanged();
    }
}

void DetailController::refresh()
{
    if (!m_itemId.isEmpty()) {
        load(m_itemId);
    }
}

void DetailController::fetchSeasons(int generation, const QString &seriesId)
{
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("userId"), m_config->userId());
    query.addQueryItem(QStringLiteral("fields"),
                       QStringLiteral("Overview,ProductionYear,ImageTags,UserData,ChildCount,"
                                      "IndexNumber,Type,SeriesId,SeriesName"));
    query.addQueryItem(QStringLiteral("enableUserData"), QStringLiteral("true"));
    query.addQueryItem(QStringLiteral("enableImages"), QStringLiteral("true"));
    query.addQueryItem(QStringLiteral("enableImageTypes"), QStringLiteral("Primary"));

    m_api->get(QStringLiteral("/Shows/") + seriesId + QStringLiteral("/Seasons"), query,
               [this, generation, seriesId](const ApiClient::Response &response) {
                   if (generation != m_generation) {
                       return;
                   }
                   if (!response.ok()) {
                       setError(apiError(response, QStringLiteral("Couldn't load the seasons.")));
                       m_episodes.setLoading(false);
                       setLoading(false);
                       markLoaded();
                       return;
                   }

                   setSeasons(seasonsFromJson(
                       response.json.object().value(QStringLiteral("Items")).toArray()));

                   if (m_seasons.isEmpty()) {
                       m_episodes.setLoading(false);
                       setLoading(false);
                       markLoaded();
                       return;
                   }

                   if (m_selectedSeasonId.isEmpty()) {
                       QString chosen;
                       for (const QVariant &value : std::as_const(m_seasons)) {
                           const QVariantMap season = value.toMap();
                           if (season.value(QStringLiteral("indexNumber")).toInt() > 0) {
                               chosen = season.value(QStringLiteral("id")).toString();
                               break;
                           }
                       }
                       if (chosen.isEmpty()) {
                           chosen = m_seasons.first().toMap().value(QStringLiteral("id")).toString();
                       }
                       m_selectedSeasonId = chosen;
                       emit selectedSeasonIdChanged();
                   }

                   fetchEpisodes(generation, seriesId, m_selectedSeasonId);
               });
}

void DetailController::fetchEpisodes(int generation,
                                     const QString &seriesId,
                                     const QString &seasonId)
{
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("userId"), m_config->userId());
    query.addQueryItem(QStringLiteral("seasonId"), seasonId);
    query.addQueryItem(QStringLiteral("fields"), fieldsForItems());
    query.addQueryItem(QStringLiteral("enableUserData"), QStringLiteral("true"));
    query.addQueryItem(QStringLiteral("enableImages"), QStringLiteral("true"));
    query.addQueryItem(QStringLiteral("enableImageTypes"), QStringLiteral("Primary"));
    query.addQueryItem(QStringLiteral("sortBy"),
                       QStringLiteral("ParentIndexNumber,IndexNumber"));

    m_episodes.setLoading(true);
    m_api->get(QStringLiteral("/Shows/") + seriesId + QStringLiteral("/Episodes"), query,
               [this, generation](const ApiClient::Response &response) {
                   if (generation != m_generation) {
                       return;
                   }
                   if (!response.ok()) {
                       setError(apiError(response, QStringLiteral("Couldn't load the episodes.")));
                       m_episodes.clear();
                       m_episodes.setLoading(false);
                       setLoading(false);
                       markLoaded();
                       return;
                   }

                   m_episodes.setItems(parseItems(
                       response.json.object().value(QStringLiteral("Items")).toArray()));
                   m_episodes.setLoading(false);
                   updatePlayStateFromEpisodes();
                   setLoading(false);
                   markLoaded();
               });
}

void DetailController::fetchSimilar(int generation, const QString &itemId)
{
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("userId"), m_config->userId());
    query.addQueryItem(QStringLiteral("limit"), QStringLiteral("12"));
    query.addQueryItem(QStringLiteral("fields"), fieldsForItems());
    query.addQueryItem(QStringLiteral("enableUserData"), QStringLiteral("true"));
    query.addQueryItem(QStringLiteral("enableImages"), QStringLiteral("true"));
    query.addQueryItem(QStringLiteral("enableImageTypes"), QStringLiteral("Primary,Backdrop"));

    m_api->get(QStringLiteral("/Items/") + itemId + QStringLiteral("/Similar"), query,
               [this, generation](const ApiClient::Response &response) {
                   if (generation != m_generation) {
                       return;
                   }
                   QVector<MediaItem> items;
                   if (response.ok()) {
                       for (const MediaItem &item : parseItems(
                                response.json.object().value(QStringLiteral("Items")).toArray())) {
                           if (item.type == QStringLiteral("Movie")
                               || item.type == QStringLiteral("Series")) {
                               items.append(item);
                           }
                       }
                   }
                   m_similar.setItems(items);
                   m_similar.setLoading(false);
               });
}

void DetailController::fetchCollectionItems(int generation, const QString &boxSetId)
{
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("userId"), m_config->userId());
    query.addQueryItem(QStringLiteral("parentId"), boxSetId);
    query.addQueryItem(QStringLiteral("sortBy"), QStringLiteral("SortName"));
    query.addQueryItem(QStringLiteral("sortOrder"), QStringLiteral("Ascending"));
    query.addQueryItem(QStringLiteral("fields"), fieldsForItems());
    query.addQueryItem(QStringLiteral("enableUserData"), QStringLiteral("true"));
    query.addQueryItem(QStringLiteral("enableImages"), QStringLiteral("true"));
    query.addQueryItem(QStringLiteral("enableImageTypes"), QStringLiteral("Primary,Backdrop"));

    m_api->get(QStringLiteral("/Items"), query,
               [this, generation](const ApiClient::Response &response) {
                   if (generation != m_generation) {
                       return;
                   }
                   QVector<MediaItem> items;
                   if (response.ok()) {
                       for (const MediaItem &item : parseItems(
                                response.json.object().value(QStringLiteral("Items")).toArray())) {
                           if (item.type == QStringLiteral("Movie")
                               || item.type == QStringLiteral("Series")
                               || item.type == QStringLiteral("Video")) {
                               items.append(item);
                           }
                       }
                   }
                   m_collectionItems.setItems(items);
                   if (items.isEmpty()) {
                       setPlayState(QString(), 0, QStringLiteral("Play"), QString(), 0.0);
                   } else {
                       setPlayState(items.first().id, 0, QStringLiteral("Play"),
                                    QString(), 0.0);
                   }
               });
}

void DetailController::markLoaded()
{
    m_loadedAtMs = QDateTime::currentMSecsSinceEpoch();
    ++m_revision;
    emit revisionChanged();
    emit loaded();
}

void DetailController::setLoading(bool loading)
{
    if (m_loading == loading) {
        return;
    }
    m_loading = loading;
    emit loadingChanged();
}

void DetailController::setError(const QString &errorMessage)
{
    if (m_errorMessage == errorMessage) {
        return;
    }
    m_errorMessage = errorMessage;
    emit errorMessageChanged();
}

void DetailController::setItemMap(const QVariantMap &item)
{
    if (m_item == item) {
        return;
    }
    m_item = item;
    emit itemChanged();
}

void DetailController::setSeasons(const QVariantList &seasons)
{
    if (m_seasons == seasons) {
        return;
    }
    m_seasons = seasons;
    emit seasonsChanged();
}

void DetailController::setWatched(bool watched)
{
    if (m_watched == watched) {
        return;
    }
    m_watched = watched;
    emit watchedChanged();
}

void DetailController::setFavorite(bool favorite)
{
    if (m_favorite == favorite) {
        return;
    }
    m_favorite = favorite;
    emit favoriteChanged();
}

void DetailController::setRatingStateValue(const QString &state)
{
    if (m_ratingState == state) {
        return;
    }
    m_ratingState = state;
    emit ratingChanged();
}

void DetailController::setPlayState(const QString &itemId,
                                    qint64 startTicks,
                                    const QString &label,
                                    const QString &remaining,
                                    double progress)
{
    if (m_playItemId == itemId && m_playStartTicks == startTicks && m_playLabel == label
        && m_playRemaining == remaining
        && qFuzzyCompare(m_playProgress + 1.0, progress + 1.0)) {
        return;
    }
    m_playItemId = itemId;
    m_playStartTicks = startTicks;
    m_playLabel = label;
    m_playRemaining = remaining;
    m_playProgress = progress;
    emit playChanged();
}

void DetailController::updatePlayStateFromItem(const MediaItem &item)
{
    const bool resume = item.positionTicks > 0 && item.playedPercentage < 100.0;
    const QString remaining = resume ? item.remainingLabel() : QString();
    setPlayState(item.id,
                 resume ? item.positionTicks : 0,
                 resume ? (remaining.isEmpty() ? QStringLiteral("Resume")
                                               : QStringLiteral("Resume · %1").arg(remaining))
                        : QStringLiteral("Play"),
                 remaining,
                 resume ? item.playedPercentage / 100.0 : 0.0);
}

void DetailController::updatePlayStateFromEpisodes()
{
    const QVector<MediaItem> &items = m_episodes.items();
    if (items.isEmpty()) {
        setPlayState(QString(), 0, QStringLiteral("Play"), QString(), 0.0);
        return;
    }

    const MediaItem *chosen = nullptr;
    bool resume = false;

    for (const MediaItem &item : items) {
        if (item.playedPercentage > 0.0 && item.playedPercentage < 100.0) {
            chosen = &item;
            resume = true;
            break;
        }
    }

    if (!chosen) {
        for (const MediaItem &item : items) {
            if (!item.played) {
                chosen = &item;
                break;
            }
        }
    }

    if (!chosen) {
        chosen = &items.first();
    }

    const qint64 startTicks = resume ? chosen->positionTicks : 0;
    const QString remaining = resume ? chosen->remainingLabel() : QString();
    setPlayState(chosen->id,
                 startTicks,
                 startTicks > 0
                     ? (remaining.isEmpty()
                            ? QStringLiteral("Resume")
                            : QStringLiteral("Resume · %1").arg(remaining))
                     : QStringLiteral("Play"),
                 remaining,
                 resume ? chosen->playedPercentage / 100.0 : 0.0);
}

QVector<MediaItem> DetailController::parseItems(const QJsonArray &array)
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

QVariantList DetailController::castFor(const MediaItem &item)
{
    QVariantList cast;
    QVector<MediaPerson> ordered = item.people;

    const auto rank = [](const MediaPerson &person) {
        if (person.type == QStringLiteral("Director")) {
            return 0;
        }
        if (person.type == QStringLiteral("Writer")) {
            return 1;
        }
        if (person.type == QStringLiteral("Creator")) {
            return 2;
        }
        if (person.type == QStringLiteral("Actor")) {
            return 3;
        }
        if (person.type == QStringLiteral("GuestStar")) {
            return 4;
        }
        if (person.type == QStringLiteral("Producer")) {
            return 5;
        }
        return 6;
    };
    std::stable_sort(ordered.begin(), ordered.end(),
                     [&rank](const MediaPerson &a, const MediaPerson &b) {
                         return rank(a) < rank(b);
                     });

    QHash<QString, int> byPerson;
    for (const MediaPerson &person : std::as_const(ordered)) {
        if (cast.size() >= 32) {
            break;
        }
        QString label;
        if (person.type == QStringLiteral("Director")) {
            label = QStringLiteral("Director");
        } else if (person.type == QStringLiteral("Writer")) {
            label = QStringLiteral("Writer");
        } else if (person.type == QStringLiteral("Creator")) {
            label = QStringLiteral("Creator");
        } else if (person.type == QStringLiteral("Producer")) {
            label = QStringLiteral("Producer");
        } else if (!person.role.isEmpty()) {
            label = person.role;
        } else if (person.type == QStringLiteral("GuestStar")) {
            label = QStringLiteral("Guest");
        } else {
            label = QStringLiteral("Cast");
        }

        const QString key = person.id.isEmpty() ? person.name : person.id;
        if (byPerson.contains(key)) {
            const int existing = byPerson.value(key);
            QVariantMap entry = cast.at(existing).toMap();
            QStringList roles = entry.value(QStringLiteral("role")).toString()
                                    .split(QStringLiteral(", "), Qt::SkipEmptyParts);
            if (!roles.contains(label)) {
                roles.append(label);
                entry.insert(QStringLiteral("role"),
                             roles.join(QStringLiteral(", ")));
                cast[existing] = entry;
            }
            continue;
        }

        QVariantMap entry;
        entry.insert(QStringLiteral("id"), person.id);
        entry.insert(QStringLiteral("name"), person.name);
        entry.insert(QStringLiteral("role"), label);
        entry.insert(QStringLiteral("type"), person.type);
        entry.insert(QStringLiteral("imageItemId"), person.id);
        entry.insert(QStringLiteral("imageTag"), person.imageTag);
        byPerson.insert(key, cast.size());
        cast.append(entry);
    }
    return cast;
}

QVariantList DetailController::detailsFor(const MediaItem &item)
{
    QStringList directors;
    QStringList writers;
    for (const MediaPerson &person : item.people) {
        if (person.type == QStringLiteral("Director")) {
            directors.append(person.name);
        } else if (person.type == QStringLiteral("Writer")) {
            writers.append(person.name);
        }
    }
    directors.removeDuplicates();
    writers.removeDuplicates();

    QVariantList details;
    const auto add = [&details](const QString &label, const QString &value) {
        if (value.trimmed().isEmpty()) {
            return;
        }
        QVariantMap entry;
        entry.insert(QStringLiteral("label"), label);
        entry.insert(QStringLiteral("value"), value);
        details.append(entry);
    };

    add(QStringLiteral("Director"), directors.join(QStringLiteral(", ")));
    add(QStringLiteral("Writer"), writers.join(QStringLiteral(", ")));
    add(QStringLiteral("Studio"), item.studios.join(QStringLiteral(", ")));
    add(QStringLiteral("Released"), item.releaseDateLabel());
    add(QStringLiteral("Country"), item.productionLocations.join(QStringLiteral(", ")));
    add(QStringLiteral("Audio"), item.audioLanguages().join(QStringLiteral(", ")));
    add(QStringLiteral("Subtitles"),
        item.subtitleLanguages().isEmpty()
            ? QStringLiteral("None")
            : item.subtitleLanguages().join(QStringLiteral(", ")));
    add(QStringLiteral("File"), item.fileLine());
    return details;
}

QVariantMap DetailController::itemMapFor(const MediaItem &item)
{
    QString seriesId = item.seriesId;
    if (item.type == QStringLiteral("Series")) {
        seriesId = item.id;
    }

    QVariantList trailers;
    for (const MediaTrailer &trailer : item.trailers) {
        QVariantMap entry;
        entry.insert(QStringLiteral("url"), trailer.url);
        entry.insert(QStringLiteral("name"), trailer.name);
        trailers.append(entry);
    }

    QVariantMap map;
    map.insert(QStringLiteral("id"), item.id);
    map.insert(QStringLiteral("title"), item.name);
    map.insert(QStringLiteral("type"), item.type);
    map.insert(QStringLiteral("isSeries"), item.type == QStringLiteral("Series"));
    map.insert(QStringLiteral("overview"), item.overview);
    map.insert(QStringLiteral("meta"), item.metaLine());
    map.insert(QStringLiteral("year"), item.yearLabel());
    map.insert(QStringLiteral("runtime"), item.runtimeLabel());
    map.insert(QStringLiteral("remaining"), item.remainingLabel());
    map.insert(QStringLiteral("rating"), item.ratingLabel());
    map.insert(QStringLiteral("officialRating"), item.officialRating);
    map.insert(QStringLiteral("communityRating"),
               item.communityRating > 0.0 ? QString::number(item.communityRating, 'f', 1)
                                          : QString());
    map.insert(QStringLiteral("criticRating"), item.criticRatingLabel());
    map.insert(QStringLiteral("genres"), item.genresLabel());
    map.insert(QStringLiteral("genreList"), item.genres);
    map.insert(QStringLiteral("tagline"), item.taglines.value(0));
    map.insert(QStringLiteral("badges"), item.qualityBadges());
    map.insert(QStringLiteral("studios"), item.studios);
    map.insert(QStringLiteral("productionLocations"), item.productionLocations);
    map.insert(QStringLiteral("airDays"), item.airDays);
    map.insert(QStringLiteral("premiereDate"), item.premiereDate);
    map.insert(QStringLiteral("releaseDate"), item.releaseDateLabel());
    map.insert(QStringLiteral("endDate"), item.endDate);
    map.insert(QStringLiteral("status"), item.status);
    map.insert(QStringLiteral("seriesStudio"), item.seriesStudio);
    map.insert(QStringLiteral("path"), item.path);
    map.insert(QStringLiteral("fileLine"), item.fileLine());
    map.insert(QStringLiteral("audioLanguages"), item.audioLanguages());
    map.insert(QStringLiteral("subtitleLanguages"), item.subtitleLanguages());
    map.insert(QStringLiteral("cast"), castFor(item));
    map.insert(QStringLiteral("details"), detailsFor(item));
    map.insert(QStringLiteral("trailers"), trailers);
    map.insert(QStringLiteral("hasTrailer"), !trailers.isEmpty());
    map.insert(QStringLiteral("posterItemId"), item.posterItemId);
    map.insert(QStringLiteral("posterTag"), item.posterTag);
    map.insert(QStringLiteral("posterImageType"), item.posterImageType);
    map.insert(QStringLiteral("backdropItemId"), item.backdropItemId);
    map.insert(QStringLiteral("backdropTag"), item.backdropTag);
    map.insert(QStringLiteral("backdropIsPrimary"), item.backdropIsPrimary);
    map.insert(QStringLiteral("logoItemId"), item.logoItemId);
    map.insert(QStringLiteral("logoTag"), item.logoTag);
    map.insert(QStringLiteral("seriesId"), seriesId);
    map.insert(QStringLiteral("seriesName"), item.seriesName);
    map.insert(QStringLiteral("seasonEpisode"), item.seasonEpisodeLabel());
    map.insert(QStringLiteral("watched"), item.played);
    map.insert(QStringLiteral("favorite"), item.favorite);
    map.insert(QStringLiteral("ratingState"), item.ratingState());
    map.insert(QStringLiteral("progress"), item.playedPercentage / 100.0);
    map.insert(QStringLiteral("positionTicks"), item.positionTicks);
    map.insert(QStringLiteral("childCount"), item.childCount);
    map.insert(QStringLiteral("recursiveItemCount"), item.recursiveItemCount);
    return map;
}

QString DetailController::fieldsForItems()
{
    return QStringLiteral(
        "Overview,ProductionYear,PremiereDate,EndDate,RunTimeTicks,OfficialRating,"
        "CommunityRating,CriticRating,ImageTags,BackdropImageTags,ParentBackdropImageTags,"
        "ParentBackdropItemId,ParentLogoImageTag,ParentLogoItemId,ParentPrimaryImageItemId,"
        "ParentPrimaryImageTag,ParentThumbImageTag,ParentThumbItemId,SeriesPrimaryImageTag,"
        "SeriesId,SeriesName,SeasonId,SeasonName,IndexNumber,ParentIndexNumber,UserData,Type,"
        "CollectionType,MediaType,Genres,Taglines,ChildCount,RecursiveItemCount,People,"
        "Studios,ProviderIds,RemoteTrailers,MediaSources,MediaStreams,ProductionLocations,"
        "Status,AirDays,SeriesStudio,Path");
}
