#pragma once

#include "models/mediaitemmodel.h"

#include <QObject>
#include <QString>

class ApiClient;
class ConfigStore;
class QTimer;

class SearchController : public QObject
{
    Q_OBJECT
    Q_PROPERTY(MediaItemModel *results READ results CONSTANT)
    Q_PROPERTY(QString query READ query NOTIFY queryChanged)
    Q_PROPERTY(bool loading READ isLoading NOTIFY loadingChanged)
    Q_PROPERTY(QString errorMessage READ errorMessage NOTIFY errorMessageChanged)
    Q_PROPERTY(bool searched READ hasSearched NOTIFY searchedChanged)
    Q_PROPERTY(bool empty READ isEmpty NOTIFY emptyChanged)
    Q_PROPERTY(int resultCount READ resultCount NOTIFY resultCountChanged)

public:
    explicit SearchController(ConfigStore *config, ApiClient *api, QObject *parent = nullptr);

    MediaItemModel *results();
    QString query() const;
    bool isLoading() const;
    QString errorMessage() const;
    bool hasSearched() const;
    bool isEmpty() const;
    int resultCount() const;

    Q_INVOKABLE void setQuery(const QString &query);
    Q_INVOKABLE void clear();

signals:
    void queryChanged();
    void loadingChanged();
    void errorMessageChanged();
    void searchedChanged();
    void emptyChanged();
    void resultCountChanged();
    void loaded();

private:
    void execute(int generation);
    void setLoading(bool loading);
    void setError(const QString &error);
    void setSearched(bool searched);
    void updateState();

    ConfigStore *m_config = nullptr;
    ApiClient *m_api = nullptr;
    MediaItemModel m_results{ MediaItemModel::Presentation::Library };
    QTimer *m_debounce = nullptr;
    QString m_query;
    QString m_errorMessage;
    int m_generation = 0;
    bool m_loading = false;
    bool m_searched = false;
};
