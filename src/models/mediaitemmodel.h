#pragma once

#include "mediaitem.h"

#include <QAbstractListModel>
#include <QVector>

class MediaItemModel : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY countChanged)
    Q_PROPERTY(bool loading READ isLoading WRITE setLoading NOTIFY loadingChanged)

public:
    enum class Presentation {
        ContinueWatching,
        NextUp,
        Latest,
        Library,
        Episode,
    };

    enum Role {
        ItemIdRole = Qt::UserRole + 1,
        TitleRole,
        SubtitleRole,
        YearRole,
        ImageItemIdRole,
        ImageTagRole,
        ProgressRole,
        ShowProgressRole,
        IsEpisodeRole,
        MediaTypeRole,
        PlayedRole,
        OverviewRole,
        PositionTicksRole,
        RuntimeRole,
    };

    explicit MediaItemModel(Presentation presentation, QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    int count() const;
    bool isLoading() const;
    void setLoading(bool loading);

    void setItems(const QVector<MediaItem> &items);
    void appendItems(const QVector<MediaItem> &items);
    void clear();
    const QVector<MediaItem> &items() const;
    Q_INVOKABLE QString itemIdAt(int row) const;
    Q_INVOKABLE qint64 positionTicksAt(int row) const;

signals:
    void countChanged();
    void loadingChanged();

private:
    Presentation m_presentation;
    QVector<MediaItem> m_items;
    bool m_loading = false;
};
