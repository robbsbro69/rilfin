#include "latestrowsmodel.h"

#include "mediaitemmodel.h"

#include <utility>

LatestRowsModel::LatestRowsModel(QObject *parent)
    : QAbstractListModel(parent)
{
}

int LatestRowsModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_rows.size();
}

QVariant LatestRowsModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_rows.size()) {
        return QVariant();
    }

    const Row &row = m_rows.at(index.row());
    switch (role) {
    case LibraryIdRole:
        return row.libraryId;
    case LibraryNameRole:
        return row.libraryName;
    case ItemsModelRole:
        return QVariant::fromValue<QObject *>(row.model);
    default:
        return QVariant();
    }
}

QHash<int, QByteArray> LatestRowsModel::roleNames() const
{
    return {
        { LibraryIdRole, "libraryId" },
        { LibraryNameRole, "libraryName" },
        { ItemsModelRole, "itemsModel" },
    };
}

MediaItemModel *LatestRowsModel::addRow(const QString &libraryId, const QString &libraryName)
{
    const int row = m_rows.size();
    beginInsertRows(QModelIndex(), row, row);

    auto *model = new MediaItemModel(MediaItemModel::Presentation::Latest, this);
    model->setLoading(true);
    m_rows.append({ libraryId, libraryName, model });

    endInsertRows();
    return model;
}

void LatestRowsModel::clear()
{
    if (m_rows.isEmpty()) {
        return;
    }

    beginResetModel();
    for (const Row &row : std::as_const(m_rows)) {
        delete row.model;
    }
    m_rows.clear();
    endResetModel();
}

int LatestRowsModel::indexOfLibrary(const QString &libraryId) const
{
    for (int i = 0; i < m_rows.size(); ++i) {
        if (m_rows.at(i).libraryId == libraryId) {
            return i;
        }
    }
    return -1;
}

MediaItemModel *LatestRowsModel::modelAt(int row) const
{
    if (row < 0 || row >= m_rows.size()) {
        return nullptr;
    }
    return m_rows.at(row).model;
}
