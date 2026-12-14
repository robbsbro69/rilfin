#include "mpriscontroller.h"

#include "core/apiclient.h"
#include "core/configstore.h"
#include "core/paths.h"
#include "core/playbackcontroller.h"

#include <QDBusAbstractAdaptor>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusObjectPath>
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QSaveFile>
#include <QUrl>
#include <QUrlQuery>

namespace {

constexpr double microsecondsPerSecond = 1000000.0;

QString serviceName()
{
    if (qEnvironmentVariable("RILFIN_TEST_CONTROL") == QStringLiteral("1")) {
        return QStringLiteral("org.mpris.MediaPlayer2.rilfin.test.p%1")
            .arg(QCoreApplication::applicationPid());
    }
    // Flatpak's session bus policy only lets an app own
    // org.mpris.MediaPlayer2.<FLATPAK_ID>. Using that name inside the sandbox
    // keeps media keys and desktop media controls working without an extra
    // --own-name permission. Native installs keep the short name.
    const QString flatpakId = qEnvironmentVariable("FLATPAK_ID").trimmed();
    if (!flatpakId.isEmpty()) {
        return QStringLiteral("org.mpris.MediaPlayer2.") + flatpakId;
    }
    return QStringLiteral("org.mpris.MediaPlayer2.rilfin");
}

QString artworkCacheDirectory()
{
    return QDir(Paths::cacheHome()).filePath(QStringLiteral("rilfin/mpris"));
}

QUrl imageUrl(const QString &serverUrl,
              const QString &itemId,
              const QString &imageType,
              const QString &tag)
{
    QUrl url(serverUrl);
    QString basePath = url.path();
    while (basePath.endsWith('/')) {
        basePath.chop(1);
    }
    url.setPath(basePath
                + QStringLiteral("/Items/%1/Images/%2/0").arg(itemId, imageType));
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("fillWidth"), QStringLiteral("512"));
    query.addQueryItem(QStringLiteral("fillHeight"), QStringLiteral("512"));
    query.addQueryItem(QStringLiteral("quality"), QStringLiteral("90"));
    if (!tag.isEmpty()) {
        query.addQueryItem(QStringLiteral("tag"), tag);
    }
    url.setQuery(query);
    return url;
}

} // namespace

class MprisRootAdaptor : public QDBusAbstractAdaptor
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.mpris.MediaPlayer2")
    Q_PROPERTY(QString Identity READ identity CONSTANT)
    Q_PROPERTY(QString DesktopEntry READ desktopEntry CONSTANT)
    Q_PROPERTY(bool CanQuit READ canQuit CONSTANT)
    Q_PROPERTY(bool CanRaise READ canRaise CONSTANT)
    Q_PROPERTY(bool HasTrackList READ hasTrackList CONSTANT)
    Q_PROPERTY(QStringList SupportedUriSchemes READ supportedUriSchemes CONSTANT)
    Q_PROPERTY(QStringList SupportedMimeTypes READ supportedMimeTypes CONSTANT)

public:
    explicit MprisRootAdaptor(MprisController *controller)
        : QDBusAbstractAdaptor(controller)
    {
    }

    QString identity() const { return QStringLiteral("Rilfin"); }
    QString desktopEntry() const { return QStringLiteral("rilfin"); }
    bool canQuit() const { return false; }
    bool canRaise() const { return false; }
    bool hasTrackList() const { return false; }
    QStringList supportedUriSchemes() const { return {}; }
    QStringList supportedMimeTypes() const { return {}; }

public Q_SLOTS:
    void Raise() {}
    void Quit() {}
};

class MprisPlayerAdaptor : public QDBusAbstractAdaptor
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.mpris.MediaPlayer2.Player")
    Q_PROPERTY(QString PlaybackStatus READ playbackStatus)
    Q_PROPERTY(QString LoopStatus READ loopStatus WRITE setLoopStatus)
    Q_PROPERTY(double Rate READ rate)
    Q_PROPERTY(bool Shuffle READ shuffle WRITE setShuffle)
    Q_PROPERTY(QVariantMap Metadata READ metadata)
    Q_PROPERTY(double Volume READ volume WRITE setVolume)
    Q_PROPERTY(qlonglong Position READ position)
    Q_PROPERTY(double MinimumRate READ minimumRate)
    Q_PROPERTY(double MaximumRate READ maximumRate)
    Q_PROPERTY(bool CanGoNext READ canGoNext)
    Q_PROPERTY(bool CanGoPrevious READ canGoPrevious)
    Q_PROPERTY(bool CanPlay READ canPlay)
    Q_PROPERTY(bool CanPause READ canPause)
    Q_PROPERTY(bool CanSeek READ canSeek)
    Q_PROPERTY(bool CanControl READ canControl)

