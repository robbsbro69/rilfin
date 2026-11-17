#include "playbackcontroller.h"

#include "apiclient.h"
#include "configstore.h"
#include "playbackoptions.h"
#include "playbackprofiles.h"
#include "player/mpvitem.h"

#include <QFileInfo>
#include <QTime>
#include <QHash>
#include <QJsonArray>
#include <QJsonObject>
#include <QTimer>
#include <QUrl>
#include <QUrlQuery>

#include <algorithm>
#include <cmath>

namespace {

constexpr qint64 ticksPerSecond = 10000000;

qint64 secondsToTicks(double seconds)
{
    return static_cast<qint64>(qMax(0.0, seconds) * ticksPerSecond);
}

QString apiError(const ApiClient::Response &response, const QString &fallback)
{
    switch (response.error) {
    case ApiClient::Error::Network:
    case ApiClient::Error::Timeout:
        return QStringLiteral("Can't reach the Jellyfin server.");
    case ApiClient::Error::Unauthorized:
        return QStringLiteral("Your session expired. Sign in again.");
    case ApiClient::Error::NotFound:
        return QStringLiteral("This item is no longer available.");
    case ApiClient::Error::InvalidResponse:
        return QStringLiteral("The server sent an unexpected response.");
    case ApiClient::Error::Server:
    case ApiClient::Error::None:
        break;
    }
    return response.message.isEmpty() ? fallback : response.message;
}

bool forceStream()
{
    const QString value = qEnvironmentVariable("REEL_FORCE_STREAM").trimmed().toLower();
    return !value.isEmpty() && value != QStringLiteral("0")
        && value != QStringLiteral("false") && value != QStringLiteral("no");
}

QString subtitleFormat(const QString &codec)
{
    const QString normalized = codec.trimmed().toLower();
    if (normalized == QStringLiteral("subrip") || normalized == QStringLiteral("mov_text")
        || normalized == QStringLiteral("tx3g")) {
        return QStringLiteral("srt");
    }
    if (normalized == QStringLiteral("ssa")) {
        return QStringLiteral("ass");
    }
    if (normalized == QStringLiteral("webvtt")) {
        return QStringLiteral("vtt");
    }
    return normalized.isEmpty() ? QStringLiteral("srt") : normalized;
}

} // namespace

PlaybackController::PlaybackController(ConfigStore *config, ApiClient *api, QObject *parent)
    : QObject(parent)
    , m_config(config)
    , m_api(api)
    , m_progressTimer(new QTimer(this))
    , m_upNextTimer(new QTimer(this))
{
    Q_ASSERT(m_config);
    Q_ASSERT(m_api);

    connect(m_config, &ConfigStore::playbackQualityChanged,
            this, &PlaybackController::qualityChanged);
    connect(m_config, &ConfigStore::audioPassthroughChanged, this, [this] {
        applyAudioOptions();
        emit audioOptionsChanged();
    });
    connect(m_config, &ConfigStore::audioExclusiveChanged, this, [this] {
        applyAudioOptions();
        emit audioOptionsChanged();
    });
    connect(m_config, &ConfigStore::hdrToneMappingChanged, this, [this] {
        applyHdrOptions();
        emit hdrToneMappingChanged();
    });
    connect(m_config, &ConfigStore::subtitleStyleChanged, this, [this] {
        applySubtitleOptions();
        emit subtitleStyleChanged();
    });
    connect(m_config, &ConfigStore::timeDisplayChanged, this, [this] {
        emit timeDisplayChanged();
        emit clockChanged();
    });

    m_progressTimer->setInterval(10000);
    connect(m_progressTimer, &QTimer::timeout, this, [this] { reportProgress(); });

    m_upNextTimer->setInterval(1000);
    connect(m_upNextTimer, &QTimer::timeout, this, [this] {
        if (!isUpNextVisible()) {
            m_upNextTimer->stop();
            return;
        }
        const int remaining = m_upNextSeconds - 1;
        setUpNextSeconds(remaining);
        if (remaining <= 0) {
            m_upNextTimer->stop();
            const QString next = m_nextEpisodeId;
            clearUpNext();
            if (!next.isEmpty()) {
                play(next, 0);
            }
        }
    });
}

PlaybackController::~PlaybackController()
{
    if (m_active) {
        reportStopped();
    }
}

bool PlaybackController::isActive() const
{
    return m_active;
}

bool PlaybackController::isLoading() const
{
    return m_loading;
}

bool PlaybackController::isPaused() const
{
    return m_paused;
}

double PlaybackController::position() const
{
    return m_position;
}

double PlaybackController::duration() const
{
    return m_duration;
}

int PlaybackController::volume() const
{
    return m_volume;
}

bool PlaybackController::isMuted() const
{
    return m_muted;
}

QString PlaybackController::title() const
{
    return m_title;
}

QString PlaybackController::subtitle() const
{
    return m_subtitle;
}

QString PlaybackController::badge() const
{
    return m_badge;
}

QString PlaybackController::errorMessage() const
{
    return m_errorMessage;
}

QVariantList PlaybackController::audioTracks() const
{
    return m_audioTracks;
}

QVariantList PlaybackController::subtitleTracks() const
{
    return m_subtitleTracks;
}

int PlaybackController::audioTrackIndex() const
{
    return m_audioTrackIndex;
}

int PlaybackController::subtitleTrackIndex() const
{
    return m_subtitleTrackIndex;
}

QString PlaybackController::hwdec() const
{
    return m_hwdec;
}

QString PlaybackController::videoCodec() const
{
    return m_videoCodec;
}

QString PlaybackController::audioCodec() const
{
    return m_audioCodec;
}

int PlaybackController::videoWidth() const
{
    return m_videoWidth;
}

int PlaybackController::videoHeight() const
{
    return m_videoHeight;
}

int PlaybackController::droppedFrames() const
{
    return m_droppedFrames;
}

QVariantMap PlaybackController::upNext() const
{
    return m_upNext;
}

bool PlaybackController::isUpNextVisible() const
{
    return !m_upNext.isEmpty() && m_upNextSeconds > 0;
}

int PlaybackController::upNextSeconds() const
{
    return m_upNextSeconds;
}

bool PlaybackController::isSkipButtonVisible() const
{
    return m_skipVisible;
}

QString PlaybackController::skipLabel() const
{
    return m_skipLabel;
}

int PlaybackController::segmentCount() const
{
    return m_segments.size();
}

QString PlaybackController::itemId() const
{
    return m_item.id;
}

QString PlaybackController::artworkItemId() const
{
    return imageItemFor(m_item);
}

QString PlaybackController::artworkTag() const
{
    return imageTagFor(m_item);
}

QString PlaybackController::artworkImageType() const
{
    if (!m_item.backdropTag.isEmpty()) {
        return QStringLiteral("Backdrop");
    }
    if (!m_item.thumbTag.isEmpty()) {
        return QStringLiteral("Thumb");
    }
    return QStringLiteral("Primary");
}

bool PlaybackController::isTrickplayAvailable() const
{
    return m_trickplayAvailable;
}

QString PlaybackController::playbackQuality() const
{
    return m_config->playbackQuality();
}

QString PlaybackController::qualityLabel() const
{
    return playbackQualityPreset(m_config->playbackQuality()).label;
}

QVariantList PlaybackController::qualityOptions() const
{
    return playbackQualityOptions();
}

QString PlaybackController::playMethod() const
{
    return m_playMethod;
}

bool PlaybackController::isTranscoded() const
{
    return m_playMethod == QStringLiteral("Transcode");
}

int PlaybackController::sourceBitrate() const
{
    return m_sourceBitrate;
}

QString PlaybackController::transcodeReason() const
{
    return m_transcodeReason;
}

double PlaybackController::playbackSpeed() const
{
    return m_playbackSpeed;
}

QString PlaybackController::playbackSpeedLabel() const
{
    return ::playbackSpeedLabel(m_playbackSpeed);
}

QVariantList PlaybackController::playbackSpeedOptions() const
{
    return ::playbackSpeedOptions();
}

QString PlaybackController::aspectMode() const
{
    return m_aspectMode;
}

QString PlaybackController::aspectLabel() const
{
    return ::aspectModeLabel(m_aspectMode);
}

QVariantList PlaybackController::aspectModes() const
{
    return aspectModeOptions();
}

double PlaybackController::videoZoom() const
{
    return m_videoZoom;
}

bool PlaybackController::audioPassthrough() const
{
    return m_config->audioPassthrough();
}

bool PlaybackController::audioExclusive() const
{
    return m_config->audioExclusive();
}

QString PlaybackController::audioOutputMode() const
{
    if (m_config->audioPassthrough()) {
        return m_config->audioExclusive()
            ? QStringLiteral("Passthrough · exclusive")
            : QStringLiteral("Passthrough");
    }
    return m_config->audioExclusive()
        ? QStringLiteral("Exclusive")
        : QStringLiteral("Decode");
}

QString PlaybackController::hdrToneMapping() const
{
    return m_config->hdrToneMapping();
}

QString PlaybackController::hdrToneMappingLabel() const
{
    return ::hdrToneMappingLabel(m_config->hdrToneMapping());
}

QVariantList PlaybackController::hdrToneMappings() const
{
    return ::hdrToneMappingOptions();
}

QString PlaybackController::videoRange() const
{
    return m_videoRange;
}

QString PlaybackController::videoRangeType() const
{
    return m_videoRangeType;
}

QString PlaybackController::videoRangeLabel() const
{
    const QString label = hdrRangeLabel(m_videoRangeType);
    if (!label.isEmpty()) {
        return label;
    }
    if (m_videoRange.compare(QStringLiteral("HDR"), Qt::CaseInsensitive) == 0) {
        return QStringLiteral("HDR");
    }
    if (m_videoRange.compare(QStringLiteral("SDR"), Qt::CaseInsensitive) == 0) {
        return QStringLiteral("SDR");
    }
    return m_videoRange;
}

