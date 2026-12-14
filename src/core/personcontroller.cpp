#include "personcontroller.h"

#include "apiclient.h"
#include "configstore.h"
#include "models/mediaitem.h"

#include <QDate>
#include <QJsonArray>
#include <QJsonObject>
#include <QLocale>
#include <QUrlQuery>

namespace {

QString apiError(const ApiClient::Response &response, const QString &fallback)
{
    switch (response.error) {
    case ApiClient::Error::Network:
    case ApiClient::Error::Timeout:
        return QStringLiteral("Can't reach the Jellyfin server.");
    case ApiClient::Error::Unauthorized:
        return QStringLiteral("Your session expired. Sign in again.");
    case ApiClient::Error::NotFound:
        return QStringLiteral("This person is no longer available.");
    case ApiClient::Error::InvalidResponse:
        return QStringLiteral("The server sent an unexpected response.");
    case ApiClient::Error::Server:
    case ApiClient::Error::None:
        break;
    }
    return response.message.isEmpty() ? fallback : response.message;
}

QString dateLabel(const QString &value)
{
    if (value.isEmpty()) {
        return QString();
    }
    const QDate date = QDate::fromString(value.left(10), Qt::ISODate);
    if (!date.isValid()) {
        return value;
    }
    return QLocale::c().toString(date, QStringLiteral("d MMM yyyy"));
}

} // namespace

PersonController::PersonController(ConfigStore *config, ApiClient *api, QObject *parent)
    : QObject(parent)
    , m_config(config)
    , m_api(api)
{
    Q_ASSERT(m_config);
    Q_ASSERT(m_api);
}

QVariantMap PersonController::person() const
{
    return m_person;
}

MediaItemModel *PersonController::titles()
{
    return &m_titles;
}

bool PersonController::isLoading() const
{
    return m_loading;
}

QString PersonController::errorMessage() const
{
    return m_errorMessage;
}

void PersonController::load(const QString &personId)
{
    if (personId.isEmpty()) {
        clear();
        return;
    }

    const int generation = ++m_generation;
    m_personId = personId;
    m_person.clear();
    m_titles.clear();
    m_titles.setLoading(true);
    setError(QString());
    setLoading(true);
    emit personChanged();

    QUrlQuery query;
    query.addQueryItem(QStringLiteral("userId"), m_config->userId());
    query.addQueryItem(
        QStringLiteral("fields"),
        QStringLiteral("Overview,PremiereDate,EndDate,ProductionYear,ImageTags,ProviderIds,"
                       "ProductionLocations,Studios,Type,Name"));

    m_api->get(QStringLiteral("/Items/") + personId, query,
               [this, generation, personId](const ApiClient::Response &response) {
                   if (generation != m_generation) {
                       return;
                   }
                   if (!response.ok()) {
                       setError(apiError(response,
                                         QStringLiteral("Couldn't load this person.")));
                       m_titles.setLoading(false);
                       setLoading(false);
                       emit loaded();
                       return;
                   }

                   const QJsonObject object = response.json.object();
                   const QJsonObject imageTags =
                       object.value(QStringLiteral("ImageTags")).toObject();
                   QStringList places;
                   for (const QJsonValue &value :
                        object.value(QStringLiteral("ProductionLocations")).toArray()) {
                       if (!value.toString().isEmpty()) {
                           places.append(value.toString());
                       }
                   }

                   QVariantMap person;
                   person.insert(QStringLiteral("id"), personId);
                   person.insert(QStringLiteral("name"),
                                 object.value(QStringLiteral("Name")).toString());
                   person.insert(QStringLiteral("overview"),
                                 object.value(QStringLiteral("Overview")).toString());
                   person.insert(QStringLiteral("imageItemId"), personId);
                   person.insert(QStringLiteral("imageTag"),
                                 imageTags.value(QStringLiteral("Primary")).toString());
                   person.insert(QStringLiteral("birthDate"),
                                 dateLabel(object.value(QStringLiteral("PremiereDate"))
                                               .toString()));
                   person.insert(QStringLiteral("deathDate"),
                                 dateLabel(object.value(QStringLiteral("EndDate")).toString()));
                   person.insert(QStringLiteral("birthPlace"),
                                 places.join(QStringLiteral(", ")));
                   person.insert(QStringLiteral("type"),
                                 object.value(QStringLiteral("Type")).toString());
                   m_person = person;
                   emit personChanged();

                   fetchTitles(generation, personId);
               });
}

void PersonController::fetchTitles(int generation, const QString &personId)
{
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("userId"), m_config->userId());
    query.addQueryItem(QStringLiteral("personIds"), personId);
    query.addQueryItem(QStringLiteral("recursive"), QStringLiteral("true"));
    query.addQueryItem(QStringLiteral("includeItemTypes"),
                       QStringLiteral("Movie,Series,Episode,Video,MusicVideo"));
    query.addQueryItem(QStringLiteral("sortBy"), QStringLiteral("SortName"));
    query.addQueryItem(QStringLiteral("sortOrder"), QStringLiteral("Ascending"));
    query.addQueryItem(QStringLiteral("limit"), QStringLiteral("60"));
    query.addQueryItem(QStringLiteral("enableUserData"), QStringLiteral("true"));
    query.addQueryItem(QStringLiteral("enableImages"), QStringLiteral("true"));
    query.addQueryItem(QStringLiteral("enableImageTypes"), QStringLiteral("Primary,Backdrop"));
    query.addQueryItem(QStringLiteral("fields"), fieldsForItems());

    m_api->get(QStringLiteral("/Items"), query,
               [this, generation](const ApiClient::Response &response) {
                   if (generation != m_generation) {
                       return;
                   }
                   QVector<MediaItem> items;
                   if (response.ok()) {
                       for (const QJsonValue &value :
                            response.json.object().value(QStringLiteral("Items")).toArray()) {
                           const MediaItem item = MediaItem::fromJson(value.toObject());
                           if (!item.id.isEmpty()) {
                               items.append(item);
                           }
                       }
                   }
                   m_titles.setItems(items);
                   m_titles.setLoading(false);
                   setLoading(false);
                   emit loaded();
               });
}

void PersonController::clear()
{
    ++m_generation;
    m_personId.clear();
    m_person.clear();
    m_titles.clear();
    m_titles.setLoading(false);
    setError(QString());
    setLoading(false);
    emit personChanged();
}

void PersonController::refresh()
{
    if (!m_personId.isEmpty()) {
        load(m_personId);
    }
}

void PersonController::setLoading(bool loading)
{
    if (m_loading == loading) {
        return;
    }
    m_loading = loading;
    emit loadingChanged();
}

void PersonController::setError(const QString &errorMessage)
{
    if (m_errorMessage == errorMessage) {
        return;
    }
    m_errorMessage = errorMessage;
    emit errorMessageChanged();
}

QString PersonController::fieldsForItems()
{
    return QStringLiteral(
        "Overview,ProductionYear,PremiereDate,EndDate,RunTimeTicks,OfficialRating,"
        "CommunityRating,ImageTags,BackdropImageTags,ParentBackdropImageTags,"
        "ParentBackdropItemId,ParentLogoImageTag,ParentLogoItemId,ParentPrimaryImageItemId,"
        "ParentPrimaryImageTag,ParentThumbImageTag,ParentThumbItemId,SeriesPrimaryImageTag,"
        "SeriesId,SeriesName,IndexNumber,ParentIndexNumber,UserData,Type,CollectionType,"
        "Genres");
}
