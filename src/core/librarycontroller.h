#pragma once

#include "models/mediaitemmodel.h"

#include <QObject>
#include <QString>
#include <QStringList>
#include <QVector>

class ApiClient;
class ConfigStore;
class QUrlQuery;

class LibraryController : public QObject
{
    Q_OBJECT
    Q_PROPERTY(MediaItemModel *items READ items CONSTANT)
    Q_PROPERTY(QString libraryId READ libraryId NOTIFY libraryChanged)
    Q_PROPERTY(QString libraryName READ libraryName NOTIFY libraryChanged)
    Q_PROPERTY(QString collectionType READ collectionType NOTIFY libraryChanged)
    Q_PROPERTY(QString sort READ sort WRITE setSort NOTIFY sortChanged)
    Q_PROPERTY(bool sortDescending READ sortDescending WRITE setSortDescending
               NOTIFY sortDescendingChanged)
    Q_PROPERTY(QString filter READ filter WRITE setFilter NOTIFY filterChanged)
    Q_PROPERTY(bool loading READ isLoading NOTIFY loadingChanged)
    Q_PROPERTY(bool loadingMore READ isLoadingMore NOTIFY loadingMoreChanged)
    Q_PROPERTY(QString errorMessage READ errorMessage NOTIFY errorMessageChanged)
    Q_PROPERTY(int totalCount READ totalCount NOTIFY totalCountChanged)
    Q_PROPERTY(bool hasMore READ hasMore NOTIFY hasMoreChanged)
    Q_PROPERTY(bool empty READ isEmpty NOTIFY emptyChanged)
    Q_PROPERTY(int revision READ revision NOTIFY revisionChanged)
    Q_PROPERTY(qint64 loadedAtMs READ loadedAtMs NOTIFY revisionChanged)
    Q_PROPERTY(QStringList availableGenres READ availableGenres NOTIFY filtersChanged)
    Q_PROPERTY(QStringList availableTags READ availableTags NOTIFY filtersChanged)
    Q_PROPERTY(QStringList availableYears READ availableYears NOTIFY filtersChanged)
    Q_PROPERTY(QStringList availableOfficialRatings READ availableOfficialRatings NOTIFY filtersChanged)
    Q_PROPERTY(QStringList selectedGenres READ selectedGenres NOTIFY filtersChanged)
    Q_PROPERTY(QStringList selectedTags READ selectedTags NOTIFY filtersChanged)
    Q_PROPERTY(QStringList selectedYears READ selectedYears NOTIFY filtersChanged)
    Q_PROPERTY(QStringList selectedOfficialRatings READ selectedOfficialRatings NOTIFY filtersChanged)
    Q_PROPERTY(double minCommunityRating READ minCommunityRating NOTIFY filtersChanged)
    Q_PROPERTY(int activeFilterCount READ activeFilterCount NOTIFY filtersChanged)
    Q_PROPERTY(bool filtersActive READ filtersActive NOTIFY filtersChanged)

public:
    explicit LibraryController(ConfigStore *config, ApiClient *api, QObject *parent = nullptr);

    MediaItemModel *items();
    QString libraryId() const;
    QString libraryName() const;
    QString collectionType() const;
    QString sort() const;
    void setSort(const QString &sort);
    bool sortDescending() const;
    void setSortDescending(bool descending);
    QString filter() const;
    void setFilter(const QString &filter);
    bool isLoading() const;
    bool isLoadingMore() const;
    QString errorMessage() const;
    int totalCount() const;
    bool hasMore() const;
    bool isEmpty() const;
    int revision() const;
    qint64 loadedAtMs() const;
    QStringList availableGenres() const;
    QStringList availableTags() const;
    QStringList availableYears() const;
    QStringList availableOfficialRatings() const;
    QStringList selectedGenres() const;
    QStringList selectedTags() const;
    QStringList selectedYears() const;
    QStringList selectedOfficialRatings() const;
    double minCommunityRating() const;
    int activeFilterCount() const;
    bool filtersActive() const;

    Q_INVOKABLE void load(const QString &libraryId,
                          const QString &libraryName,
                          const QString &collectionType);
    Q_INVOKABLE void loadMore();
    Q_INVOKABLE void refresh();
    Q_INVOKABLE void refreshQuietly();
    Q_INVOKABLE void refreshFilters();
    Q_INVOKABLE void setSelectedGenres(const QStringList &values);
    Q_INVOKABLE void setSelectedTags(const QStringList &values);
    Q_INVOKABLE void setSelectedYears(const QStringList &values);
    Q_INVOKABLE void setSelectedOfficialRatings(const QStringList &values);
    Q_INVOKABLE void setMinCommunityRating(double rating);
    Q_INVOKABLE void applyFilters(const QStringList &genres,
                                  const QStringList &tags,
                                  const QStringList &years,
                                  const QStringList &officialRatings,
                                  double minCommunityRating);
    Q_INVOKABLE void clearFilters();

signals:
    void libraryChanged();
    void sortChanged();
    void sortDescendingChanged();
    void filterChanged();
    void loadingChanged();
    void loadingMoreChanged();
    void errorMessageChanged();
    void totalCountChanged();
    void hasMoreChanged();
    void emptyChanged();
    void revisionChanged();
    void filtersChanged();
    void loaded();

private:
    void fetchPage(int generation, int startIndex, int limit);
    void fetchFilters(const QString &libraryId);
    void resetFilters();
    void addFilterQuery(QUrlQuery &query) const;
    void setLoading(bool loading);
    void setLoadingMore(bool loadingMore);
    void setError(const QString &error);
    void setTotalCount(int total);
    void setHasMore(bool more);
    void updateEmpty();
    QString sortBy() const;
    QString sortOrder() const;
    QString includeItemTypes() const;
    static QVector<MediaItem> parseItems(const QJsonArray &array);
    static QString fieldsForItems();

    ConfigStore *m_config = nullptr;
    ApiClient *m_api = nullptr;

    MediaItemModel m_items{ MediaItemModel::Presentation::Library };

    QString m_libraryId;
    QString m_libraryName;
    QString m_collectionType;
    QString m_sort = QStringLiteral("title");
    bool m_sortDescending = false;
    QString m_filter = QStringLiteral("all");
    QStringList m_availableGenres;
    QStringList m_availableTags;
    QStringList m_availableYears;
    QStringList m_availableOfficialRatings;
    QStringList m_selectedGenres;
    QStringList m_selectedTags;
    QStringList m_selectedYears;
    QStringList m_selectedOfficialRatings;
    double m_minCommunityRating = 0.0;
    int m_filterGeneration = 0;
    QString m_errorMessage;
    int m_totalCount = 0;
    int m_revision = 0;
    qint64 m_loadedAtMs = 0;
    int m_generation = 0;
    int m_requestedStart = 0;
    bool m_loading = false;
    bool m_loadingMore = false;
    bool m_hasMore = false;
};
