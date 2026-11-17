#pragma once

#include "core/chapters.h"
#include "core/mediasegments.h"
#include "core/trickplay.h"
#include "models/mediaitem.h"

#include <QJsonObject>
#include <QObject>
#include <QPointer>
#include <QVariantList>
#include <QVariantMap>
#include <QVector>

class ApiClient;
class ConfigStore;
class MpvItem;
class QTimer;

class PlaybackController : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool active READ isActive NOTIFY activeChanged)
    Q_PROPERTY(bool loading READ isLoading NOTIFY loadingChanged)
    Q_PROPERTY(bool paused READ isPaused NOTIFY pausedChanged)
    Q_PROPERTY(double position READ position NOTIFY positionChanged)
    Q_PROPERTY(double duration READ duration NOTIFY durationChanged)
    Q_PROPERTY(int volume READ volume WRITE setVolume NOTIFY volumeChanged)
    Q_PROPERTY(bool muted READ isMuted NOTIFY mutedChanged)
    Q_PROPERTY(QString title READ title NOTIFY metadataChanged)
    Q_PROPERTY(QString subtitle READ subtitle NOTIFY metadataChanged)
    Q_PROPERTY(QString badge READ badge NOTIFY metadataChanged)
    Q_PROPERTY(QString errorMessage READ errorMessage NOTIFY errorMessageChanged)
    Q_PROPERTY(QVariantList audioTracks READ audioTracks NOTIFY tracksChanged)
    Q_PROPERTY(QVariantList subtitleTracks READ subtitleTracks NOTIFY tracksChanged)
    Q_PROPERTY(int audioTrackIndex READ audioTrackIndex NOTIFY tracksChanged)
    Q_PROPERTY(int subtitleTrackIndex READ subtitleTrackIndex NOTIFY tracksChanged)
    Q_PROPERTY(QString hwdec READ hwdec NOTIFY technicalChanged)
    Q_PROPERTY(QString videoCodec READ videoCodec NOTIFY technicalChanged)
    Q_PROPERTY(QString audioCodec READ audioCodec NOTIFY technicalChanged)
    Q_PROPERTY(int videoWidth READ videoWidth NOTIFY technicalChanged)
    Q_PROPERTY(int videoHeight READ videoHeight NOTIFY technicalChanged)
    Q_PROPERTY(int droppedFrames READ droppedFrames NOTIFY droppedFramesChanged)
    Q_PROPERTY(QVariantMap upNext READ upNext NOTIFY upNextChanged)
    Q_PROPERTY(bool upNextVisible READ isUpNextVisible NOTIFY upNextChanged)
    Q_PROPERTY(int upNextSeconds READ upNextSeconds NOTIFY upNextSecondsChanged)
    Q_PROPERTY(bool skipButtonVisible READ isSkipButtonVisible NOTIFY skipChanged)
    Q_PROPERTY(QString skipLabel READ skipLabel NOTIFY skipChanged)
    Q_PROPERTY(int segmentCount READ segmentCount NOTIFY skipChanged)
    Q_PROPERTY(QString itemId READ itemId NOTIFY metadataChanged)
    Q_PROPERTY(QString artworkItemId READ artworkItemId NOTIFY metadataChanged)
    Q_PROPERTY(QString artworkTag READ artworkTag NOTIFY metadataChanged)
    Q_PROPERTY(QString artworkImageType READ artworkImageType NOTIFY metadataChanged)
    Q_PROPERTY(bool trickplayAvailable READ isTrickplayAvailable NOTIFY trickplayChanged)
    Q_PROPERTY(QVariantMap trickplayInfo READ trickplayInfo NOTIFY trickplayChanged)
    Q_PROPERTY(QString playbackQuality READ playbackQuality NOTIFY qualityChanged)
    Q_PROPERTY(QString qualityLabel READ qualityLabel NOTIFY qualityChanged)
    Q_PROPERTY(QVariantList qualityOptions READ qualityOptions CONSTANT)
    Q_PROPERTY(QString playMethod READ playMethod NOTIFY playbackMethodChanged)
    Q_PROPERTY(bool transcoded READ isTranscoded NOTIFY playbackMethodChanged)
    Q_PROPERTY(int sourceBitrate READ sourceBitrate NOTIFY playbackMethodChanged)
    Q_PROPERTY(QString transcodeReason READ transcodeReason NOTIFY playbackMethodChanged)
    Q_PROPERTY(double playbackSpeed READ playbackSpeed NOTIFY playbackSpeedChanged)
    Q_PROPERTY(QString playbackSpeedLabel READ playbackSpeedLabel NOTIFY playbackSpeedChanged)
    Q_PROPERTY(QVariantList playbackSpeedOptions READ playbackSpeedOptions CONSTANT)
    Q_PROPERTY(QString aspectMode READ aspectMode NOTIFY aspectModeChanged)
    Q_PROPERTY(QString aspectLabel READ aspectLabel NOTIFY aspectModeChanged)
    Q_PROPERTY(QVariantList aspectModes READ aspectModes CONSTANT)
    Q_PROPERTY(double videoZoom READ videoZoom NOTIFY videoZoomChanged)
    Q_PROPERTY(bool audioPassthrough READ audioPassthrough NOTIFY audioOptionsChanged)
    Q_PROPERTY(bool audioExclusive READ audioExclusive NOTIFY audioOptionsChanged)
    Q_PROPERTY(QString audioOutputMode READ audioOutputMode NOTIFY audioOptionsChanged)
    Q_PROPERTY(QString hdrToneMapping READ hdrToneMapping NOTIFY hdrToneMappingChanged)
    Q_PROPERTY(QString hdrToneMappingLabel READ hdrToneMappingLabel NOTIFY hdrToneMappingChanged)
    Q_PROPERTY(QVariantList hdrToneMappings READ hdrToneMappings CONSTANT)
    Q_PROPERTY(QString videoRange READ videoRange NOTIFY hdrChanged)
    Q_PROPERTY(QString videoRangeType READ videoRangeType NOTIFY hdrChanged)
    Q_PROPERTY(QString videoRangeLabel READ videoRangeLabel NOTIFY hdrChanged)
    Q_PROPERTY(bool hdrActive READ isHdrActive NOTIFY hdrChanged)
    Q_PROPERTY(double subtitleDelay READ subtitleDelay NOTIFY subtitleDelayChanged)
    Q_PROPERTY(QString subtitleSize READ subtitleSize NOTIFY subtitleStyleChanged)
    Q_PROPERTY(QString subtitleBackground READ subtitleBackground NOTIFY subtitleStyleChanged)
    Q_PROPERTY(QString subtitlePosition READ subtitlePosition NOTIFY subtitleStyleChanged)
    Q_PROPERTY(QString subtitleStyleLabel READ subtitleStyleLabel NOTIFY subtitleStyleChanged)
    Q_PROPERTY(QVariantList chapters READ chapters NOTIFY chaptersChanged)
    Q_PROPERTY(int currentChapter READ currentChapter NOTIFY currentChapterChanged)
    Q_PROPERTY(QString currentChapterName READ currentChapterName NOTIFY currentChapterChanged)
    Q_PROPERTY(QString timeDisplay READ timeDisplay NOTIFY timeDisplayChanged)
    Q_PROPERTY(QString endTimeLabel READ endTimeLabel NOTIFY clockChanged)
    Q_PROPERTY(int remainingSeconds READ remainingSeconds NOTIFY clockChanged)
    Q_PROPERTY(QVariantList bufferedRanges READ bufferedRanges NOTIFY bufferedRangesChanged)
    Q_PROPERTY(bool hasPreviousEpisode READ hasPreviousEpisode NOTIFY episodeNeighborsChanged)
    Q_PROPERTY(bool hasNextEpisode READ hasNextEpisode NOTIFY episodeNeighborsChanged)

