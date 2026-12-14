#include "mediaitemmodel.h"

#include <QStringList>

namespace {

struct PosterImage
{
    QString type;
    QString itemId;
    QString tag;
};

// Mirrors Jellyfin's own card image choice: the item's poster/primary image
// first, then the inherited one, with backdrops and thumbs as fallbacks (see
// MediaItem::fromJson). The image type must travel with the id and tag because
// a tag only matches its own image type.
PosterImage posterImageFor(const MediaItem &item, MediaItemModel::Presentation presentation)
{
    if (presentation == MediaItemModel::Presentation::PlaylistList) {
        return {};
    }
    if ((presentation == MediaItemModel::Presentation::Latest
         || presentation == MediaItemModel::Presentation::Playlist)
        && !item.posterTag.isEmpty()) {
        return { item.posterImageType, item.posterItemId, item.posterTag };
    }
    if (!item.primaryTag.isEmpty()) {
        return { item.primaryImageType, item.primaryItemId, item.primaryTag };
    }
    return { item.posterImageType, item.posterItemId, item.posterTag };
}

} // namespace

MediaItemModel::MediaItemModel(Presentation presentation, QObject *parent)
    : QAbstractListModel(parent)
    , m_presentation(presentation)
{
}

int MediaItemModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_items.size();
}

QVariant MediaItemModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_items.size()) {
        return QVariant();
    }

    const MediaItem &item = m_items.at(index.row());
    switch (role) {
    case ItemIdRole:
        return item.id;
    case PlaylistItemIdRole:
        return item.playlistItemId;
    case TitleRole:
        if (m_presentation == Presentation::Episode) {
            return item.name;
        }
        if (m_presentation == Presentation::NextUp && !item.seriesName.isEmpty()) {
            return item.seriesName;
        }
        if (m_presentation == Presentation::Latest && item.isEpisode()
            && !item.seriesName.isEmpty()) {
            return item.seriesName;
        }
        return item.name;
    case SubtitleRole: {
        if (m_presentation == Presentation::PlaylistList) {
            return item.childCount == 1
                ? tr("1 item")
                : tr("%1 items").arg(item.childCount);
        }
        if (m_presentation == Presentation::Playlist && item.isEpisode()) {
            QStringList parts;
            const QString episode = item.seasonEpisodeLabel();
            if (!episode.isEmpty()) {
                parts.append(episode);
            }
            const QString runtime = item.runtimeLabel();
            if (!runtime.isEmpty()) {
                parts.append(runtime);
            }
            return parts.join(QStringLiteral(" · "));
        }
        if (m_presentation == Presentation::Episode) {
            QStringList parts;
            const QString episode = item.seasonEpisodeLabel();
            if (!episode.isEmpty()) {
                parts.append(episode);
            }
            const QString runtime = item.runtimeLabel();
            if (!runtime.isEmpty()) {
                parts.append(runtime);
            }
            return parts.join(QStringLiteral(" · "));
        }
        if (m_presentation == Presentation::NextUp) {
            const QString episode = item.seasonEpisodeLabel();
            return episode.isEmpty() ? item.yearLabel() : episode;
        }
        if (m_presentation == Presentation::ContinueWatching) {
            const QString remaining = item.remainingLabel();
            if (!remaining.isEmpty()) {
                if (item.isEpisode()) {
                    QStringList parts;
                    if (!item.seriesName.isEmpty()) {
                        parts.append(item.seriesName);
                    }
                    const QString episode = item.seasonEpisodeLabel();
                    if (!episode.isEmpty()) {
                        parts.append(episode);
                    }
                    parts.append(remaining);
                    return parts.join(QStringLiteral(" · "));
                }
                return remaining;
            }
            if (item.isEpisode()) {
                QStringList parts;
                if (!item.seriesName.isEmpty()) {
                    parts.append(item.seriesName);
                }
                const QString episode = item.seasonEpisodeLabel();
                if (!episode.isEmpty()) {
                    parts.append(episode);
                }
                if (!parts.isEmpty()) {
                    return parts.join(QStringLiteral(" · "));
                }
            }
            return item.yearLabel();
        }
        return item.yearLabel();
    }
    case YearRole:
        return item.yearLabel();
    case ImageItemIdRole:
        return posterImageFor(item, m_presentation).itemId;
    case ImageTagRole:
        return posterImageFor(item, m_presentation).tag;
    case ImageTypeRole: {
        const QString type = posterImageFor(item, m_presentation).type;
        return type.isEmpty() ? QStringLiteral("Primary") : type;
    }
    case ProgressRole:
        return (m_presentation == Presentation::ContinueWatching
                || m_presentation == Presentation::Episode)
            ? item.playedPercentage / 100.0
            : 0.0;
    case ShowProgressRole:
        return (m_presentation == Presentation::ContinueWatching
                || m_presentation == Presentation::Episode)
            && item.playedPercentage > 0.0 && item.playedPercentage < 100.0;
    case IsEpisodeRole:
        return item.isEpisode();
    case MediaTypeRole:
        return item.type;
    case PlayedRole:
        return item.played;
    case OverviewRole:
        return item.overview;
    case PositionTicksRole:
        return item.positionTicks;
    case RuntimeRole:
        return item.runtimeLabel();
    default:
        return QVariant();
    }
}

QHash<int, QByteArray> MediaItemModel::roleNames() const
{
    return {
        { ItemIdRole, "itemId" },
        { PlaylistItemIdRole, "playlistItemId" },
        { TitleRole, "title" },
        { SubtitleRole, "subtitle" },
        { YearRole, "year" },
        { ImageItemIdRole, "imageItemId" },
        { ImageTagRole, "imageTag" },
        { ImageTypeRole, "imageType" },
        { ProgressRole, "progress" },
        { ShowProgressRole, "showProgress" },
        { IsEpisodeRole, "isEpisode" },
        { MediaTypeRole, "mediaType" },
        { PlayedRole, "played" },
        { OverviewRole, "overview" },
        { PositionTicksRole, "positionTicks" },
        { RuntimeRole, "runtime" },
    };
}

int MediaItemModel::count() const
{
    return m_items.size();
}

bool MediaItemModel::isLoading() const
{
    return m_loading;
}

void MediaItemModel::setLoading(bool loading)
{
    if (m_loading == loading) {
        return;
    }
    m_loading = loading;
    emit loadingChanged();
}

void MediaItemModel::setItems(const QVector<MediaItem> &items)
{
    beginResetModel();
    m_items = items;
    endResetModel();
    emit countChanged();
}

void MediaItemModel::appendItems(const QVector<MediaItem> &items)
{
    if (items.isEmpty()) {
        return;
    }
    const int first = m_items.size();
    beginInsertRows(QModelIndex(), first, first + items.size() - 1);
    m_items.append(items);
    endInsertRows();
    emit countChanged();
}

void MediaItemModel::clear()
{
    setItems({});
}

const QVector<MediaItem> &MediaItemModel::items() const
{
    return m_items;
}

QString MediaItemModel::itemIdAt(int row) const
{
    if (row < 0 || row >= m_items.size()) {
        return QString();
    }
    return m_items.at(row).id;
}

int MediaItemModel::indexOfItemId(const QString &itemId) const
{
    if (itemId.isEmpty()) {
        return -1;
    }
    for (int i = 0; i < m_items.size(); ++i) {
        if (m_items.at(i).id == itemId) {
            return i;
        }
    }
    return -1;
}

qint64 MediaItemModel::positionTicksAt(int row) const
{
    if (row < 0 || row >= m_items.size()) {
        return 0;
    }
    return m_items.at(row).positionTicks;
}
