#include "mpvitem.h"

#include <MpvController>

#include <QStringList>
#include <QUrl>

MpvItem::MpvItem(QQuickItem *parent)
    : MpvAbstractItem(parent)
{
    observeProperty(QStringLiteral("time-pos"), MPV_FORMAT_DOUBLE);
    observeProperty(QStringLiteral("duration"), MPV_FORMAT_DOUBLE);
    observeProperty(QStringLiteral("pause"), MPV_FORMAT_FLAG);
    observeProperty(QStringLiteral("volume"), MPV_FORMAT_INT64);
    observeProperty(QStringLiteral("mute"), MPV_FORMAT_FLAG);
    observeProperty(QStringLiteral("audio-device-list"), MPV_FORMAT_NODE);
    observeProperty(QStringLiteral("audio-device"), MPV_FORMAT_STRING);
    observeProperty(QStringLiteral("track-list"), MPV_FORMAT_NODE);
    observeProperty(QStringLiteral("eof-reached"), MPV_FORMAT_FLAG);
    observeProperty(QStringLiteral("hwdec-current"), MPV_FORMAT_STRING);
    observeProperty(QStringLiteral("video-codec"), MPV_FORMAT_STRING);
    observeProperty(QStringLiteral("audio-codec"), MPV_FORMAT_STRING);
    observeProperty(QStringLiteral("width"), MPV_FORMAT_INT64);
    observeProperty(QStringLiteral("height"), MPV_FORMAT_INT64);
    observeProperty(QStringLiteral("frame-drop-count"), MPV_FORMAT_INT64);
    observeProperty(QStringLiteral("cache-buffering-state"), MPV_FORMAT_INT64);
    observeProperty(QStringLiteral("demuxer-cache-state"), MPV_FORMAT_NODE);

    setupConnections();
}

double MpvItem::position() const
{
    return m_position;
}

double MpvItem::duration() const
{
    return m_duration;
}

bool MpvItem::paused() const
{
    return m_paused;
}

void MpvItem::setPaused(bool paused)
{
    if (m_paused == paused) {
        return;
    }
    setPropertyBlocking(QStringLiteral("pause"), paused);
}

int MpvItem::volume() const
{
    return m_volume;
}

void MpvItem::setVolume(int volume)
{
    const int clamped = qBound(0, volume, 130);
    if (m_volume == clamped) {
        return;
    }
    setPropertyBlocking(QStringLiteral("volume"), clamped);
}

bool MpvItem::muted() const
{
    return m_muted;
}

QVariantList MpvItem::audioDevices() const
{
    return m_audioDevices;
}

QString MpvItem::audioDevice() const
{
    return m_audioDevice;
}

void MpvItem::setAudioDevice(const QString &device)
{
    if (m_audioDevice == device) {
        return;
    }
    setPropertyBlocking(QStringLiteral("audio-device"), device);
}

void MpvItem::setMuted(bool muted)
{
    if (m_muted == muted) {
        return;
    }
    setPropertyBlocking(QStringLiteral("mute"), muted);
}

QString MpvItem::hwdecCurrent() const
{
    return m_hwdecCurrent;
}

QString MpvItem::videoCodec() const
{
    return m_videoCodec;
}

QString MpvItem::audioCodec() const
{
    return m_audioCodec;
}

int MpvItem::videoWidth() const
{
    return m_videoWidth;
}

int MpvItem::videoHeight() const
{
    return m_videoHeight;
}

int MpvItem::droppedFrames() const
{
    return m_droppedFrames;
}

QVariantList MpvItem::tracks() const
{
    return m_tracks;
}

bool MpvItem::eofReached() const
{
    return m_eofReached;
}

double MpvItem::bufferingPercent() const
{
    return m_bufferingPercent;
}

QVariantList MpvItem::bufferedRanges() const
{
    return m_bufferedRanges;
}

void MpvItem::load(const QString &url)
{
    commandBlocking(QStringList{ QStringLiteral("loadfile"), url });
}

void MpvItem::addSubtitle(const QString &url,
                          const QString &title,
                          const QString &language,
                          bool select)
{
    commandBlocking(QStringList{ QStringLiteral("sub-add"), url,
                                  select ? QStringLiteral("select")
                                         : QStringLiteral("auto"),
                                  title, language });
}

void MpvItem::seekAbsolute(double seconds)
{
    const double target = qMax(0.0, seconds);
    setPropertyBlocking(QStringLiteral("time-pos"), target);
}