public:
    explicit PlaybackController(ConfigStore *config, ApiClient *api, QObject *parent = nullptr);
    ~PlaybackController() override;

    bool isActive() const;
    bool isLoading() const;
    bool isPaused() const;
    double position() const;
    double duration() const;
    int volume() const;
    bool isMuted() const;
    QString title() const;
    QString subtitle() const;
    QString badge() const;
    QString errorMessage() const;
    QVariantList audioTracks() const;
    QVariantList subtitleTracks() const;
    int audioTrackIndex() const;
    int subtitleTrackIndex() const;
    QString hwdec() const;
    QString videoCodec() const;
    QString audioCodec() const;
    int videoWidth() const;
    int videoHeight() const;
    int droppedFrames() const;
    QVariantMap upNext() const;
    bool isUpNextVisible() const;
    int upNextSeconds() const;
    bool isSkipButtonVisible() const;
    QString skipLabel() const;
    int segmentCount() const;
    QString itemId() const;
    QString artworkItemId() const;
    QString artworkTag() const;
    QString artworkImageType() const;
    bool isTrickplayAvailable() const;
    QVariantMap trickplayInfo() const;
    QString playbackQuality() const;
    QString qualityLabel() const;
    QVariantList qualityOptions() const;
    QString playMethod() const;
    bool isTranscoded() const;
    int sourceBitrate() const;
    QString transcodeReason() const;
    double playbackSpeed() const;
    QString playbackSpeedLabel() const;
    QVariantList playbackSpeedOptions() const;
    QString aspectMode() const;
    QString aspectLabel() const;
    QVariantList aspectModes() const;
    double videoZoom() const;
    bool audioPassthrough() const;
    bool audioExclusive() const;
    QString audioOutputMode() const;
    QString hdrToneMapping() const;
    QString hdrToneMappingLabel() const;
    QVariantList hdrToneMappings() const;
    QString videoRange() const;
    QString videoRangeType() const;
    QString videoRangeLabel() const;
    bool isHdrActive() const;
    double subtitleDelay() const;
    QString subtitleSize() const;
    QString subtitleBackground() const;
    QString subtitlePosition() const;
    QString subtitleStyleLabel() const;
    QVariantList chapters() const;
    int currentChapter() const;
    QString currentChapterName() const;
    QString timeDisplay() const;
    QString endTimeLabel() const;
    int remainingSeconds() const;
    QVariantList bufferedRanges() const;
    bool hasPreviousEpisode() const;
    bool hasNextEpisode() const;

    Q_INVOKABLE void attachVideo(QObject *item);
    Q_INVOKABLE void play(const QString &itemId, qint64 startTicks);
    Q_INVOKABLE void playExternal(const QString &url,
                                  const QString &title,
                                  const QString &subtitle);
    Q_INVOKABLE void stop();
    Q_INVOKABLE void togglePause();
    Q_INVOKABLE void seekBy(double seconds);
    Q_INVOKABLE void seekTo(double seconds);
    Q_INVOKABLE void setVolume(int volume);
    Q_INVOKABLE void toggleMute();
    Q_INVOKABLE void cycleAudio();
    Q_INVOKABLE void cycleSubtitles();
    Q_INVOKABLE void selectAudio(int index);
    Q_INVOKABLE void selectSubtitle(int index);
    Q_INVOKABLE void setPlaybackQuality(const QString &quality);
    Q_INVOKABLE void setPlaybackSpeed(double speed);
    Q_INVOKABLE void adjustPlaybackSpeed(int direction);
    Q_INVOKABLE void setAspectMode(const QString &mode);
    Q_INVOKABLE void cycleAspectMode();
    Q_INVOKABLE void setVideoZoom(double zoom);
    Q_INVOKABLE void adjustVideoZoom(double delta);
    Q_INVOKABLE void setAudioPassthrough(bool enabled);
    Q_INVOKABLE void setAudioExclusive(bool enabled);
    Q_INVOKABLE void setHdrToneMapping(const QString &mode);
    Q_INVOKABLE void adjustSubtitleDelay(double delta);
    Q_INVOKABLE void resetSubtitleDelay();
    Q_INVOKABLE void nextChapter();
    Q_INVOKABLE void previousChapter();
    Q_INVOKABLE void seekToChapter(int index);
    Q_INVOKABLE void cycleTimeDisplay();
    Q_INVOKABLE void playPrevious();
    Q_INVOKABLE void playNext();
    Q_INVOKABLE void cancelUpNext();
    Q_INVOKABLE void skipSegment();
    Q_INVOKABLE QString trickplayTileUrl(int thumbnailIndex) const;