public:
    explicit MprisPlayerAdaptor(MprisController *controller)
        : QDBusAbstractAdaptor(controller)
        , m_controller(controller)
    {
    }

    QString playbackStatus() const { return m_controller->playbackStatus(); }
    QString loopStatus() const { return m_controller->loopStatus(); }
    void setLoopStatus(const QString &status) { m_controller->setLoopStatus(status); }
    double rate() const { return 1.0; }
    bool shuffle() const { return m_controller->shuffle(); }
    void setShuffle(bool shuffle) { m_controller->setShuffle(shuffle); }
    QVariantMap metadata() const { return m_controller->metadata(); }
    double volume() const { return m_controller->volume(); }
    void setVolume(double value) { m_controller->setVolume(value); }
    qlonglong position() const { return m_controller->positionMicros(); }
    double minimumRate() const { return 1.0; }
    double maximumRate() const { return 1.0; }
    bool canGoNext() const { return m_controller->canGoNext(); }
    bool canGoPrevious() const { return m_controller->canGoPrevious(); }
    bool canPlay() const { return m_controller->canPlay(); }
    bool canPause() const { return m_controller->canPause(); }
    bool canSeek() const { return m_controller->canSeek(); }
    bool canControl() const { return true; }

public Q_SLOTS:
    void Next() { m_controller->next(); }
    void Previous() { m_controller->previous(); }
    void Pause() { m_controller->pause(); }
    void PlayPause() { m_controller->playPause(); }
    void Stop() { m_controller->stop(); }
    void Play() { m_controller->play(); }
    void Seek(qlonglong offset) { m_controller->seek(offset); }
    void SetPosition(const QDBusObjectPath &trackId, qlonglong position)
    {
        m_controller->setPosition(trackId.path(), position);
    }
    void OpenUri(const QString &) {}

private:
    MprisController *m_controller = nullptr;
};

MprisController::MprisController(ConfigStore *config,
                                 PlaybackController *player,
                                 QObject *parent)
    : QObject(parent)
    , m_config(config)
    , m_player(player)
    , m_network(new QNetworkAccessManager(this))
{
    Q_ASSERT(m_config);
    Q_ASSERT(m_player);

    connect(m_config, &ConfigStore::showInMediaControlsChanged,
            this, &MprisController::updateRegistration);
    connect(m_player, &PlaybackController::activeChanged, this, [this] {
        notifyPropertiesChanged({ QStringLiteral("PlaybackStatus"),
                                  QStringLiteral("Metadata"),
                                  QStringLiteral("CanSeek"),
                                  QStringLiteral("CanGoNext") });
        refreshArtwork();
    });
    connect(m_player, &PlaybackController::pausedChanged, this, [this] {
        notifyPropertiesChanged({ QStringLiteral("PlaybackStatus") });
    });
    connect(m_player, &PlaybackController::metadataChanged, this, [this] {
        notifyPropertiesChanged({ QStringLiteral("Metadata") });
        refreshArtwork();
    });
    connect(m_player, &PlaybackController::durationChanged, this, [this] {
        notifyPropertiesChanged({ QStringLiteral("Metadata"),
                                  QStringLiteral("CanSeek") });
    });
    connect(m_player, &PlaybackController::volumeChanged, this, [this] {
        notifyPropertiesChanged({ QStringLiteral("Volume") });
    });
    connect(m_player, &PlaybackController::queueModeChanged, this, [this] {
        notifyPropertiesChanged({ QStringLiteral("LoopStatus"),
                                  QStringLiteral("Shuffle"),
                                  QStringLiteral("CanGoNext"),
                                  QStringLiteral("CanGoPrevious") });
    });

    updateRegistration();
}

QString MprisController::playbackStatus() const
{
    if (!m_player->isActive()) {
        return QStringLiteral("Stopped");
    }
    return m_player->isPaused() ? QStringLiteral("Paused") : QStringLiteral("Playing");
}

QString MprisController::loopStatus() const
{
    const QString mode = m_player->repeatMode();
    if (mode == QStringLiteral("one")) {
        return QStringLiteral("Track");
    }
    if (mode == QStringLiteral("all")) {
        return QStringLiteral("Playlist");
    }
    return QStringLiteral("None");
}

bool MprisController::shuffle() const
{
    return m_player->shuffleEnabled();
}