bool PlaybackController::isHdrActive() const
{
    return m_hdrActive;
}

double PlaybackController::subtitleDelay() const
{
    return m_subtitleDelay;
}

QString PlaybackController::subtitleSize() const
{
    return m_config->subtitleSize();
}

QString PlaybackController::subtitleBackground() const
{
    return m_config->subtitleBackground();
}

QString PlaybackController::subtitlePosition() const
{
    return m_config->subtitlePosition();
}

QString PlaybackController::subtitleStyleLabel() const
{
    return ::subtitleSizeLabel(m_config->subtitleSize()) + QStringLiteral(" · ")
        + ::subtitleBackgroundLabel(m_config->subtitleBackground()) + QStringLiteral(" · ")
        + ::subtitlePositionLabel(m_config->subtitlePosition());
}

QVariantList PlaybackController::chapters() const
{
    QVariantList list;
    for (int i = 0; i < m_chapters.size(); ++i) {
        const VideoChapter &chapter = m_chapters.at(i);
        QVariantMap map;
        map.insert(QStringLiteral("index"), i);
        map.insert(QStringLiteral("name"),
                   chapter.name.isEmpty()
                       ? QStringLiteral("Chapter %1").arg(i + 1)
                       : chapter.name);
        map.insert(QStringLiteral("startSeconds"),
                   static_cast<double>(chapter.startTicks) / ticksPerSecond);
        map.insert(QStringLiteral("startTicks"), chapter.startTicks);
        list.append(map);
    }
    return list;
}

int PlaybackController::currentChapter() const
{
    return m_currentChapter;
}

QString PlaybackController::currentChapterName() const
{
    if (m_currentChapter < 0 || m_currentChapter >= m_chapters.size()) {
        return QString();
    }
    const VideoChapter &chapter = m_chapters.at(m_currentChapter);
    return chapter.name.isEmpty()
        ? QStringLiteral("Chapter %1").arg(m_currentChapter + 1)
        : chapter.name;
}

QString PlaybackController::timeDisplay() const
{
    return m_config->timeDisplay();
}

int PlaybackController::remainingSeconds() const
{
    return qMax(0, static_cast<int>(std::round(m_duration - m_position)));
}

QVariantList PlaybackController::bufferedRanges() const
{
    return m_bufferedRanges;
}

bool PlaybackController::hasPreviousEpisode() const
{
    return !m_previousEpisode.id.isEmpty();
}

bool PlaybackController::hasNextEpisode() const
{
    return !m_nextEpisode.id.isEmpty();
}

QString PlaybackController::endTimeLabel() const
{
    const int secondsLeft = static_cast<int>(
        std::round(remainingSeconds() / qMax(0.1, m_playbackSpeed)));
    const QTime end = QTime::currentTime().addSecs(secondsLeft);
    return QStringLiteral("Ends at %1").arg(end.toString(QStringLiteral("HH:mm")));
}

QVariantMap PlaybackController::trickplayInfo() const
{
    QVariantMap info;
    if (!m_trickplayAvailable) {
        return info;
    }
    info.insert(QStringLiteral("thumbWidth"), m_trickplay.width);
    info.insert(QStringLiteral("thumbHeight"), m_trickplay.height);
    info.insert(QStringLiteral("tileWidth"), m_trickplay.tileWidth);
    info.insert(QStringLiteral("tileHeight"), m_trickplay.tileHeight);
    info.insert(QStringLiteral("tilePixelWidth"), m_trickplay.tilePixelWidth());
    info.insert(QStringLiteral("tilePixelHeight"), m_trickplay.tilePixelHeight());
    info.insert(QStringLiteral("thumbnailCount"), m_trickplay.thumbnailCount);
    info.insert(QStringLiteral("intervalMs"), m_trickplay.intervalMs);
    return info;
}

QString PlaybackController::trickplayTileUrl(int thumbnailIndex) const
{
    if (!m_trickplayAvailable || m_trickplayItemId.isEmpty()) {
        return QString();
    }
    const int clamped = qBound(0, thumbnailIndex, m_trickplay.thumbnailCount - 1);
    const int tileIndex = m_trickplay.tileIndexForThumbnail(clamped);
    const auto encode = [](const QString &value) {
        return QString::fromLatin1(QUrl::toPercentEncoding(value));
    };
    return QStringLiteral("image://jellyfin/trickplay/%1/%2/%3/%4")
        .arg(encode(m_trickplayItemId),
             encode(m_trickplaySourceId),
             QString::number(m_trickplay.width),
             QString::number(tileIndex));
}

void PlaybackController::attachVideo(QObject *item)
{
    auto *video = qobject_cast<MpvItem *>(item);
    if (!video || video == m_video) {
        return;
    }

    if (m_video) {
        disconnect(m_video, nullptr, this, nullptr);
    }

    m_video = video;
    connect(m_video, &QObject::destroyed, this, [this] {
        m_video = nullptr;
    });
    connect(m_video, &MpvItem::fileLoaded, this, &PlaybackController::onFileLoaded);
    connect(m_video, &MpvItem::endFile, this, &PlaybackController::onEndFile);
    connect(m_video, &MpvItem::tracksChanged, this, &PlaybackController::onTracksChanged);
    connect(m_video, &MpvItem::positionChanged, this, [this] {
        setPosition(m_video->position());
    });
    connect(m_video, &MpvItem::durationChanged, this, [this] {
        setDuration(m_video->duration());
    });
    connect(m_video, &MpvItem::pausedChanged, this, [this] {
        if (m_paused != m_video->paused()) {
            setPaused(m_video->paused());
            if (m_startReported && m_active) {
                reportProgress(true);
            }
        }
    });
    connect(m_video, &MpvItem::volumeChanged, this, [this] {
        setVolumeInternal(m_video->volume());
    });
    connect(m_video, &MpvItem::mutedChanged, this, [this] {
        setMutedInternal(m_video->muted());
    });
    connect(m_video, &MpvItem::hwdecChanged, this, [this] {
        setHwdec(m_video->hwdecCurrent());
        if (!m_video->hwdecCurrent().isEmpty() && m_active) {
            logTechnicalDetails();
        }
    });
    connect(m_video, &MpvItem::codecsChanged, this, [this] {
        if (m_videoCodec != m_video->videoCodec()
            || m_audioCodec != m_video->audioCodec()) {
            m_videoCodec = m_video->videoCodec();
            m_audioCodec = m_video->audioCodec();
            emit technicalChanged();
        }
    });
    connect(m_video, &MpvItem::videoSizeChanged, this, [this] {
        if (m_videoWidth != m_video->videoWidth()
            || m_videoHeight != m_video->videoHeight()) {
            m_videoWidth = m_video->videoWidth();
            m_videoHeight = m_video->videoHeight();
            emit technicalChanged();
        }
    });
    connect(m_video, &MpvItem::droppedFramesChanged, this, [this] {
        if (m_droppedFrames != m_video->droppedFrames()) {
            m_droppedFrames = m_video->droppedFrames();
            emit droppedFramesChanged();
        }
    });
    connect(m_video, &MpvItem::bufferedRangesChanged, this, [this] {
        const QVariantList ranges = m_video->bufferedRanges();
        if (m_bufferedRanges != ranges) {
            m_bufferedRanges = ranges;
            emit bufferedRangesChanged();
        }
    });

    if (m_active && m_loading && m_awaitingVideo) {
        m_awaitingVideo = false;
        configureMpv();
        loadMedia(m_generation);
    }
}

void PlaybackController::play(const QString &itemId, qint64 startTicks)
{
    startItem(itemId, startTicks, false);
}

void PlaybackController::startItem(const QString &itemId, qint64 startTicks, bool forceTranscode)
{
    if (itemId.isEmpty()) {
        return;
    }
    if (m_active) {
        reportStopped();
        m_stopping = true;
        if (m_video) {
            m_video->commandBlocking(QVariantList{ QStringLiteral("stop") });
        }
        m_stopping = false;
    }

    const int generation = ++m_generation;
    resetState();

    m_itemId = itemId;
    m_startTicks = qMax<qint64>(0, startTicks);
    m_forceTranscode = forceTranscode;
    m_active = true;
    m_loading = true;
    m_finishedEmitted = false;
    emit activeChanged();
    emit loadingChanged();

    fetchItemAndPlaybackInfo(generation);
}

void PlaybackController::playExternal(const QString &url,
                                      const QString &title,
                                      const QString &subtitle)
{
    if (url.isEmpty()) {
        return;
    }
    if (m_active) {
        reportStopped();
        m_stopping = true;
        if (m_video) {
            m_video->commandBlocking(QVariantList{ QStringLiteral("stop") });
        }
        m_stopping = false;
    }

    const int generation = ++m_generation;
    resetState();

    m_externalUrl = url;
    m_title = title;
    m_subtitle = subtitle;
    m_badge = QStringLiteral("TRAILER");
    m_active = true;
    m_loading = true;
    m_finishedEmitted = false;
    emit metadataChanged();
    emit activeChanged();
    emit loadingChanged();

    if (m_video) {
        configureMpv();
        loadMedia(generation);
    } else {
        m_awaitingVideo = true;
    }
}

void PlaybackController::stop()
{
    if (!m_active && !m_loading) {
        return;
    }

    const int generation = ++m_generation;
    Q_UNUSED(generation);

    reportStopped();
    stopProgressReporting();
    clearUpNext();

    m_stopping = true;
    if (m_video) {
        m_video->commandBlocking(QVariantList{ QStringLiteral("stop") });
    }
    m_stopping = false;

    setActive(false);
    setLoading(false);
    setPaused(false);
    m_tracksMapped = false;
    m_preferredApplied = false;
    m_externalSubtitlesAdded = false;
    m_startReported = false;
    m_awaitingVideo = false;
    m_audioTracks.clear();
    m_subtitleTracks.clear();
    m_bufferedRanges.clear();
    emit bufferedRangesChanged();
    m_audioTrackIndex = -1;
    m_subtitleTrackIndex = -1;
    emit tracksChanged();
    m_badge.clear();
    emit metadataChanged();
    emitFinished();
}