void MpvItem::setAudioTrack(int mpvId)
{
    setPropertyBlocking(QStringLiteral("aid"), mpvId);
}

void MpvItem::setSubtitleTrack(int mpvId)
{
    if (mpvId < 0) {
        setPropertyBlocking(QStringLiteral("sid"), QStringLiteral("no"));
    } else {
        setPropertyBlocking(QStringLiteral("sid"), mpvId);
    }
}

void MpvItem::setupConnections()
{
    connect(mpvController(), &MpvController::propertyChanged,
            this, &MpvItem::onPropertyChanged, Qt::QueuedConnection);
    connect(mpvController(), &MpvController::fileStarted,
            this, &MpvItem::fileStarted, Qt::QueuedConnection);
    connect(mpvController(), &MpvController::fileLoaded,
            this, &MpvItem::fileLoaded, Qt::QueuedConnection);
    connect(mpvController(), &MpvController::endFile,
            this, &MpvItem::endFile, Qt::QueuedConnection);
    connect(mpvController(), &MpvController::videoReconfig,
            this, &MpvItem::videoReconfig, Qt::QueuedConnection);
}

void MpvItem::onPropertyChanged(const QString &property, const QVariant &value)
{
    if (property == QStringLiteral("time-pos")) {
        m_position = value.toDouble();
        emit positionChanged();
    } else if (property == QStringLiteral("duration")) {
        m_duration = value.toDouble();
        emit durationChanged();
    } else if (property == QStringLiteral("pause")) {
        m_paused = value.toBool();
        emit pausedChanged();
    } else if (property == QStringLiteral("volume")) {
        m_volume = value.toInt();
        emit volumeChanged();
    } else if (property == QStringLiteral("mute")) {
        m_muted = value.toBool();
        emit mutedChanged();
    } else if (property == QStringLiteral("audio-device-list")) {
        m_audioDevices = value.toList();
        emit audioDevicesChanged();
    } else if (property == QStringLiteral("audio-device")) {
        const QString device = value.toString();
        if (m_audioDevice != device) {
            m_audioDevice = device;
            emit audioDeviceChanged();
        }
    } else if (property == QStringLiteral("track-list")) {
        m_tracks = value.toList();
        emit tracksChanged();
    } else if (property == QStringLiteral("eof-reached")) {
        m_eofReached = value.toBool();
        emit eofReachedChanged();
    } else if (property == QStringLiteral("hwdec-current")) {
        m_hwdecCurrent = value.toString();
        emit hwdecChanged();
    } else if (property == QStringLiteral("video-codec")) {
        m_videoCodec = value.toString();
        emit codecsChanged();
    } else if (property == QStringLiteral("audio-codec")) {
        m_audioCodec = value.toString();
        emit codecsChanged();
    } else if (property == QStringLiteral("width")) {
        const int width = value.toInt();
        if (m_videoWidth != width) {
            m_videoWidth = width;
            emit videoSizeChanged();
        }
    } else if (property == QStringLiteral("height")) {
        const int height = value.toInt();
        if (m_videoHeight != height) {
            m_videoHeight = height;
            emit videoSizeChanged();
        }
    } else if (property == QStringLiteral("frame-drop-count")) {
        const int dropped = value.toInt();
        if (m_droppedFrames != dropped) {
            m_droppedFrames = dropped;
            emit droppedFramesChanged();
        }
    } else if (property == QStringLiteral("demuxer-cache-state")) {
        QVariantList ranges;
        const QVariantMap state = value.toMap();
        for (const QVariant &entry :
             state.value(QStringLiteral("seekable-ranges")).toList()) {
            const QVariantMap range = entry.toMap();
            const double start = range.value(QStringLiteral("start")).toDouble();
            const double end = range.value(QStringLiteral("end")).toDouble();
            if (end > start) {
                QVariantMap item;
                item.insert(QStringLiteral("start"), start);
                item.insert(QStringLiteral("end"), end);
                ranges.append(item);
            }
        }
        if (m_bufferedRanges != ranges) {
            m_bufferedRanges = ranges;
            emit bufferedRangesChanged();
        }
    } else if (property == QStringLiteral("cache-buffering-state")) {
        m_bufferingPercent = qBound(0.0, value.toDouble(), 100.0);
        emit bufferingChanged();
    }
}
