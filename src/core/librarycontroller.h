#pragma once

#include "models/mediaitemmodel.h"

#include <QObject>
#include <QString>
#include <QVector>

class ApiClient;
class ConfigStore;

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

    Q_INVOKABLE void load(const QString &libraryId,
                          const QString &libraryName,
                          const QString &collectionType);
    Q_INVOKABLE void loadMore();
    Q_INVOKABLE void refresh();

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
    void loaded();

private:
    void fetchPage(int generation, int startIndex);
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
    QString m_errorMessage;
    int m_totalCount = 0;
    int m_generation = 0;
    int m_requestedStart = 0;
    bool m_loading = false;
    bool m_loadingMore = false;
    bool m_hasMore = false;
};