void PlaybackController::togglePause()
{
    if (!m_active || !m_video) {
        return;
    }
    m_video->setPaused(!m_video->paused());
}

void PlaybackController::seekBy(double seconds)
{
    seekToSeconds(m_position + seconds, true);
}

void PlaybackController::seekTo(double seconds)
{
    seekToSeconds(seconds, true);
}

void PlaybackController::seekToSeconds(double seconds, bool report)
{
    if (!m_active || !m_video || m_duration <= 0.0) {
        return;
    }
    const double target = qBound(0.0, seconds, qMax(0.0, m_duration - 0.25));
    m_video->seekAbsolute(target);
    setPosition(target);
    if (report && m_startReported) {
        reportProgress(true);
    }
}

void PlaybackController::setVolume(int volume)
{
    const int clamped = qBound(0, volume, 130);
    if (m_video) {
        m_video->setVolume(clamped);
    } else {
        setVolumeInternal(clamped);
    }
}

void PlaybackController::toggleMute()
{
    if (m_video) {
        m_video->setMuted(!m_video->muted());
    }
}

void PlaybackController::cycleAudio()
{
    if (m_audioTracks.isEmpty()) {
        return;
    }
    const int next = (m_audioTrackIndex + 1) % m_audioTracks.size();
    selectAudio(next);
}

void PlaybackController::cycleSubtitles()
{
    if (m_subtitleTracks.isEmpty()) {
        selectSubtitle(-1);
        return;
    }
    int next = m_subtitleTrackIndex + 1;
    if (next >= m_subtitleTracks.size()) {
        next = -1;
    }
    selectSubtitle(next);
}

void PlaybackController::selectAudio(int index)
{
    if (index < 0 || index >= m_audioTracks.size() || !m_video) {
        return;
    }
    const QVariantMap track = m_audioTracks.at(index).toMap();
    const int mpvId = track.value(QStringLiteral("mpvId")).toInt();
    if (mpvId < 0) {
        return;
    }
    m_video->setAudioTrack(mpvId);
    setAudioTrackIndex(index);
    if (m_startReported) {
        reportProgress(true);
    }
}

void PlaybackController::selectSubtitle(int index)
{
    if (!m_video) {
        return;
    }
    if (index < 0) {
        m_video->setSubtitleTrack(-1);
        setSubtitleTrackIndex(-1);
        if (m_startReported) {
            reportProgress(true);
        }
        return;
    }
    if (index >= m_subtitleTracks.size()) {
        return;
    }
    const QVariantMap track = m_subtitleTracks.at(index).toMap();
    const int mpvId = track.value(QStringLiteral("mpvId")).toInt();
    if (mpvId < 0) {
        return;
    }
    m_video->setSubtitleTrack(mpvId);
    setSubtitleTrackIndex(index);
    if (m_startReported) {
        reportProgress(true);
    }
}

void PlaybackController::setPlaybackQuality(const QString &quality)
{
    if (!isPlaybackQualityId(quality) || m_config->playbackQuality() == quality) {
        return;
    }
    m_config->setPlaybackQuality(quality);
    QString error;
    if (!m_config->save(&error)) {
        qWarning().noquote() << "Could not save the playback quality preference:" << error;
    }
    if (m_active && !m_itemId.isEmpty() && m_externalUrl.isEmpty()) {
        const qint64 resumeTicks = m_position > 0.5 ? secondsToTicks(m_position) : m_startTicks;
        startItem(m_itemId, resumeTicks, false);
    }
}

void PlaybackController::setPlaybackSpeed(double speed)
{
    const double clamped = clampPlaybackSpeed(speed);
    if (qFuzzyCompare(m_playbackSpeed, clamped)) {
        return;
    }
    m_playbackSpeed = clamped;
    if (m_video) {
        m_video->setPropertyBlocking(QStringLiteral("speed"), m_playbackSpeed);
    }
    emit playbackSpeedChanged();
    emit clockChanged();
}

void PlaybackController::adjustPlaybackSpeed(int direction)
{
    setPlaybackSpeed(steppedPlaybackSpeed(m_playbackSpeed, direction));
}

void PlaybackController::setAspectMode(const QString &mode)
{
    const QString normalized = isAspectMode(mode) ? mode.trimmed().toLower()
                                                  : defaultAspectMode();
    if (m_aspectMode == normalized) {
        return;
    }
    m_aspectMode = normalized;
    if (m_video) {
        m_video->setPropertyBlocking(QStringLiteral("video-aspect-override"),
                                     aspectOverrideValue(m_aspectMode));
    }
    emit aspectModeChanged();
}

void PlaybackController::cycleAspectMode()
{
    static const QStringList modes{
        QStringLiteral("auto"),
        QStringLiteral("16:9"),
        QStringLiteral("4:3"),
        QStringLiteral("2.35:1"),
    };
    const int index = modes.indexOf(m_aspectMode);
    setAspectMode(modes.value((index + 1) % modes.size()));
}

void PlaybackController::setVideoZoom(double zoom)
{
    const double clamped = qBound(-2.0, std::isfinite(zoom) ? zoom : 0.0, 2.0);
    if (qFuzzyCompare(m_videoZoom + 1.0, clamped + 1.0)) {
        return;
    }
    m_videoZoom = clamped;
    if (m_video) {
        m_video->setPropertyBlocking(QStringLiteral("video-zoom"), m_videoZoom);
    }
    emit videoZoomChanged();
}

void PlaybackController::adjustVideoZoom(double delta)
{
    setVideoZoom(m_videoZoom + delta);
}

void PlaybackController::setAudioPassthrough(bool enabled)
{
    if (m_config->audioPassthrough() == enabled) {
        return;
    }
    m_config->setAudioPassthrough(enabled);
    QString error;
    if (!m_config->save(&error)) {
        qWarning().noquote() << "Could not save the audio passthrough preference:" << error;
    }
}

void PlaybackController::setAudioExclusive(bool enabled)
{
    if (m_config->audioExclusive() == enabled) {
        return;
    }
    m_config->setAudioExclusive(enabled);
    QString error;
    if (!m_config->save(&error)) {
        qWarning().noquote() << "Could not save the exclusive audio preference:" << error;
    }
}

void PlaybackController::setHdrToneMapping(const QString &mode)
{
    if (!isHdrToneMappingId(mode) || m_config->hdrToneMapping() == mode) {
        return;
    }
    m_config->setHdrToneMapping(mode);
    QString error;
    if (!m_config->save(&error)) {
        qWarning().noquote() << "Could not save the HDR tone mapping preference:" << error;
    }
}

void PlaybackController::adjustSubtitleDelay(double delta)
{
    const double next = qBound(-30.0, m_subtitleDelay + delta, 30.0);
    if (qFuzzyCompare(m_subtitleDelay + 1.0, next + 1.0)) {
        return;
    }
    m_subtitleDelay = next;
    if (m_video) {
        m_video->setPropertyBlocking(QStringLiteral("sub-delay"), m_subtitleDelay);
    }
    emit subtitleDelayChanged();
}

void PlaybackController::resetSubtitleDelay()
{
    if (qFuzzyIsNull(m_subtitleDelay)) {
        return;
    }
    m_subtitleDelay = 0.0;
    if (m_video) {
        m_video->setPropertyBlocking(QStringLiteral("sub-delay"), 0.0);
    }
    emit subtitleDelayChanged();
}

void PlaybackController::nextChapter()
{
    if (m_chapters.isEmpty()) {
        return;
    }
    const qint64 ticks = secondsToTicks(m_position);
    for (const VideoChapter &chapter : std::as_const(m_chapters)) {
        if (chapter.startTicks > ticks + ticksPerSecond / 2) {
            seekToSeconds(static_cast<double>(chapter.startTicks) / ticksPerSecond, true);
            return;
        }
    }
}

void PlaybackController::previousChapter()
{
    if (m_chapters.isEmpty()) {
        seekToSeconds(0.0, true);
        return;
    }
    const qint64 ticks = secondsToTicks(m_position);
    const int index = chapterIndexAt(m_chapters, ticks);
    if (index >= 0) {
        const qint64 offset = ticks - m_chapters.at(index).startTicks;
        if (offset > 3 * ticksPerSecond || index == 0) {
            seekToSeconds(static_cast<double>(m_chapters.at(index).startTicks)
                              / ticksPerSecond,
                          true);
            return;
        }
        seekToSeconds(static_cast<double>(m_chapters.at(index - 1).startTicks)
                          / ticksPerSecond,
                      true);
        return;
    }
    seekToSeconds(0.0, true);
}

void PlaybackController::cycleTimeDisplay()
{
    m_config->setTimeDisplay(nextTimeDisplay(m_config->timeDisplay()));
    QString error;
    if (!m_config->save(&error)) {
        qWarning().noquote() << "Could not save the time display preference:" << error;
    }
}

void PlaybackController::seekToChapter(int index)
{
    if (index < 0 || index >= m_chapters.size()) {
        return;
    }
    seekToSeconds(static_cast<double>(m_chapters.at(index).startTicks) / ticksPerSecond,
                  true);
}

void PlaybackController::playNext()
{
    if (!m_nextEpisodeId.isEmpty()) {
        const QString next = m_nextEpisodeId;
        clearUpNext();
        play(next, 0);
        return;
    }
    fetchNextEpisode();
}

void PlaybackController::playPrevious()
{
    if (m_previousEpisode.id.isEmpty()) {
        return;
    }
    const QString previous = m_previousEpisode.id;
    clearUpNext();
    play(previous, 0);
}