QString MprisController::trackPath() const
{
    const QString id = m_player->itemId();
    if (id.isEmpty()) {
        return QString();
    }
    return QStringLiteral("/org/rilfin/track/") + id;
}

QVariantMap MprisController::metadata() const
{
    QVariantMap map;
    if (!m_player->isActive() || m_player->itemId().isEmpty()) {
        return map;
    }

    map.insert(QStringLiteral("mpris:trackid"),
               QVariant::fromValue(QDBusObjectPath(trackPath())));
    map.insert(QStringLiteral("mpris:length"),
               static_cast<qlonglong>(m_player->duration() * microsecondsPerSecond));
    if (!m_artUrl.isEmpty()) {
        map.insert(QStringLiteral("mpris:artUrl"), m_artUrl);
    }
    map.insert(QStringLiteral("xesam:title"), m_player->title());
    const QString subtitle = m_player->subtitle();
    if (!subtitle.isEmpty()) {
        map.insert(QStringLiteral("xesam:artist"), QStringList{ subtitle });
        map.insert(QStringLiteral("xesam:album"), subtitle);
    }
    return map;
}

qlonglong MprisController::positionMicros() const
{
    return static_cast<qlonglong>(qMax(0.0, m_player->position()) * microsecondsPerSecond);
}

double MprisController::volume() const
{
    return qBound(0.0, m_player->volume() / 100.0, 1.0);
}

bool MprisController::canGoNext() const
{
    return m_player->isActive() && m_player->itemId() != QString();
}

bool MprisController::canGoPrevious() const
{
    return false;
}

bool MprisController::canSeek() const
{
    return m_player->isActive() && m_player->duration() > 0.0;
}

bool MprisController::canPlay() const
{
    return m_player->isActive();
}

bool MprisController::canPause() const
{
    return m_player->isActive();
}

void MprisController::playPause()
{
    if (m_player->isActive()) {
        m_player->togglePause();
    }
}

void MprisController::play()
{
    if (m_player->isActive() && m_player->isPaused()) {
        m_player->togglePause();
    }
}

void MprisController::pause()
{
    if (m_player->isActive() && !m_player->isPaused()) {
        m_player->togglePause();
    }
}

void MprisController::stop()
{
    if (m_player->isActive()) {
        m_player->stop();
    }
}

void MprisController::next()
{
    if (m_player->isActive()) {
        m_player->playNext();
    }
}

void MprisController::previous()
{
}

void MprisController::seek(qlonglong offset)
{
    if (!m_player->isActive()) {
        return;
    }
    m_player->seekBy(static_cast<double>(offset) / microsecondsPerSecond);
    sendSeeked();
}

void MprisController::setPosition(const QString &trackPath, qlonglong position)
{
    if (!m_player->isActive() || trackPath != this->trackPath()) {
        return;
    }
    m_player->seekTo(static_cast<double>(position) / microsecondsPerSecond);
    sendSeeked();
}

void MprisController::setVolume(double volume)
{
    m_player->setVolume(qRound(qBound(0.0, volume, 1.0) * 100.0));
}

void MprisController::setLoopStatus(const QString &status)
{
    if (status == QStringLiteral("Track")) {
        m_player->setRepeatMode(QStringLiteral("one"));
    } else if (status == QStringLiteral("Playlist")) {
        m_player->setRepeatMode(QStringLiteral("all"));
    } else {
        m_player->setRepeatMode(QStringLiteral("off"));
    }
}

void MprisController::setShuffle(bool shuffle)
{
    if (m_player->shuffleEnabled() != shuffle) {
        m_player->toggleShuffle();
    }
}

void MprisController::notifyPropertiesChanged(const QStringList &names)
{
    if (!m_registered) {
        return;
    }
    QVariantMap changed;
    for (const QString &name : names) {
        if (name == QStringLiteral("PlaybackStatus")) {
            changed.insert(name, playbackStatus());
        } else if (name == QStringLiteral("Metadata")) {
            changed.insert(name, metadata());
        } else if (name == QStringLiteral("CanSeek")) {
            changed.insert(name, canSeek());
        } else if (name == QStringLiteral("CanGoNext")) {
            changed.insert(name, canGoNext());
        } else if (name == QStringLiteral("Volume")) {
            changed.insert(name, volume());
        }
    }
    if (changed.isEmpty()) {
        return;
    }
    QDBusMessage message = QDBusMessage::createSignal(
        QStringLiteral("/org/mpris/MediaPlayer2"),
        QStringLiteral("org.freedesktop.DBus.Properties"),
        QStringLiteral("PropertiesChanged"));
    message << QStringLiteral("org.mpris.MediaPlayer2.Player") << changed << QStringList();
    QDBusConnection::sessionBus().send(message);
}

