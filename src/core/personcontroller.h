#pragma once

#include "models/mediaitemmodel.h"

#include <QObject>
#include <QVariantMap>

class ApiClient;
class ConfigStore;
class QJsonArray;

class PersonController : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QVariantMap person READ person NOTIFY personChanged)
    Q_PROPERTY(MediaItemModel *titles READ titles CONSTANT)
    Q_PROPERTY(bool loading READ isLoading NOTIFY loadingChanged)
    Q_PROPERTY(QString errorMessage READ errorMessage NOTIFY errorMessageChanged)

public:
    explicit PersonController(ConfigStore *config, ApiClient *api, QObject *parent = nullptr);

    QVariantMap person() const;
    MediaItemModel *titles();
    bool isLoading() const;
    QString errorMessage() const;

    Q_INVOKABLE void load(const QString &personId);
    Q_INVOKABLE void clear();
    Q_INVOKABLE void refresh();

signals:
    void personChanged();
    void loadingChanged();
    void errorMessageChanged();
    void loaded();

private:
    void fetchTitles(int generation, const QString &personId);
    void setLoading(bool loading);
    void setError(const QString &errorMessage);
    static QString fieldsForItems();

    ConfigStore *m_config = nullptr;
    ApiClient *m_api = nullptr;
    MediaItemModel m_titles{ MediaItemModel::Presentation::Latest };
    QVariantMap m_person;
    QString m_personId;
    QString m_errorMessage;
    bool m_loading = false;
    int m_generation = 0;
};