void PlaybackController::cancelUpNext()
{
    clearUpNext();
    stop();
}

void PlaybackController::skipSegment()
{
    if (m_activeSegment < 0 || m_activeSegment >= m_segments.size()) {
        return;
    }
    const MediaSegment &segment = m_segments.at(m_activeSegment);
    seekToSeconds(static_cast<double>(segment.endTicks) / ticksPerSecond, true);
}

void PlaybackController::resetState()
{
    if (m_progressTimer) {
        m_progressTimer->stop();
    }
    if (m_upNextTimer) {
        m_upNextTimer->stop();
    }
    m_item = MediaItem();
    m_source = Source();
    m_sources.clear();
    m_externalUrl.clear();
    m_audioTracks.clear();
    m_subtitleTracks.clear();
    m_playSessionId.clear();
    m_title.clear();
    m_subtitle.clear();
    m_badge.clear();
    m_errorMessage.clear();
    m_playMethod.clear();
    m_transcodeReason.clear();
    m_videoRange.clear();
    m_videoRangeType.clear();
    m_hdrActive = false;
    m_playbackSpeed = 1.0;
    m_aspectMode = defaultAspectMode();
    m_videoZoom = 0.0;
    m_subtitleDelay = 0.0;
    m_chapters.clear();
    m_currentChapter = -1;
    m_hwdec.clear();
    m_videoCodec.clear();
    m_audioCodec.clear();
    m_videoWidth = 0;
    m_videoHeight = 0;
    m_droppedFrames = -1;
    m_sourceBitrate = 0;
    m_nextEpisodeId.clear();
    m_previousEpisode = MediaItem();
    m_nextEpisode = MediaItem();
    m_neighborsLoaded = false;
    m_pendingUpNext = false;
    m_upNext.clear();
    m_upNextSeconds = 0;
    m_segments.clear();
    m_activeSegment = -1;
    m_skipVisible = false;
    m_creditsTriggered = false;
    m_skipLabel.clear();
    m_itemJson = QJsonObject();
    m_trickplay = TrickplayInfo();
    m_trickplayItemId.clear();
    m_trickplaySourceId.clear();
    m_trickplayAvailable = false;
    m_position = 0.0;
    m_duration = 0.0;
    m_lastReportedTicks = -1;
    m_lastReportedAudio = -1;
    m_lastReportedSubtitle = -1;
    m_audioTrackIndex = -1;
    m_subtitleTrackIndex = -1;
    m_pendingInfo = 0;
    m_paused = false;
    m_muted = false;
    m_tracksMapped = false;
    m_preferredApplied = false;
    m_externalSubtitlesAdded = false;
    m_startReported = false;
    m_stopping = false;
    m_awaitingVideo = false;
    m_forceTranscode = false;
    m_loading = true;
    emit metadataChanged();
    emit errorMessageChanged();
    emit tracksChanged();
    emit technicalChanged();
    emit droppedFramesChanged();
    emit playbackMethodChanged();
    emit playbackSpeedChanged();
    emit aspectModeChanged();
    emit videoZoomChanged();
    emit hdrChanged();
    emit subtitleDelayChanged();
    emit subtitleStyleChanged();
    emit bufferedRangesChanged();
    emit episodeNeighborsChanged();
    emit chaptersChanged();
    emit currentChapterChanged();
    emit upNextChanged();
    emit upNextSecondsChanged();
    emit skipChanged();
    emit trickplayChanged();
    emit loadingChanged();
}

void PlaybackController::fetchItemAndPlaybackInfo(int generation)
{
    m_pendingInfo = 2;

    QUrlQuery itemQuery;
    itemQuery.addQueryItem(QStringLiteral("userId"), m_config->userId());
    itemQuery.addQueryItem(
        QStringLiteral("fields"),
        QStringLiteral("Overview,ProductionYear,PremiereDate,RunTimeTicks,OfficialRating,"
                       "CommunityRating,ImageTags,BackdropImageTags,ParentBackdropImageTags,"
                       "ParentBackdropItemId,ParentLogoImageTag,ParentLogoItemId,"
                       "ParentPrimaryImageItemId,ParentPrimaryImageTag,ParentThumbImageTag,"
                       "ParentThumbItemId,SeriesPrimaryImageTag,SeriesId,SeriesName,SeasonId,"
                       "SeasonName,IndexNumber,ParentIndexNumber,UserData,Type,Genres,"
                       "Trickplay,Chapters"));

    m_api->get(QStringLiteral("/Items/") + m_itemId, itemQuery,
               [this, generation](const ApiClient::Response &response) {
                   if (generation != m_generation) {
                       return;
                   }
                   if (response.ok()) {
                       m_itemJson = response.json.object();
                       m_item = MediaItem::fromJson(m_itemJson);
                       m_chapters = parseChapters(m_itemJson);
                       m_currentChapter = -1;
                       emit chaptersChanged();
                       emit currentChapterChanged();
                   }
                   if (--m_pendingInfo == 0) {
                       startPlayback(generation);
                   }
               });

    const QJsonObject infoBody = buildPlaybackInfoRequest(
        m_config->userId(), m_config->playbackQuality(), 0, m_config->isDirectPlayOnly());
    m_api->post(QStringLiteral("/Items/") + m_itemId + QStringLiteral("/PlaybackInfo"), infoBody,
                [this, generation](const ApiClient::Response &response) {
                    if (generation != m_generation) {
                        return;
                    }

                    if (response.ok()) {
                        const QJsonObject root = response.json.object();
                        m_playSessionId =
                            root.value(QStringLiteral("PlaySessionId")).toString();

                        const QJsonArray sources =
                            root.value(QStringLiteral("MediaSources")).toArray();
                        for (const QJsonValue &value : sources) {
                            const QJsonObject object = value.toObject();
                            Source source;
                            source.itemId = m_itemId;
                            source.mediaSourceId =
                                object.value(QStringLiteral("Id")).toString();
                            source.path = object.value(QStringLiteral("Path")).toString();
                            source.container =
                                object.value(QStringLiteral("Container")).toString();
                            source.name = object.value(QStringLiteral("Name")).toString();
                            source.supportsDirectPlay =
                                object.value(QStringLiteral("SupportsDirectPlay")).toBool();
                            source.supportsDirectStream =
                                object.value(QStringLiteral("SupportsDirectStream")).toBool();
                            source.supportsTranscoding =
                                object.value(QStringLiteral("SupportsTranscoding")).toBool();
                            source.transcodingUrl =
                                object.value(QStringLiteral("TranscodingUrl")).toString();
                            source.transcodingProtocol =
                                object.value(QStringLiteral("TranscodingSubProtocol")).toString();
                            source.transcodingContainer =
                                object.value(QStringLiteral("TranscodingContainer")).toString();
                            source.bitrate = object.value(QStringLiteral("Bitrate")).toInt();

                            for (const QJsonValue &streamValue :
                                 object.value(QStringLiteral("MediaStreams")).toArray()) {
                                const QJsonObject streamObject = streamValue.toObject();
                                Stream stream;
                                stream.index =
                                    streamObject.value(QStringLiteral("Index")).toInt();
                                stream.type =
                                    streamObject.value(QStringLiteral("Type")).toString();
                                stream.language = streamLanguage(streamObject);
                                stream.title = streamTitle(streamObject);
                                stream.codec =
                                    streamObject.value(QStringLiteral("Codec")).toString();
                                stream.deliveryUrl =
                                    streamObject.value(QStringLiteral("DeliveryUrl")).toString();
                                stream.external =
                                    streamObject.value(QStringLiteral("IsExternal")).toBool();
                                stream.isDefault =
                                    streamObject.value(QStringLiteral("IsDefault")).toBool();
                                stream.isForced =
                                    streamObject.value(QStringLiteral("IsForced")).toBool();
                                if (stream.type == QStringLiteral("Audio")
                                    || stream.type == QStringLiteral("Subtitle")
                                    || stream.type == QStringLiteral("Video")) {
                                    source.streams.append(stream);
                                }
                            }

                            const VideoRangeInfo range =
                                detectVideoRange(object.value(QStringLiteral("MediaStreams"))
                                                     .toArray());
                            source.videoRange = range.range;
                            source.videoRangeType = range.rangeType;

                            const QFileInfo fileInfo(source.path);
                            source.playLocal = !forceStream() && fileInfo.exists()
                                && fileInfo.isFile() && fileInfo.isReadable();
                            m_sources.append(source);
                        }
                    } else {
                        setError(apiError(response,
                                          QStringLiteral("Couldn't load playback information.")));
                    }

                    if (--m_pendingInfo == 0) {
                        startPlayback(generation);
                    }
                });
}

