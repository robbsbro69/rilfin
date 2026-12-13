#pragma once

#include "models/latestrowsmodel.h"
#include "models/mediaitemmodel.h"

#include <QObject>
#include <QHash>
#include <QVariantList>
#include <QVariantMap>

class ApiClient;
class ConfigStore;
class QJsonArray;

class HomeController : public QObject
{
    Q_OBJECT
    Q_PROPERTY(MediaItemModel *continueWatching READ continueWatching CONSTANT)
    Q_PROPERTY(MediaItemModel *nextUp READ nextUp CONSTANT)
    Q_PROPERTY(MediaItemModel *favorites READ favorites CONSTANT)
    Q_PROPERTY(LatestRowsModel *latestRows READ latestRows CONSTANT)
    Q_PROPERTY(QVariantList libraries READ libraries NOTIFY librariesChanged)
    Q_PROPERTY(QVariantList allLibraries READ allLibraries NOTIFY allLibrariesChanged)
    Q_PROPERTY(QVariantMap libraryIcons READ libraryIconsMap NOTIFY libraryIconsChanged)
    Q_PROPERTY(QStringList hiddenLibraryIds READ hiddenLibraryIds NOTIFY librariesChanged)
    Q_PROPERTY(QVariantMap hero READ hero NOTIFY heroChanged)
    Q_PROPERTY(QVariantList heroItems READ heroItems NOTIFY heroChanged)
    Q_PROPERTY(bool loading READ isLoading NOTIFY loadingChanged)
    Q_PROPERTY(QString errorMessage READ errorMessage NOTIFY errorMessageChanged)
    Q_PROPERTY(int revision READ revision NOTIFY revisionChanged)
    Q_PROPERTY(qint64 loadedAtMs READ loadedAtMs NOTIFY revisionChanged)

public:
    explicit HomeController(ConfigStore *config, ApiClient *api, QObject *parent = nullptr);

    MediaItemModel *continueWatching();
    MediaItemModel *nextUp();
    MediaItemModel *favorites();
    LatestRowsModel *latestRows();
    QVariantList libraries() const;
    QVariantList allLibraries() const;
    QVariantMap libraryIconsMap() const;
    QStringList hiddenLibraryIds() const;
    QVariantMap hero() const;
    QVariantList heroItems() const;
    bool isLoading() const;
    QString errorMessage() const;
    int revision() const;
    qint64 loadedAtMs() const;

    void loadForUser(const QString &userId);
    void clear();

    Q_INVOKABLE void refresh();
    Q_INVOKABLE void refreshQuietly();
    Q_INVOKABLE void refreshFavorites();
    Q_INVOKABLE void setLibraryHidden(const QString &libraryId, bool hidden);
    Q_INVOKABLE void moveLibrary(const QString &libraryId, int delta);
    Q_INVOKABLE void setLibraryIcon(const QString &libraryId, const QString &iconName);

signals:
    void librariesChanged();
    void allLibrariesChanged();
    void libraryIconsChanged();
    void heroChanged();
    void loadingChanged();
    void errorMessageChanged();
    void revisionChanged();
    void loaded();

private:
    void loadInternal(const QString &userId, bool retain);
    void beginRequest();
    void endRequest();
    void setLoading(bool loading);
    void setError(const QString &errorMessage);
    void setHeroMap(const QVariantMap &hero);
    void rebuildHeroItems();
    void fetchFavorites(int generation, const QString &userId, bool partOfLoad);
    void fetchLatest(int generation, const QString &libraryId, const QString &libraryName);
    void resolveLibraryMeta(int generation, const QString &libraryId,
                            const QString &collectionType);
    void updateLibraryMeta(const QString &libraryId, const QString &key,
                           const QVariant &value);
    void applyLibraryPreferences();
    static QString iconForLibrary(const QString &collectionType, const QString &name);

    static QVector<MediaItem> parseItems(const QJsonArray &array);
    static QVariantMap heroFromItem(const MediaItem &item);
    static QString fieldsForItems();

    ConfigStore *m_config = nullptr;
    ApiClient *m_api = nullptr;

    MediaItemModel m_continueWatching{ MediaItemModel::Presentation::ContinueWatching };
    MediaItemModel m_nextUp{ MediaItemModel::Presentation::NextUp };
    MediaItemModel m_favorites{ MediaItemModel::Presentation::Latest };
    LatestRowsModel m_latestRows;

    QVariantList m_libraries;
    QVariantList m_allLibraries;
    QHash<QString, QString> m_libraryIcons;
    QVariantMap m_hero;
    QVariantList m_heroItems;
    QString m_userId;
    QString m_errorMessage;
    bool m_loading = false;
    int m_revision = 0;
    qint64 m_loadedAtMs = 0;
    int m_pendingRequests = 0;
    int m_latestPending = 0;
    int m_generation = 0;
};
