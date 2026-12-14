#pragma once

#include "core/apiclient.h"
#include "models/mediaitemmodel.h"

#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantList>

class ConfigStore;
class QJsonArray;

class PlaylistController : public QObject
{
    Q_OBJECT
    Q_PROPERTY(MediaItemModel *playlists READ playlists CONSTANT)
    Q_PROPERTY(MediaItemModel *entries READ entries CONSTANT)
    Q_PROPERTY(QVariantList playlistOptions READ playlistOptions NOTIFY playlistsChanged)
    Q_PROPERTY(QString playlistId READ playlistId NOTIFY playlistChanged)
    Q_PROPERTY(QString playlistName READ playlistName NOTIFY playlistChanged)
    Q_PROPERTY(bool loading READ isLoading NOTIFY loadingChanged)
    Q_PROPERTY(bool entriesLoading READ isEntriesLoading NOTIFY entriesLoadingChanged)
    Q_PROPERTY(QString errorMessage READ errorMessage NOTIFY errorMessageChanged)
    Q_PROPERTY(bool hasPlaylists READ hasPlaylists NOTIFY playlistsChanged)
    Q_PROPERTY(bool empty READ isEmpty NOTIFY entriesChanged)
    Q_PROPERTY(int revision READ revision NOTIFY revisionChanged)
    Q_PROPERTY(qint64 loadedAtMs READ loadedAtMs NOTIFY revisionChanged)

public:
    explicit PlaylistController(ConfigStore *config, ApiClient *api, QObject *parent = nullptr);

    MediaItemModel *playlists();
    MediaItemModel *entries();
    QVariantList playlistOptions() const;
    QString playlistId() const;
    QString playlistName() const;
    bool isLoading() const;
    bool isEntriesLoading() const;
    QString errorMessage() const;
    bool hasPlaylists() const;
    bool isEmpty() const;
    int revision() const;
    qint64 loadedAtMs() const;

    Q_INVOKABLE void loadForUser(const QString &userId);
    Q_INVOKABLE void refresh();
    Q_INVOKABLE void loadPlaylist(const QString &playlistId, const QString &playlistName);
    Q_INVOKABLE void reloadEntries();
    Q_INVOKABLE void createPlaylist(const QString &name);
    Q_INVOKABLE void createPlaylistWithItem(const QString &name, const QString &itemId);
    Q_INVOKABLE void deletePlaylist(const QString &playlistId);
    Q_INVOKABLE void addItemToPlaylist(const QString &playlistId, const QString &itemId);
    Q_INVOKABLE void removeEntry(int row);
    Q_INVOKABLE void moveEntry(int fromRow, int toRow);
    Q_INVOKABLE void moveEntryUp(int row);
    Q_INVOKABLE void moveEntryDown(int row);
    Q_INVOKABLE QStringList entryItemIds() const;
    Q_INVOKABLE QString playlistIdAt(int row) const;
    Q_INVOKABLE QString playlistNameAt(int row) const;
    Q_INVOKABLE QString entryPlaylistItemIdAt(int row) const;
    Q_INVOKABLE void clear();

signals:
    void playlistsChanged();
    void playlistChanged();
    void loadingChanged();
    void entriesLoadingChanged();
    void errorMessageChanged();
    void entriesChanged();
    void revisionChanged();
    void playlistsLoaded();
    void entriesLoaded();
    void created(const QString &playlistId);
    void operationFinished(bool ok, const QString &message);

private:
    void setLoading(bool loading);
    void setEntriesLoading(bool loading);
    void setError(const QString &error);
    void updateOptions();
    void bumpRevision();
    void finishMutation(bool ok, const QString &message, bool refreshEntries);
    static QString apiError(const ApiClient::Response &response, const QString &fallback);
    static QVector<MediaItem> parseItems(const QJsonArray &array);
    static QString listFields();
    static QString entryFields();

    ConfigStore *m_config = nullptr;
    ApiClient *m_api = nullptr;

    MediaItemModel m_playlists{ MediaItemModel::Presentation::PlaylistList };
    MediaItemModel m_entries{ MediaItemModel::Presentation::Playlist };

    QVariantList m_playlistOptions;
    QString m_userId;
    QString m_playlistId;
    QString m_playlistName;
    QString m_errorMessage;
    bool m_loading = false;
    bool m_entriesLoading = false;
    int m_revision = 0;
    qint64 m_loadedAtMs = 0;
    int m_listGeneration = 0;
    int m_entryGeneration = 0;
};