void PlaybackController::startPlayback(int generation)
{
    if (generation != m_generation) {
        return;
    }

    if (!m_errorMessage.isEmpty()) {
        setLoading(false);
        setActive(true);
        emit metadataChanged();
        return;
    }

    if (m_sources.isEmpty()) {
        setError(QStringLiteral("No playable media source was returned."));
        setLoading(false);
        setActive(true);
        emit metadataChanged();
        return;
    }

    int chosen = -1;
    int bestRank = 100;
    QString chosenMethod;
    for (int i = 0; i < m_sources.size(); ++i) {
        const Source &candidate = m_sources.at(i);
        QString method = playbackMethodForSource(candidate.supportsDirectPlay,
                                                 candidate.supportsDirectStream,
                                                 candidate.supportsTranscoding,
                                                 m_config->isDirectPlayOnly());
        if (m_forceTranscode && candidate.supportsTranscoding) {
            method = QStringLiteral("Transcode");
        }
        if (method.isEmpty()) {
            continue;
        }
        const bool needsTranscodingUrl = method == QStringLiteral("DirectStream")
            || method == QStringLiteral("Transcode");
        if (needsTranscodingUrl && candidate.transcodingUrl.isEmpty()) {
            continue;
        }

        int rank = 5;
        if (candidate.playLocal && method == QStringLiteral("DirectPlay")) {
            rank = 0;
        } else if (method == QStringLiteral("DirectPlay")) {
            rank = 1;
        } else if (method == QStringLiteral("DirectStream")) {
            rank = 2;
        } else if (method == QStringLiteral("Transcode")) {
            rank = 3;
        }
        if (rank < bestRank) {
            bestRank = rank;
            chosen = i;
            chosenMethod = method;
        }
    }

    if (chosen < 0) {
        setError(m_config->isDirectPlayOnly()
                     ? QStringLiteral("This item can't be direct played. Turn off Direct play only in Settings.")
                     : QStringLiteral("No compatible playback method was found."));
        setLoading(false);
        setActive(true);
        emit metadataChanged();
        return;
    }

    m_source = m_sources.at(chosen);
    m_source.playLocal = m_source.playLocal && chosenMethod == QStringLiteral("DirectPlay");
    m_source.playMethod = chosenMethod;
    m_playMethod = chosenMethod;
    m_videoRange = m_source.videoRange;
    m_videoRangeType = m_source.videoRangeType;
    m_hdrActive = isHdrRangeType(m_videoRangeType)
        || m_videoRange.compare(QStringLiteral("HDR"), Qt::CaseInsensitive) == 0;
    m_sourceBitrate = m_source.bitrate;
    m_transcodeReason.clear();
    if (chosenMethod != QStringLiteral("DirectPlay") && !m_source.transcodingUrl.isEmpty()) {
        m_transcodeReason = QUrlQuery(QUrl(m_source.transcodingUrl))
                                .queryItemValue(QStringLiteral("transcodeReasons"),
                                                QUrl::FullyDecoded);
    }
    if (m_playSessionId.isEmpty()) {
        m_playSessionId = m_source.mediaSourceId;
    }

    setMetadata(m_item, m_source);
    emit playbackMethodChanged();
    emit hdrChanged();
    if (m_item.type == QStringLiteral("Episode") && !m_item.seriesId.isEmpty()) {
        fetchEpisodeNeighbors(generation);
    }
    fetchSegments(generation, m_itemId);
    setupTrickplay();

    if (m_video) {
        configureMpv();
        loadMedia(generation);
    } else {
        m_awaitingVideo = true;
    }
}

void PlaybackController::configureMpv()
{
    if (!m_video) {
        return;
    }

    if (m_externalUrl.isEmpty()) {
        const QByteArray authorization = ApiClient::makeAuthorizationHeader(
            m_config->deviceId(), m_config->accessToken(), QStringLiteral(REEL_VERSION));
        m_video->setPropertyBlocking(
            QStringLiteral("http-header-fields"),
            QVariantList{ QStringLiteral("Authorization: ") + QString::fromUtf8(authorization) });
    } else {
        m_video->setPropertyBlocking(QStringLiteral("http-header-fields"), QVariantList{});
    }
    m_video->setPropertyBlocking(QStringLiteral("hwdec"), QStringLiteral("auto-safe"));
    m_video->setPropertyBlocking(QStringLiteral("keep-open"), QStringLiteral("no"));
    m_video->setPropertyBlocking(QStringLiteral("sub-auto"), QStringLiteral("no"));
    m_video->setPropertyBlocking(QStringLiteral("audio-file-auto"), QStringLiteral("no"));
    m_video->setPropertyBlocking(QStringLiteral("cache"), QStringLiteral("auto"));
    m_video->setPropertyBlocking(QStringLiteral("demuxer-max-bytes"), QStringLiteral("64MiB"));
    m_video->setPropertyBlocking(QStringLiteral("demuxer-max-back-bytes"), QStringLiteral("16MiB"));
    m_video->setPropertyBlocking(QStringLiteral("network-timeout"), 30);
    m_video->setPropertyBlocking(QStringLiteral("sid"), QStringLiteral("no"));
    m_video->setPropertyBlocking(QStringLiteral("aid"), QStringLiteral("auto"));
    m_video->setPropertyBlocking(QStringLiteral("pause"), false);
    m_video->setPropertyBlocking(QStringLiteral("volume"), m_volume);
    m_video->setPropertyBlocking(QStringLiteral("mute"), false);
    m_video->setPropertyBlocking(QStringLiteral("audio-pitch-correction"), true);
    m_video->setPropertyBlocking(QStringLiteral("speed"), m_playbackSpeed);
    m_video->setPropertyBlocking(QStringLiteral("video-aspect-override"),
                                 aspectOverrideValue(m_aspectMode));
    m_video->setPropertyBlocking(QStringLiteral("video-zoom"), m_videoZoom);
    applyAudioOptions();
    applyHdrOptions();
    applySubtitleOptions();
}

void PlaybackController::applyAudioOptions()
{
    if (!m_video) {
        return;
    }
    m_video->setPropertyBlocking(QStringLiteral("audio-spdif"),
                                 m_config->audioPassthrough() ? audioSpdifValue()
                                                              : QString());
    m_video->setPropertyBlocking(QStringLiteral("audio-exclusive"),
                                 m_config->audioExclusive());
}

void PlaybackController::applyHdrOptions()
{
    if (!m_video) {
        return;
    }
    m_video->setPropertyBlocking(QStringLiteral("tone-mapping"),
                                 hdrToneMappingValue(m_config->hdrToneMapping()));
    m_video->setPropertyBlocking(QStringLiteral("hdr-compute-peak"),
                                 hdrComputePeakValue(m_config->hdrToneMapping()));
    m_video->setPropertyBlocking(QStringLiteral("target-peak"), QStringLiteral("auto"));
    m_video->setPropertyBlocking(QStringLiteral("target-colorspace-hint"),
                                 QStringLiteral("auto"));
}

void PlaybackController::applySubtitleOptions()
{
    if (!m_video) {
        return;
    }
    m_video->setPropertyBlocking(QStringLiteral("sub-delay"), m_subtitleDelay);
    m_video->setPropertyBlocking(
        QStringLiteral("sub-scale"),
        subtitleScaleValue(m_config->subtitleSize()));
    m_video->setPropertyBlocking(
        QStringLiteral("sub-back-color"),
        subtitleBackgroundValue(m_config->subtitleBackground()));
    m_video->setPropertyBlocking(
        QStringLiteral("sub-pos"),
        subtitlePositionValue(m_config->subtitlePosition()));
}

void PlaybackController::loadMedia(int generation)
{
    if (generation != m_generation || !m_video) {
        return;
    }

    QString url;
    if (!m_externalUrl.isEmpty()) {
        url = m_externalUrl;
    } else if (m_source.playLocal) {
        url = QUrl::fromLocalFile(m_source.path).toString(QUrl::FullyEncoded);
    } else if (m_source.playMethod == QStringLiteral("DirectPlay")) {
        QUrl streamUrl(m_config->serverUrl());
        QString basePath = streamUrl.path();
        while (basePath.endsWith(QLatin1Char('/'))) {
            basePath.chop(1);
        }
        streamUrl.setPath(basePath + QStringLiteral("/Videos/") + m_itemId
                          + QStringLiteral("/stream"));

        QUrlQuery query;
        query.addQueryItem(QStringLiteral("static"), QStringLiteral("true"));
        query.addQueryItem(QStringLiteral("mediaSourceId"), m_source.mediaSourceId);
        if (!m_playSessionId.isEmpty()) {
            query.addQueryItem(QStringLiteral("playSessionId"), m_playSessionId);
        }
        streamUrl.setQuery(query);
        url = streamUrl.toString(QUrl::FullyEncoded);
    } else {
        url = resolveTranscodingUrl(m_config->serverUrl(), m_source.transcodingUrl);
    }

    if (url.isEmpty()) {
        setError(QStringLiteral("The server did not return a playable stream URL."));
        setLoading(false);
        setActive(true);
        return;
    }

    m_video->load(url);
}

void PlaybackController::onFileLoaded()
{
    if (!m_active || !m_video) {
        return;
    }

    mapTracks();
    applyPreferredTracks();

    if (m_startTicks > 0) {
        m_video->seekAbsolute(static_cast<double>(m_startTicks) / ticksPerSecond);
        setPosition(static_cast<double>(m_startTicks) / ticksPerSecond);
    }

    addExternalSubtitles();

    setLoading(false);
    if (!m_startReported) {
        m_startReported = true;
        if (!m_itemId.isEmpty()) {
            reportPlaying();
            beginProgressReporting();
        }
    }

    QTimer::singleShot(1500, this, [this] { logTechnicalDetails(); });
}

void PlaybackController::onEndFile(const QString &reason)
{
    if (m_stopping || !m_active) {
        return;
    }

    stopProgressReporting();

    if (reason == QStringLiteral("error")) {
        const bool canRetryWithTranscode = !m_forceTranscode
            && !m_config->isDirectPlayOnly()
            && m_source.playMethod != QStringLiteral("Transcode")
            && m_source.supportsTranscoding
            && !m_source.transcodingUrl.isEmpty()
            && !m_itemId.isEmpty();
        if (canRetryWithTranscode) {
            reportStopped();
            const qint64 resumeTicks = m_position > 0.5
                ? secondsToTicks(m_position)
                : m_startTicks;
            startItem(m_itemId, resumeTicks, true);
            return;
        }

        reportStopped();
        setError(QStringLiteral("Playback failed. The file may be unavailable."));
        setLoading(false);
        return;
    }

    reportStopped();

    const bool isEpisode = m_item.type == QStringLiteral("Episode");
    if (isEpisode && !m_item.seriesId.isEmpty()) {
        if (m_upNext.isEmpty()) {
            fetchNextEpisode();
        }
        return;
    }

    setActive(false);
    m_startReported = false;
    emitFinished();
}

