#pragma once

#include <MpvAbstractItem>

#include <QString>
#include <QVariantList>
#include <QVariantMap>

class MpvItem : public MpvAbstractItem
{
    Q_OBJECT
    Q_PROPERTY(double position READ position NOTIFY positionChanged)
    Q_PROPERTY(double duration READ duration NOTIFY durationChanged)
    Q_PROPERTY(bool paused READ paused WRITE setPaused NOTIFY pausedChanged)
    Q_PROPERTY(int volume READ volume WRITE setVolume NOTIFY volumeChanged)
    Q_PROPERTY(bool muted READ muted WRITE setMuted NOTIFY mutedChanged)
    Q_PROPERTY(QVariantList audioDevices READ audioDevices NOTIFY audioDevicesChanged)
    Q_PROPERTY(QString audioDevice READ audioDevice WRITE setAudioDevice NOTIFY audioDeviceChanged)
    Q_PROPERTY(QString hwdecCurrent READ hwdecCurrent NOTIFY hwdecChanged)
    Q_PROPERTY(QString videoCodec READ videoCodec NOTIFY codecsChanged)
    Q_PROPERTY(QString audioCodec READ audioCodec NOTIFY codecsChanged)
    Q_PROPERTY(int videoWidth READ videoWidth NOTIFY videoSizeChanged)
    Q_PROPERTY(int videoHeight READ videoHeight NOTIFY videoSizeChanged)
    Q_PROPERTY(int droppedFrames READ droppedFrames NOTIFY droppedFramesChanged)
    Q_PROPERTY(QVariantList tracks READ tracks NOTIFY tracksChanged)
    Q_PROPERTY(bool eofReached READ eofReached NOTIFY eofReachedChanged)
    Q_PROPERTY(double bufferingPercent READ bufferingPercent NOTIFY bufferingChanged)
    Q_PROPERTY(QVariantList bufferedRanges READ bufferedRanges NOTIFY bufferedRangesChanged)

public:
    explicit MpvItem(QQuickItem *parent = nullptr);

    double position() const;
    double duration() const;
    bool paused() const;
    void setPaused(bool paused);
    int volume() const;
    void setVolume(int volume);
    bool muted() const;
    void setMuted(bool muted);
    QVariantList audioDevices() const;
    QString audioDevice() const;
    void setAudioDevice(const QString &device);
    QString hwdecCurrent() const;
    QString videoCodec() const;
    QString audioCodec() const;
    int videoWidth() const;
    int videoHeight() const;
    int droppedFrames() const;
    QVariantList tracks() const;
    bool eofReached() const;
    double bufferingPercent() const;
    QVariantList bufferedRanges() const;

    Q_INVOKABLE void load(const QString &url);
    Q_INVOKABLE void addSubtitle(const QString &url,
                                 const QString &title,
                                 const QString &language,
                                 bool select = false);
    Q_INVOKABLE void seekAbsolute(double seconds);
    Q_INVOKABLE void setAudioTrack(int mpvId);
    Q_INVOKABLE void setSubtitleTrack(int mpvId);

signals:
    void positionChanged();
    void durationChanged();
    void pausedChanged();
    void volumeChanged();
    void mutedChanged();
    void audioDevicesChanged();
    void audioDeviceChanged();
    void hwdecChanged();
    void codecsChanged();
    void videoSizeChanged();
    void droppedFramesChanged();
    void tracksChanged();
    void eofReachedChanged();
    void bufferingChanged();
    void bufferedRangesChanged();

    void fileStarted();
    void fileLoaded();
    void endFile(const QString &reason);
    void videoReconfig();

private:
    void setupConnections();
    void onPropertyChanged(const QString &property, const QVariant &value);

    double m_position = 0.0;
    double m_duration = 0.0;
    bool m_paused = false;
    int m_volume = 100;
    bool m_muted = false;
    QVariantList m_audioDevices;
    QString m_audioDevice = QStringLiteral("auto");
    QString m_hwdecCurrent;
    QString m_videoCodec;
    QString m_audioCodec;
    int m_videoWidth = 0;
    int m_videoHeight = 0;
    int m_droppedFrames = -1;
    QVariantList m_tracks;
    bool m_eofReached = false;
    double m_bufferingPercent = 100.0;
    QVariantList m_bufferedRanges;
};
