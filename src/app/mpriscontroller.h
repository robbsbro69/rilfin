#pragma once

#include <QObject>
#include <QPointer>
#include <QString>
#include <QVariantMap>

class ConfigStore;
class PlaybackController;
class QNetworkAccessManager;
class QNetworkReply;
class MprisRootAdaptor;
class MprisPlayerAdaptor;

class MprisController : public QObject
{
    Q_OBJECT

public:
    explicit MprisController(ConfigStore *config,
                             PlaybackController *player,
                             QObject *parent = nullptr);

    QString playbackStatus() const;
    QString loopStatus() const;
    bool shuffle() const;
    QVariantMap metadata() const;
    QString trackPath() const;
    qlonglong positionMicros() const;
    double volume() const;
    bool canGoNext() const;
    bool canGoPrevious() const;
    bool canSeek() const;
    bool canPlay() const;
    bool canPause() const;

    void playPause();
    void play();
    void pause();
    void stop();
    void next();
    void previous();
    void seek(qlonglong offset);
    void setPosition(const QString &trackPath, qlonglong position);
    void setVolume(double volume);
    void setLoopStatus(const QString &status);
    void setShuffle(bool shuffle);

    void notifyPropertiesChanged(const QStringList &names);

private:
    void updateRegistration();
    void refreshArtwork();
    void sendSeeked();

    ConfigStore *m_config = nullptr;
    PlaybackController *m_player = nullptr;
    QNetworkAccessManager *m_network = nullptr;
    QPointer<QNetworkReply> m_artReply;
    MprisRootAdaptor *m_rootAdaptor = nullptr;
    MprisPlayerAdaptor *m_playerAdaptor = nullptr;
    QString m_artUrl;
    QString m_artKey;
    quint64 m_artGeneration = 0;
    bool m_registered = false;
};