void PlaybackController::onTracksChanged()
{
    if (!m_video || !m_active) {
        return;
    }
    mapTracks();
    if (!m_preferredApplied) {
        applyPreferredTracks();
    }
}

void PlaybackController::mapTracks()
{
    if (!m_video) {
        return;
    }

    const QVariantList mpvTracks = m_video->tracks();
    if (mpvTracks.isEmpty()) {
        return;
    }

    QVariantList audio;
    QVariantList subtitles;

    const auto findStream = [this](const QString &type, const QVariantMap &track) {
        const int srcId = track.value(QStringLiteral("srcid")).toInt();
        const QString language =
            track.value(QStringLiteral("lang")).toString().toLower();
        const QString title = track.value(QStringLiteral("title")).toString();
        const bool external = track.value(QStringLiteral("external")).toBool();

        if (!external) {
            for (const Stream &stream : std::as_const(m_source.streams)) {
                if (stream.type == type && srcId >= 0 && stream.index == srcId) {
                    return stream;
                }
            }
        } else {
            for (const Stream &stream : std::as_const(m_source.streams)) {
                if (stream.type == type && stream.external && !title.isEmpty()
                    && stream.title.compare(title, Qt::CaseInsensitive) == 0) {
                    return stream;
                }
            }
        }
        for (const Stream &stream : std::as_const(m_source.streams)) {
            if (stream.type != type) {
                continue;
            }
            if (!language.isEmpty() && stream.language.toLower() == language) {
                return stream;
            }
        }
        return Stream();
    };

    for (const QVariant &value : mpvTracks) {
        const QVariantMap track = value.toMap();
        const QString type = track.value(QStringLiteral("type")).toString();
        if (type != QStringLiteral("audio") && type != QStringLiteral("sub")) {
            continue;
        }

        const QString serverType =
            type == QStringLiteral("audio") ? QStringLiteral("Audio") : QStringLiteral("Subtitle");
        const Stream stream = findStream(serverType, track);
        const int mpvId = track.value(QStringLiteral("id")).toInt();
        const bool selected = track.value(QStringLiteral("selected")).toBool();

        QVariantMap entry;
        entry.insert(QStringLiteral("mpvId"), mpvId);
        const QString language = stream.language.isEmpty()
            ? track.value(QStringLiteral("lang")).toString()
            : stream.language;
        const QString title = stream.title.isEmpty()
            ? track.value(QStringLiteral("title")).toString()
            : stream.title;
        entry.insert(QStringLiteral("language"), language);
        entry.insert(QStringLiteral("languageName"), languageDisplayName(language));
        entry.insert(QStringLiteral("title"), title);
        if (entry.value(QStringLiteral("title")).toString().isEmpty()) {
            entry.insert(QStringLiteral("title"),
                         type == QStringLiteral("audio")
                             ? QStringLiteral("Audio %1").arg(audio.size() + 1)
                             : QStringLiteral("Subtitle %1").arg(subtitles.size() + 1));
        }
        entry.insert(QStringLiteral("codec"),
                     stream.codec.isEmpty() ? track.value(QStringLiteral("codec")).toString()
                                            : stream.codec);
        entry.insert(QStringLiteral("external"),
                     stream.external || track.value(QStringLiteral("external")).toBool());
        entry.insert(QStringLiteral("default"), stream.isDefault);
        entry.insert(QStringLiteral("streamIndex"), stream.index);
        entry.insert(QStringLiteral("selected"), selected);

        if (type == QStringLiteral("audio")) {
            audio.append(entry);
        } else {
            subtitles.append(entry);
        }
    }

    setAudioTracks(audio);
    setSubtitleTracks(subtitles);
    m_tracksMapped = true;

    const auto selectedIndexOf = [](const QVariantList &list) {
        for (int i = 0; i < list.size(); ++i) {
            if (list.at(i).toMap().value(QStringLiteral("selected")).toBool()) {
                return i;
            }
        }
        return -1;
    };
    setAudioTrackIndex(selectedIndexOf(audio));
    setSubtitleTrackIndex(selectedIndexOf(subtitles));
}

void PlaybackController::applyPreferredTracks()
{
    if (!m_tracksMapped || m_preferredApplied || !m_video) {
        return;
    }
    m_preferredApplied = true;

    const QString audioLanguage = m_config->preferredAudioLanguage();
    if (!audioLanguage.isEmpty()) {
        for (int i = 0; i < m_audioTracks.size(); ++i) {
            const QVariantMap track = m_audioTracks.at(i).toMap();
            const QString language = track.value(QStringLiteral("language")).toString().toLower();
            const QString title = track.value(QStringLiteral("title")).toString().toLower();
            if (language.startsWith(audioLanguage) || title.contains(audioLanguage)) {
                selectAudio(i);
                break;
            }
        }
    }

    const QString subtitleLanguage = m_config->preferredSubtitleLanguage();
    int subtitleIndex = -1;
    if (!subtitleLanguage.isEmpty()) {
        for (int i = 0; i < m_subtitleTracks.size(); ++i) {
            const QVariantMap track = m_subtitleTracks.at(i).toMap();
            const QString language = track.value(QStringLiteral("language")).toString().toLower();
            const QString title = track.value(QStringLiteral("title")).toString().toLower();
            if (language.startsWith(subtitleLanguage) || title.contains(subtitleLanguage)) {
                subtitleIndex = i;
                break;
            }
        }
    }
    selectSubtitle(subtitleIndex);
}

void PlaybackController::addExternalSubtitles()
{
    if (m_externalSubtitlesAdded || !m_video) {
        return;
    }
    m_externalSubtitlesAdded = true;

    const QString base = m_config->serverUrl();
    for (const Stream &stream : std::as_const(m_source.streams)) {
        if (stream.type != QStringLiteral("Subtitle") || !stream.external) {
            continue;
        }
        QString deliveryPath = stream.deliveryUrl;
        if (deliveryPath.isEmpty() && stream.index >= 0) {
            const QString mediaSourceId = m_source.mediaSourceId.isEmpty()
                ? m_itemId : m_source.mediaSourceId;
            deliveryPath = QStringLiteral("/Videos/%1/%2/Subtitles/%3/Stream.%4")
                .arg(m_itemId, mediaSourceId)
                .arg(stream.index)
                .arg(subtitleFormat(stream.codec));
        }
        if (deliveryPath.isEmpty()) {
            continue;
        }
        QUrl url(base);
        QString basePath = url.path();
        while (basePath.endsWith(QLatin1Char('/'))) {
            basePath.chop(1);
        }
        if (!deliveryPath.startsWith(QLatin1Char('/'))) {
            deliveryPath.prepend(QLatin1Char('/'));
        }
        url.setPath(basePath + deliveryPath);
        m_video->addSubtitle(url.toString(QUrl::FullyEncoded), stream.title, stream.language);
    }
}

void PlaybackController::logTechnicalDetails()
{
    if (!m_video) {
        return;
    }
    const QString hwdec = m_video->hwdecCurrent().isEmpty()
        ? m_video->getProperty(QStringLiteral("hwdec-current")).toString()
        : m_video->hwdecCurrent();
    const QString video = m_video->videoCodec();
    const QString audio = m_video->audioCodec();
    qInfo().noquote() << "Reel playback:" << (m_source.playLocal ? "local" : "stream")
                      << "method=" << (m_playMethod.isEmpty() ? "unknown" : m_playMethod)
                      << "quality=" << m_config->playbackQuality()
                      << "source-bitrate=" << m_sourceBitrate
                      << "sub-delay=" << m_subtitleDelay
                      << "chapters=" << m_chapters.size()
                      << "hwdec-current=" << (hwdec.isEmpty() ? "unknown" : hwdec)
                      << "video-codec=" << (video.isEmpty() ? "unknown" : video)
                      << "audio-codec=" << (audio.isEmpty() ? "unknown" : audio)
                      << "cache=" << m_video->getProperty(QStringLiteral("cache")).toString()
                      << "demuxer-max-bytes="
                      << m_video->getProperty(QStringLiteral("demuxer-max-bytes")).toString()
                      << "demuxer-max-back-bytes="
                      << m_video->getProperty(QStringLiteral("demuxer-max-back-bytes")).toString();
}

void PlaybackController::beginProgressReporting()
{
    m_lastReportedTicks = -1;
    m_progressTimer->start();
}

void PlaybackController::stopProgressReporting()
{
    m_progressTimer->stop();
}

void PlaybackController::reportPlaying()
{
    if (!m_startReported || m_itemId.isEmpty()) {
        return;
    }

    const QJsonObject body = playbackReport(
        m_itemId, m_source.mediaSourceId, m_playSessionId,
        secondsToTicks(m_position), false, m_volume,
        currentAudioStreamIndex(), currentSubtitleStreamIndex(), m_source.playMethod);
    m_api->post(QStringLiteral("/Sessions/Playing"), body,
                [](const ApiClient::Response &response) {
                    if (!response.ok()) {
                        qWarning().noquote() << "Playback start report failed:" << response.status
                                             << response.message;
                    }
                });
}

void PlaybackController::reportProgress(bool force)
{
    if (!m_startReported || m_itemId.isEmpty()) {
        return;
    }

    const qint64 ticks = secondsToTicks(m_position);
    if (!force && ticks == m_lastReportedTicks) {
        return;
    }
    m_lastReportedTicks = ticks;

    const QJsonObject body = playbackReport(
        m_itemId, m_source.mediaSourceId, m_playSessionId, ticks,
        m_paused, m_volume, currentAudioStreamIndex(), currentSubtitleStreamIndex(),
        m_source.playMethod);
    m_api->post(QStringLiteral("/Sessions/Playing/Progress"), body,
                [](const ApiClient::Response &response) {
                    if (!response.ok()) {
                        qWarning().noquote() << "Playback progress report failed:" << response.status
                                             << response.message;
                    }
                });
}

