#pragma once

#include "models/mediaitemmodel.h"

#include <QObject>
#include <QVariantList>
#include <QVariantMap>

class ApiClient;
class ConfigStore;
class QJsonArray;

class DetailController : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QVariantMap item READ item NOTIFY itemChanged)
    Q_PROPERTY(QVariantList seasons READ seasons NOTIFY seasonsChanged)
    Q_PROPERTY(MediaItemModel *episodes READ episodes CONSTANT)
    Q_PROPERTY(MediaItemModel *similar READ similar CONSTANT)
    Q_PROPERTY(MediaItemModel *collectionItems READ collectionItems CONSTANT)
    Q_PROPERTY(QString selectedSeasonId READ selectedSeasonId NOTIFY selectedSeasonIdChanged)
    Q_PROPERTY(bool loading READ isLoading NOTIFY loadingChanged)
    Q_PROPERTY(QString errorMessage READ errorMessage NOTIFY errorMessageChanged)
    Q_PROPERTY(bool watched READ isWatched NOTIFY watchedChanged)
    Q_PROPERTY(bool favorite READ isFavorite NOTIFY favoriteChanged)
    Q_PROPERTY(QString ratingState READ ratingState NOTIFY ratingChanged)
    Q_PROPERTY(bool hasSeasons READ hasSeasons NOTIFY seasonsChanged)
    Q_PROPERTY(bool hasEpisodes READ hasEpisodes NOTIFY episodesChanged)
    Q_PROPERTY(bool hasSimilar READ hasSimilar NOTIFY similarChanged)
    Q_PROPERTY(bool hasCollectionItems READ hasCollectionItems NOTIFY collectionItemsChanged)
    Q_PROPERTY(int revision READ revision NOTIFY revisionChanged)
    Q_PROPERTY(qint64 loadedAtMs READ loadedAtMs NOTIFY revisionChanged)
    Q_PROPERTY(bool playEnabled READ playEnabled NOTIFY playChanged)
    Q_PROPERTY(QString playItemId READ playItemId NOTIFY playChanged)
    Q_PROPERTY(qint64 playStartTicks READ playStartTicks NOTIFY playChanged)
    Q_PROPERTY(QString playLabel READ playLabel NOTIFY playChanged)
    Q_PROPERTY(QString playRemaining READ playRemaining NOTIFY playChanged)
    Q_PROPERTY(double playProgress READ playProgress NOTIFY playChanged)
    Q_PROPERTY(QString trailerUrl READ trailerUrl NOTIFY itemChanged)

public:
    explicit DetailController(ConfigStore *config, ApiClient *api, QObject *parent = nullptr);

    QVariantMap item() const;
    QVariantList seasons() const;
    MediaItemModel *episodes();
    MediaItemModel *similar();
    MediaItemModel *collectionItems();
    QString selectedSeasonId() const;
    bool isLoading() const;
    QString errorMessage() const;
    bool isWatched() const;
    bool isFavorite() const;
    QString ratingState() const;
    bool hasSeasons() const;
    bool hasEpisodes() const;
    bool hasSimilar() const;
    bool hasCollectionItems() const;
    int revision() const;
    qint64 loadedAtMs() const;
    bool playEnabled() const;
    QString playItemId() const;
    qint64 playStartTicks() const;
    QString playLabel() const;
    QString playRemaining() const;
    double playProgress() const;
    QString trailerUrl() const;

    Q_INVOKABLE void load(const QString &itemId);
    Q_INVOKABLE void selectSeason(const QString &seasonId);
    Q_INVOKABLE void toggleWatched();
    Q_INVOKABLE void toggleFavorite();
    Q_INVOKABLE void setRatingState(const QString &state);
    Q_INVOKABLE void requestPlay();
    Q_INVOKABLE void requestPlayItem(const QString &itemId, qint64 startTicks);
    Q_INVOKABLE void clear();
    Q_INVOKABLE void refresh();

signals:
    void itemChanged();
    void seasonsChanged();
    void selectedSeasonIdChanged();
    void loadingChanged();
    void errorMessageChanged();
    void watchedChanged();
    void favoriteChanged();
    void ratingChanged();
    void episodesChanged();
    void similarChanged();
    void collectionItemsChanged();
    void revisionChanged();
    void playChanged();
    void loaded();
    void trailerRequested(const QString &url, const QString &title);
    void playRequested(const QString &itemId, qint64 startTicks);

private:
    void fetchSeasons(int generation, const QString &seriesId);
    void fetchEpisodes(int generation, const QString &seriesId, const QString &seasonId);
    void fetchSimilar(int generation, const QString &itemId);
    void fetchCollectionItems(int generation, const QString &boxSetId);
    void markLoaded();
    void setLoading(bool loading);
    void setError(const QString &errorMessage);
    void setItemMap(const QVariantMap &item);
    void setSeasons(const QVariantList &seasons);
    void setWatched(bool watched);
    void setFavorite(bool favorite);
    void setRatingStateValue(const QString &state);
    void setPlayState(const QString &itemId,
                      qint64 startTicks,
                      const QString &label,
                      const QString &remaining,
                      double progress);
    void updatePlayStateFromItem(const MediaItem &item);
    void updatePlayStateFromEpisodes();
    static QVector<MediaItem> parseItems(const QJsonArray &array);
    static QVariantMap itemMapFor(const MediaItem &item);
    static QVariantList castFor(const MediaItem &item);
    static QVariantList detailsFor(const MediaItem &item);
    static QString fieldsForItems();

    ConfigStore *m_config = nullptr;
    ApiClient *m_api = nullptr;

    MediaItemModel m_episodes{ MediaItemModel::Presentation::Episode };
    MediaItemModel m_similar{ MediaItemModel::Presentation::Latest };
    MediaItemModel m_collectionItems{ MediaItemModel::Presentation::Library };

    QVariantMap m_item;
    QVariantList m_seasons;
    QString m_itemId;
    QString m_seriesId;
    QString m_selectedSeasonId;
    QString m_trailerUrl;
    QString m_errorMessage;
    QString m_playItemId;
    QString m_playLabel = QStringLiteral("Play");
    QString m_playRemaining;
    qint64 m_playStartTicks = 0;
    double m_playProgress = 0.0;
    bool m_loading = false;
    int m_revision = 0;
    qint64 m_loadedAtMs = 0;
    bool m_watched = false;
    bool m_favorite = false;
    QString m_ratingState = QStringLiteral("none");
    int m_generation = 0;
};