signals:
    void activeChanged();
    void loadingChanged();
    void pausedChanged();
    void positionChanged();
    void durationChanged();
    void volumeChanged();
    void mutedChanged();
    void metadataChanged();
    void errorMessageChanged();
    void tracksChanged();
    void technicalChanged();
    void droppedFramesChanged();
    void upNextChanged();
    void upNextSecondsChanged();
    void skipChanged();
    void trickplayChanged();
    void qualityChanged();
    void playbackMethodChanged();
    void playbackSpeedChanged();
    void aspectModeChanged();
    void videoZoomChanged();
    void audioOptionsChanged();
    void hdrToneMappingChanged();
    void hdrChanged();
    void subtitleDelayChanged();
    void subtitleStyleChanged();
    void chaptersChanged();
    void currentChapterChanged();
    void timeDisplayChanged();
    void clockChanged();
    void bufferedRangesChanged();
    void episodeNeighborsChanged();
    void finished();

private:
    struct Stream
    {
        int index = -1;
        QString type;
        QString language;
        QString title;
        QString codec;
        QString deliveryUrl;
        bool external = false;
        bool isDefault = false;
        bool isForced = false;
        int mpvId = -1;
    };

    struct Source
    {
        QString itemId;
        QString mediaSourceId;
        QString path;
        QString container;
        QString name;
        QVector<Stream> streams;
        bool playLocal = false;
        bool supportsDirectPlay = false;
        bool supportsDirectStream = false;
        bool supportsTranscoding = false;
        QString transcodingUrl;
        QString transcodingProtocol;
        QString transcodingContainer;
        QString playMethod;
        QString videoRange;
        QString videoRangeType;
        int bitrate = 0;
    };

    void resetState();
    void startItem(const QString &itemId, qint64 startTicks, bool forceTranscode);
    void fetchItemAndPlaybackInfo(int generation);
    void startPlayback(int generation);
    void configureMpv();
    void applyAudioOptions();
    void applyHdrOptions();
    void applySubtitleOptions();
    void updateCurrentChapter();
    void loadMedia(int generation);
    void onFileLoaded();
    void onEndFile(const QString &reason);
    void onTracksChanged();
    void applyPreferredTracks();
    void mapTracks();
    void addExternalSubtitles();
    void logTechnicalDetails();
    void beginProgressReporting();
    void stopProgressReporting();
    void reportProgress(bool force = false);
    void reportPlaying();
    void reportStopped();
    void seekToSeconds(double seconds, bool report);
    void fetchSegments(int generation, const QString &itemId);
    void updateSegmentState();
    void setupTrickplay();
    void fetchNextEpisode();
    void fetchEpisodeNeighbors(int generation);
    void showUpNext(const MediaItem &item);
    void clearUpNext();
    void setError(const QString &message);
    void setLoading(bool loading);
    void setActive(bool active);
    void setPaused(bool paused);
    void setMetadata(const MediaItem &item, const Source &source);
    void setDuration(double duration);
    void setPosition(double position);
    void setAudioTracks(const QVariantList &tracks);
    void setSubtitleTracks(const QVariantList &tracks);
    void setAudioTrackIndex(int index);
    void setSubtitleTrackIndex(int index);
    void setVolumeInternal(int volume);
    void setMutedInternal(bool muted);
    void setHwdec(const QString &hwdec);
    void setUpNextMap(const QVariantMap &map);
    void setUpNextSeconds(int seconds);
    int currentAudioStreamIndex() const;
    int currentSubtitleStreamIndex() const;
    void emitFinished();
    static QJsonObject playbackReport(const QString &itemId,
                                      const QString &mediaSourceId,
                                      const QString &playSessionId,
                                      qint64 positionTicks,
                                      bool paused,
                                      int volume,
                                      int audioIndex,
                                      int subtitleIndex,
                                      const QString &method);
    static QString streamLanguage(const QJsonObject &stream);
    static QString languageDisplayName(const QString &code);
    static QString streamTitle(const QJsonObject &stream);
    static QString imageTagFor(const MediaItem &item);
    static QString imageItemFor(const MediaItem &item);

    ConfigStore *m_config = nullptr;
    ApiClient *m_api = nullptr;
    QPointer<MpvItem> m_video;

    MediaItem m_item;
    QJsonObject m_itemJson;
    Source m_source;
    QVector<Source> m_sources;
    QVariantList m_audioTracks;
    QVariantList m_bufferedRanges;
    QVariantList m_subtitleTracks;

    QString m_itemId;
    QString m_externalUrl;
    QString m_playSessionId;
    QString m_title;
    QString m_subtitle;
    QString m_badge;
    QString m_errorMessage;
    QString m_hwdec;
    QString m_videoCodec;
    QString m_audioCodec;
    QString m_nextEpisodeId;
    MediaItem m_previousEpisode;
    MediaItem m_nextEpisode;
    QString m_playMethod;
    QString m_transcodeReason;
    QString m_videoRange;
    QString m_videoRangeType;
    QString m_aspectMode = QStringLiteral("auto");
    int m_videoWidth = 0;
    int m_videoHeight = 0;
    int m_droppedFrames = -1;
    int m_sourceBitrate = 0;
    double m_playbackSpeed = 1.0;
    double m_videoZoom = 0.0;
    double m_subtitleDelay = 0.0;

    QVariantMap m_upNext;
    QVector<MediaSegment> m_segments;
    QVector<VideoChapter> m_chapters;
    TrickplayInfo m_trickplay;
    QString m_trickplayItemId;
    QString m_trickplaySourceId;
    qint64 m_startTicks = 0;
    qint64 m_lastReportedTicks = -1;
    double m_position = 0.0;
    double m_duration = 0.0;
    int m_volume = 100;
    int m_audioTrackIndex = -1;
    int m_subtitleTrackIndex = -1;
    int m_upNextSeconds = 0;
    int m_activeSegment = -1;
    int m_currentChapter = -1;
    int m_generation = 0;
    int m_pendingInfo = 0;
    int m_lastReportedAudio = -1;
    int m_lastReportedSubtitle = -1;
    bool m_active = false;
    bool m_loading = false;
    bool m_paused = false;
    bool m_muted = false;
    bool m_tracksMapped = false;
    bool m_preferredApplied = false;
    bool m_externalSubtitlesAdded = false;
    bool m_startReported = false;
    bool m_stopping = false;
    bool m_finishedEmitted = false;
    bool m_awaitingVideo = false;
    bool m_forceTranscode = false;
    bool m_hdrActive = false;
    bool m_neighborsLoaded = false;
    bool m_pendingUpNext = false;
    bool m_skipVisible = false;
    bool m_creditsTriggered = false;
    bool m_trickplayAvailable = false;
    QString m_skipLabel;

    QTimer *m_progressTimer = nullptr;
    QTimer *m_upNextTimer = nullptr;
};