void PlaybackController::reportStopped()
{
    if (!m_startReported || m_itemId.isEmpty()) {
        return;
    }

    const qint64 ticks = secondsToTicks(m_position > 0.0 ? m_position
                                                         : static_cast<double>(m_lastReportedTicks)
                                                               / ticksPerSecond);
    const QJsonObject body = playbackReport(
        m_itemId, m_source.mediaSourceId, m_playSessionId, ticks,
        m_paused, m_volume, currentAudioStreamIndex(), currentSubtitleStreamIndex(),
        m_source.playMethod);
    m_api->post(QStringLiteral("/Sessions/Playing/Stopped"), body,
                [](const ApiClient::Response &response) {
                    if (!response.ok()) {
                        qWarning().noquote() << "Playback stop report failed:" << response.status
                                             << response.message;
                    }
                });
    m_startReported = false;
}

void PlaybackController::setupTrickplay()
{
    TrickplayInfo info;
    QString sourceId;
    if (!m_itemJson.isEmpty()) {
        info = parseTrickplayInfo(m_itemJson, m_source.mediaSourceId, &sourceId);
    }

    const bool available = info.isValid();
    const bool changed = m_trickplayAvailable != available
        || m_trickplayItemId != m_itemId
        || m_trickplaySourceId != sourceId;
    m_trickplay = info;
    m_trickplayAvailable = available;
    m_trickplayItemId = available ? m_itemId : QString();
    m_trickplaySourceId = available ? sourceId : QString();
    if (changed) {
        emit trickplayChanged();
    }
}

void PlaybackController::fetchSegments(int generation, const QString &itemId)
{
    if (itemId.isEmpty()) {
        return;
    }
    m_api->get(QStringLiteral("/MediaSegments/") + itemId,
               [this, generation](const ApiClient::Response &response) {
                   if (generation != m_generation || !m_active) {
                       return;
                   }
                   if (!response.ok()) {
                       return;
                   }
                   m_segments = parseMediaSegments(response.json.object());
                   m_activeSegment = -1;
                   updateSegmentState();
               });
}

void PlaybackController::updateSegmentState()
{
    const qint64 ticks = secondsToTicks(m_position);
    int active = -1;
    for (int i = 0; i < m_segments.size(); ++i) {
        if (m_segments.at(i).contains(ticks)) {
            active = i;
            break;
        }
    }
    if (active == m_activeSegment) {
        return;
    }
    m_activeSegment = active;

    const bool visible = active >= 0 && !m_segments.at(active).actionLabel().isEmpty();
    const QString label = visible ? m_segments.at(active).actionLabel() : QString();
    if (m_skipVisible != visible || m_skipLabel != label) {
        m_skipVisible = visible;
        m_skipLabel = label;
        emit skipChanged();
    }

    if (visible && m_segments.at(active).isCredits()
        && m_item.type == QStringLiteral("Episode") && !m_creditsTriggered) {
        m_creditsTriggered = true;
        if (m_upNext.isEmpty()) {
            fetchNextEpisode();
        }
    }
}

void PlaybackController::fetchNextEpisode()
{
    if (!m_nextEpisode.id.isEmpty()) {
        showUpNext(m_nextEpisode);
        return;
    }
    if (m_neighborsLoaded) {
        setActive(false);
        m_startReported = false;
        emitFinished();
        return;
    }
    m_pendingUpNext = true;
    fetchEpisodeNeighbors(m_generation);
}

void PlaybackController::fetchEpisodeNeighbors(int generation)
{
    if (m_item.seriesId.isEmpty()) {
        return;
    }

    QUrlQuery query;
    query.addQueryItem(QStringLiteral("userId"), m_config->userId());
    query.addQueryItem(
        QStringLiteral("fields"),
        QStringLiteral("Overview,RunTimeTicks,ImageTags,BackdropImageTags,ParentBackdropImageTags,"
                       "ParentBackdropItemId,ParentThumbImageTag,ParentThumbItemId,"
                       "ParentPrimaryImageItemId,ParentPrimaryImageTag,SeriesPrimaryImageTag,"
                       "SeriesId,SeriesName,SeasonId,SeasonName,IndexNumber,ParentIndexNumber,"
                       "UserData,Type"));
    query.addQueryItem(QStringLiteral("enableUserData"), QStringLiteral("true"));
    query.addQueryItem(QStringLiteral("enableImages"), QStringLiteral("true"));
    query.addQueryItem(QStringLiteral("enableImageTypes"), QStringLiteral("Primary,Backdrop"));
    query.addQueryItem(QStringLiteral("sortBy"),
                       QStringLiteral("ParentIndexNumber,IndexNumber"));

    m_api->get(QStringLiteral("/Shows/") + m_item.seriesId + QStringLiteral("/Episodes"), query,
               [this, generation](const ApiClient::Response &response) {
                   if (generation != m_generation || !m_active) {
                       return;
                   }

                   MediaItem previous;
                   MediaItem next;
                   if (response.ok()) {
                       QVector<MediaItem> episodes;
                       for (const QJsonValue &value :
                            response.json.object().value(QStringLiteral("Items")).toArray()) {
                           const MediaItem candidate = MediaItem::fromJson(value.toObject());
                           if (!candidate.id.isEmpty()) {
                               episodes.append(candidate);
                           }
                       }
                       for (int i = 0; i < episodes.size(); ++i) {
                           if (episodes.at(i).id != m_item.id) {
                               continue;
                           }
                           if (i > 0) {
                               previous = episodes.at(i - 1);
                           }
                           if (i + 1 < episodes.size()) {
                               next = episodes.at(i + 1);
                           }
                           break;
                       }
                   }

                   m_previousEpisode = previous;
                   m_nextEpisode = next;
                   m_nextEpisodeId = next.id;
                   m_neighborsLoaded = true;
                   emit episodeNeighborsChanged();

                   if (m_pendingUpNext) {
                       m_pendingUpNext = false;
                       if (!m_nextEpisode.id.isEmpty()) {
                           showUpNext(m_nextEpisode);
                       } else {
                           setActive(false);
                           m_startReported = false;
                           emitFinished();
                       }
                   }
               });
}

void PlaybackController::showUpNext(const MediaItem &item)
{
    m_nextEpisode = item;
    m_nextEpisodeId = item.id;
    QString title = item.seriesName.isEmpty() ? item.name : item.seriesName;
    QString subtitle = item.name;
    const QString label = item.seasonEpisodeLabel();
    if (!label.isEmpty()) {
        subtitle = label + QStringLiteral(" · ") + item.name;
    }

    QVariantMap map;
    map.insert(QStringLiteral("itemId"), item.id);
    map.insert(QStringLiteral("title"), title);
    map.insert(QStringLiteral("subtitle"), subtitle);
    map.insert(QStringLiteral("overview"), item.overview);
    map.insert(QStringLiteral("imageItemId"), imageItemFor(item));
    map.insert(QStringLiteral("imageTag"), imageTagFor(item));
    map.insert(QStringLiteral("isBackdrop"), !item.backdropTag.isEmpty());
    setUpNextMap(map);
    setUpNextSeconds(10);
    m_upNextTimer->start();
}

void PlaybackController::clearUpNext()
{
    if (m_upNextTimer) {
        m_upNextTimer->stop();
    }
    if (!m_upNext.isEmpty() || m_upNextSeconds != 0) {
        m_upNext.clear();
        m_nextEpisodeId.clear();
        m_upNextSeconds = 0;
        emit upNextChanged();
        emit upNextSecondsChanged();
    }
}

void PlaybackController::setError(const QString &message)
{
    if (m_errorMessage == message) {
        return;
    }
    m_errorMessage = message;
    emit errorMessageChanged();
}

void PlaybackController::setLoading(bool loading)
{
    if (m_loading == loading) {
        return;
    }
    m_loading = loading;
    emit loadingChanged();
}

void PlaybackController::setActive(bool active)
{
    if (m_active == active) {
        return;
    }
    m_active = active;
    emit activeChanged();
}

void PlaybackController::setPaused(bool paused)
{
    if (m_paused == paused) {
        return;
    }
    m_paused = paused;
    emit pausedChanged();
}

void PlaybackController::setMetadata(const MediaItem &item, const Source &source)
{
    QString title = item.name;
    QString subtitle;
    if (item.type == QStringLiteral("Episode")) {
        title = item.seriesName.isEmpty() ? item.name : item.seriesName;
        const QString label = item.seasonEpisodeLabel();
        subtitle = label.isEmpty() ? item.name : label + QStringLiteral(" · ") + item.name;
    } else {
        const QString meta = item.metaLine();
        if (!meta.isEmpty()) {
            subtitle = meta;
        }
    }

    const QString badge = source.playLocal
        ? QStringLiteral("LOCAL")
        : source.playMethod == QStringLiteral("Transcode")
            ? QStringLiteral("TRANSCODE")
            : QStringLiteral("STREAM");
    if (m_title == title && m_subtitle == subtitle && m_badge == badge) {
        return;
    }

    m_title = title;
    m_subtitle = subtitle;
    m_badge = badge;
    emit metadataChanged();
}

void PlaybackController::setDuration(double duration)
{
    if (qFuzzyCompare(m_duration, duration)) {
        return;
    }
    m_duration = duration;
    emit durationChanged();
    emit clockChanged();
}

void PlaybackController::setPosition(double position)
{
    if (qFuzzyCompare(m_position + 1.0, position + 1.0)) {
        return;
    }
    m_position = position;
    emit positionChanged();
    updateSegmentState();
    updateCurrentChapter();
    emit clockChanged();
}

void PlaybackController::updateCurrentChapter()
{
    const int index = chapterIndexAt(m_chapters, secondsToTicks(m_position));
    if (m_currentChapter == index) {
        return;
    }
    m_currentChapter = index;
    emit currentChapterChanged();
}