void MprisController::sendSeeked()
{
    if (!m_registered) {
        return;
    }
    QDBusMessage message = QDBusMessage::createSignal(
        QStringLiteral("/org/mpris/MediaPlayer2"),
        QStringLiteral("org.mpris.MediaPlayer2.Player"),
        QStringLiteral("Seeked"));
    message << QVariant::fromValue<qlonglong>(positionMicros());
    QDBusConnection::sessionBus().send(message);
}

void MprisController::updateRegistration()
{
    const bool wanted = m_config->showInMediaControls();
    if (wanted == m_registered) {
        return;
    }

    QDBusConnection bus = QDBusConnection::sessionBus();
    if (!bus.isConnected()) {
        return;
    }

    if (wanted) {
        if (!m_rootAdaptor) {
            m_rootAdaptor = new MprisRootAdaptor(this);
        }
        if (!m_playerAdaptor) {
            m_playerAdaptor = new MprisPlayerAdaptor(this);
        }
        if (!bus.registerObject(QStringLiteral("/org/mpris/MediaPlayer2"), this,
                                QDBusConnection::ExportAdaptors)) {
            return;
        }
        if (!bus.registerService(serviceName())) {
            bus.unregisterObject(QStringLiteral("/org/mpris/MediaPlayer2"));
            return;
        }
        m_registered = true;
    } else {
        bus.unregisterService(serviceName());
        bus.unregisterObject(QStringLiteral("/org/mpris/MediaPlayer2"));
        m_registered = false;
    }
}

void MprisController::refreshArtwork()
{
    const quint64 generation = ++m_artGeneration;

    if (!m_player->isActive() || m_player->artworkItemId().isEmpty()
        || m_player->artworkTag().isEmpty()) {
        m_artKey.clear();
        if (!m_artUrl.isEmpty()) {
            m_artUrl.clear();
            notifyPropertiesChanged({ QStringLiteral("Metadata") });
        }
        return;
    }

    const QString key = QStringLiteral("%1|%2|%3")
                            .arg(m_player->artworkItemId(), m_player->artworkTag(),
                                 m_player->artworkImageType());
    if (key == m_artKey) {
        return;
    }
    m_artKey = key;
    m_artUrl.clear();

    const QByteArray hash = QCryptographicHash::hash(key.toUtf8(),
                                                     QCryptographicHash::Sha1).toHex();
    const QString directory = artworkCacheDirectory();
    const QString path = QDir(directory).filePath(QString::fromLatin1(hash)
                                                  + QStringLiteral(".img"));
    if (QFileInfo(path).size() > 0) {
        m_artUrl = QUrl::fromLocalFile(path).toString();
        notifyPropertiesChanged({ QStringLiteral("Metadata") });
        return;
    }

    if (m_artReply) {
        m_artReply->abort();
        m_artReply = nullptr;
    }
    QDir().mkpath(directory);

    QNetworkRequest request(imageUrl(m_config->serverUrl(), m_player->artworkItemId(),
                                     m_player->artworkImageType(),
                                     m_player->artworkTag()));
    request.setRawHeader("Authorization",
                         ApiClient::makeAuthorizationHeader(m_config->deviceId(),
                                                            m_config->accessToken(),
                                                            QStringLiteral(RILFIN_VERSION)));
    request.setRawHeader("Accept", "image/*");
    request.setTransferTimeout(15000);

    QNetworkReply *reply = m_network->get(request);
    m_artReply = reply;
    connect(reply, &QNetworkReply::finished, this,
            [this, reply, generation, path] {
                reply->deleteLater();
                if (m_artReply == reply) {
                    m_artReply = nullptr;
                }
                if (generation != m_artGeneration || reply->error() != QNetworkReply::NoError) {
                    return;
                }
                const QByteArray data = reply->readAll();
                if (data.isEmpty()) {
                    return;
                }
                QSaveFile file(path);
                if (!file.open(QIODevice::WriteOnly)
                    || file.write(data) != data.size()
                    || !file.commit()) {
                    file.cancelWriting();
                    return;
                }
                m_artUrl = QUrl::fromLocalFile(path).toString();
                notifyPropertiesChanged({ QStringLiteral("Metadata") });
            });
}

#include "mpriscontroller.moc"
