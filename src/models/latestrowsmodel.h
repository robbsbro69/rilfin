#pragma once

#include <QAbstractListModel>
#include <QPair>
#include <QVector>

class MediaItemModel;

class LatestRowsModel : public QAbstractListModel
{
    Q_OBJECT

public:
    enum Role {
        LibraryIdRole = Qt::UserRole + 1,
        LibraryNameRole,
        ItemsModelRole,
    };

    explicit LatestRowsModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    MediaItemModel *addRow(const QString &libraryId, const QString &libraryName);
    void syncLibraries(const QVector<QPair<QString, QString>> &libraries);
    void clear();

    Q_INVOKABLE int indexOfLibrary(const QString &libraryId) const;
    MediaItemModel *modelAt(int row) const;

private:
    struct Row
    {
        QString libraryId;
        QString libraryName;
        MediaItemModel *model = nullptr;
    };

    QVector<Row> m_rows;
};