void PlaybackController::setAudioTracks(const QVariantList &tracks)
{
    if (m_audioTracks == tracks) {
        return;
    }
    m_audioTracks = tracks;
    emit tracksChanged();
}

void PlaybackController::setSubtitleTracks(const QVariantList &tracks)
{
    if (m_subtitleTracks == tracks) {
        return;
    }
    m_subtitleTracks = tracks;
    emit tracksChanged();
}

void PlaybackController::setAudioTrackIndex(int index)
{
    if (m_audioTrackIndex == index) {
        return;
    }
    m_audioTrackIndex = index;
    emit tracksChanged();
}

void PlaybackController::setSubtitleTrackIndex(int index)
{
    if (m_subtitleTrackIndex == index) {
        return;
    }
    m_subtitleTrackIndex = index;
    emit tracksChanged();
}

void PlaybackController::setVolumeInternal(int volume)
{
    if (m_volume == volume) {
        return;
    }
    m_volume = volume;
    emit volumeChanged();
}

void PlaybackController::setMutedInternal(bool muted)
{
    if (m_muted == muted) {
        return;
    }
    m_muted = muted;
    emit mutedChanged();
}

void PlaybackController::setHwdec(const QString &hwdec)
{
    if (m_hwdec == hwdec) {
        return;
    }
    m_hwdec = hwdec;
    emit technicalChanged();
}

void PlaybackController::setUpNextMap(const QVariantMap &map)
{
    if (m_upNext == map) {
        return;
    }
    m_upNext = map;
    emit upNextChanged();
}

void PlaybackController::setUpNextSeconds(int seconds)
{
    const int clamped = qMax(0, seconds);
    if (m_upNextSeconds == clamped) {
        return;
    }
    m_upNextSeconds = clamped;
    emit upNextSecondsChanged();
    if (clamped == 0) {
        emit upNextChanged();
    }
}

void PlaybackController::emitFinished()
{
    if (m_finishedEmitted) {
        return;
    }
    m_finishedEmitted = true;
    emit finished();
}

int PlaybackController::currentAudioStreamIndex() const
{
    if (m_audioTrackIndex < 0 || m_audioTrackIndex >= m_audioTracks.size()) {
        return -1;
    }
    return m_audioTracks.at(m_audioTrackIndex).toMap()
        .value(QStringLiteral("streamIndex")).toInt();
}

int PlaybackController::currentSubtitleStreamIndex() const
{
    if (m_subtitleTrackIndex < 0 || m_subtitleTrackIndex >= m_subtitleTracks.size()) {
        return -1;
    }
    return m_subtitleTracks.at(m_subtitleTrackIndex).toMap()
        .value(QStringLiteral("streamIndex")).toInt();
}

QJsonObject PlaybackController::playbackReport(const QString &itemId,
                                               const QString &mediaSourceId,
                                               const QString &playSessionId,
                                               qint64 positionTicks,
                                               bool paused,
                                               int volume,
                                               int audioIndex,
                                               int subtitleIndex,
                                               const QString &method)
{
    QJsonObject body;
    body.insert(QStringLiteral("ItemId"), itemId);
    if (!mediaSourceId.isEmpty()) {
        body.insert(QStringLiteral("MediaSourceId"), mediaSourceId);
    }
    if (!playSessionId.isEmpty()) {
        body.insert(QStringLiteral("PlaySessionId"), playSessionId);
    }
    body.insert(QStringLiteral("PositionTicks"), positionTicks);
    body.insert(QStringLiteral("CanSeek"), true);
    body.insert(QStringLiteral("IsPaused"), paused);
    body.insert(QStringLiteral("IsMuted"), false);
    body.insert(QStringLiteral("PlayMethod"),
                method.isEmpty() ? QStringLiteral("DirectPlay") : method);
    body.insert(QStringLiteral("RepeatMode"), QStringLiteral("RepeatNone"));
    body.insert(QStringLiteral("VolumeLevel"), volume);
    if (audioIndex >= 0) {
        body.insert(QStringLiteral("AudioStreamIndex"), audioIndex);
    }
    if (subtitleIndex >= 0) {
        body.insert(QStringLiteral("SubtitleStreamIndex"), subtitleIndex);
    }
    return body;
}

QString PlaybackController::streamLanguage(const QJsonObject &stream)
{
    return stream.value(QStringLiteral("Language")).toString();
}

QString PlaybackController::streamTitle(const QJsonObject &stream)
{
    QString title = stream.value(QStringLiteral("DisplayTitle")).toString();
    if (title.isEmpty()) {
        title = stream.value(QStringLiteral("Title")).toString();
    }
    return title;
}

QString PlaybackController::languageDisplayName(const QString &code)
{
    static const QHash<QString, QString> names{
        { QStringLiteral("eng"), QStringLiteral("English") },
        { QStringLiteral("en"), QStringLiteral("English") },
        { QStringLiteral("jpn"), QStringLiteral("Japanese") },
        { QStringLiteral("ja"), QStringLiteral("Japanese") },
        { QStringLiteral("spa"), QStringLiteral("Spanish") },
        { QStringLiteral("es"), QStringLiteral("Spanish") },
        { QStringLiteral("fre"), QStringLiteral("French") },
        { QStringLiteral("fra"), QStringLiteral("French") },
        { QStringLiteral("fr"), QStringLiteral("French") },
        { QStringLiteral("ger"), QStringLiteral("German") },
        { QStringLiteral("deu"), QStringLiteral("German") },
        { QStringLiteral("de"), QStringLiteral("German") },
        { QStringLiteral("ita"), QStringLiteral("Italian") },
        { QStringLiteral("it"), QStringLiteral("Italian") },
        { QStringLiteral("por"), QStringLiteral("Portuguese") },
        { QStringLiteral("pt"), QStringLiteral("Portuguese") },
        { QStringLiteral("rus"), QStringLiteral("Russian") },
        { QStringLiteral("ru"), QStringLiteral("Russian") },
        { QStringLiteral("kor"), QStringLiteral("Korean") },
        { QStringLiteral("ko"), QStringLiteral("Korean") },
        { QStringLiteral("chi"), QStringLiteral("Chinese") },
        { QStringLiteral("zho"), QStringLiteral("Chinese") },
        { QStringLiteral("zh"), QStringLiteral("Chinese") },
        { QStringLiteral("ara"), QStringLiteral("Arabic") },
        { QStringLiteral("ar"), QStringLiteral("Arabic") },
        { QStringLiteral("hin"), QStringLiteral("Hindi") },
        { QStringLiteral("hi"), QStringLiteral("Hindi") },
        { QStringLiteral("dut"), QStringLiteral("Dutch") },
        { QStringLiteral("nld"), QStringLiteral("Dutch") },
        { QStringLiteral("nl"), QStringLiteral("Dutch") },
        { QStringLiteral("swe"), QStringLiteral("Swedish") },
        { QStringLiteral("sv"), QStringLiteral("Swedish") },
        { QStringLiteral("nor"), QStringLiteral("Norwegian") },
        { QStringLiteral("no"), QStringLiteral("Norwegian") },
        { QStringLiteral("dan"), QStringLiteral("Danish") },
        { QStringLiteral("da"), QStringLiteral("Danish") },
        { QStringLiteral("fin"), QStringLiteral("Finnish") },
        { QStringLiteral("fi"), QStringLiteral("Finnish") },
        { QStringLiteral("pol"), QStringLiteral("Polish") },
        { QStringLiteral("pl"), QStringLiteral("Polish") },
        { QStringLiteral("tur"), QStringLiteral("Turkish") },
        { QStringLiteral("tr"), QStringLiteral("Turkish") },
        { QStringLiteral("tha"), QStringLiteral("Thai") },
        { QStringLiteral("th"), QStringLiteral("Thai") },
        { QStringLiteral("vie"), QStringLiteral("Vietnamese") },
        { QStringLiteral("vi"), QStringLiteral("Vietnamese") },
        { QStringLiteral("ind"), QStringLiteral("Indonesian") },
        { QStringLiteral("id"), QStringLiteral("Indonesian") },
        { QStringLiteral("ukr"), QStringLiteral("Ukrainian") },
        { QStringLiteral("uk"), QStringLiteral("Ukrainian") },
        { QStringLiteral("cze"), QStringLiteral("Czech") },
        { QStringLiteral("ces"), QStringLiteral("Czech") },
        { QStringLiteral("cs"), QStringLiteral("Czech") },
        { QStringLiteral("hun"), QStringLiteral("Hungarian") },
        { QStringLiteral("hu"), QStringLiteral("Hungarian") },
        { QStringLiteral("gre"), QStringLiteral("Greek") },
        { QStringLiteral("ell"), QStringLiteral("Greek") },
        { QStringLiteral("el"), QStringLiteral("Greek") },
        { QStringLiteral("heb"), QStringLiteral("Hebrew") },
        { QStringLiteral("he"), QStringLiteral("Hebrew") },
        { QStringLiteral("rum"), QStringLiteral("Romanian") },
        { QStringLiteral("ron"), QStringLiteral("Romanian") },
        { QStringLiteral("ro"), QStringLiteral("Romanian") },
    };
    const QString normalized = code.trimmed().toLower();
    return names.value(normalized, code.trimmed());
}

QString PlaybackController::imageTagFor(const MediaItem &item)
{
    if (!item.backdropTag.isEmpty()) {
        return item.backdropTag;
    }
    if (!item.thumbTag.isEmpty()) {
        return item.thumbTag;
    }
    return item.posterTag;
}

QString PlaybackController::imageItemFor(const MediaItem &item)
{
    if (!item.backdropTag.isEmpty()) {
        return item.backdropItemId;
    }
    if (!item.thumbTag.isEmpty()) {
        return item.thumbItemId;
    }
    return item.posterItemId;
}
