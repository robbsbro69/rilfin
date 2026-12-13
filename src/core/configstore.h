#pragma once

#include <QJsonObject>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantMap>

class ConfigStore : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString serverUrl READ serverUrl NOTIFY serverUrlChanged)
    Q_PROPERTY(QString userName READ userName NOTIFY userNameChanged)
    Q_PROPERTY(bool hasSession READ hasSession NOTIFY sessionChanged)
    Q_PROPERTY(QString preferredAudioLanguage READ preferredAudioLanguage WRITE setPreferredAudioLanguage NOTIFY preferredAudioLanguageChanged)
    Q_PROPERTY(QString preferredSubtitleLanguage READ preferredSubtitleLanguage WRITE setPreferredSubtitleLanguage NOTIFY preferredSubtitleLanguageChanged)
    Q_PROPERTY(int imageCacheLimitMb READ imageCacheLimitMb WRITE setImageCacheLimitMb NOTIFY imageCacheLimitMbChanged)
    Q_PROPERTY(bool showInMediaControls READ showInMediaControls WRITE setShowInMediaControls NOTIFY showInMediaControlsChanged)
    Q_PROPERTY(QString playbackQuality READ playbackQuality WRITE setPlaybackQuality NOTIFY playbackQualityChanged)
    Q_PROPERTY(bool directPlayOnly READ isDirectPlayOnly WRITE setDirectPlayOnly NOTIFY directPlayOnlyChanged)
    Q_PROPERTY(bool autoSkipSegments READ autoSkipSegments WRITE setAutoSkipSegments NOTIFY autoSkipSegmentsChanged)
    Q_PROPERTY(bool audioPassthrough READ audioPassthrough WRITE setAudioPassthrough NOTIFY audioPassthroughChanged)
    Q_PROPERTY(bool audioExclusive READ audioExclusive WRITE setAudioExclusive NOTIFY audioExclusiveChanged)
    Q_PROPERTY(QString audioDevice READ audioDevice WRITE setAudioDevice NOTIFY audioDeviceChanged)
    Q_PROPERTY(QString repeatMode READ repeatMode WRITE setRepeatMode NOTIFY queueModeChanged)
    Q_PROPERTY(bool shuffleEnabled READ shuffleEnabled WRITE setShuffleEnabled NOTIFY queueModeChanged)
    Q_PROPERTY(QString hdrToneMapping READ hdrToneMapping WRITE setHdrToneMapping NOTIFY hdrToneMappingChanged)
    Q_PROPERTY(QString subtitleSize READ subtitleSize WRITE setSubtitleSize NOTIFY subtitleStyleChanged)
    Q_PROPERTY(QString subtitleBackground READ subtitleBackground WRITE setSubtitleBackground NOTIFY subtitleStyleChanged)
    Q_PROPERTY(QString subtitlePosition READ subtitlePosition WRITE setSubtitlePosition NOTIFY subtitleStyleChanged)
    Q_PROPERTY(QString timeDisplay READ timeDisplay WRITE setTimeDisplay NOTIFY timeDisplayChanged)
    Q_PROPERTY(QStringList hiddenLibraryIds READ hiddenLibraryIds NOTIFY libraryPreferencesChanged)
    Q_PROPERTY(QStringList libraryOrderIds READ libraryOrderIds NOTIFY libraryPreferencesChanged)
    Q_PROPERTY(QVariantMap libraryIcons READ libraryIcons NOTIFY libraryPreferencesChanged)
    Q_PROPERTY(QString theme READ theme WRITE setTheme NOTIFY appearanceChanged)
    Q_PROPERTY(QString accentColor READ accentColor WRITE setAccentColor NOTIFY appearanceChanged)
    Q_PROPERTY(int interfaceScale READ interfaceScale WRITE setInterfaceScale NOTIFY appearanceChanged)
    Q_PROPERTY(QString posterSize READ posterSize WRITE setPosterSize NOTIFY appearanceChanged)
    Q_PROPERTY(QString cornerStyle READ cornerStyle WRITE setCornerStyle NOTIFY appearanceChanged)
    Q_PROPERTY(bool showTitlesUnderPosters READ showTitlesUnderPosters WRITE setShowTitlesUnderPosters NOTIFY appearanceChanged)
    Q_PROPERTY(bool homeHeroAutoRotate READ homeHeroAutoRotate WRITE setHomeHeroAutoRotate NOTIFY appearanceChanged)
    Q_PROPERTY(QString backdropDimming READ backdropDimming WRITE setBackdropDimming NOTIFY appearanceChanged)
    Q_PROPERTY(bool reduceMotion READ reduceMotion WRITE setReduceMotion NOTIFY appearanceChanged)
    Q_PROPERTY(QString scrollSpeed READ scrollSpeed WRITE setScrollSpeed NOTIFY appearanceChanged)

public:
    explicit ConfigStore(QObject *parent = nullptr);

    QString configFilePath() const;

    QString serverUrl() const;
    void setServerUrl(const QString &serverUrl);

    QString userId() const;
    QString userName() const;
    QString deviceId() const;
    QString accessToken() const;
    bool hasSession() const;

    QString preferredAudioLanguage() const;
    void setPreferredAudioLanguage(const QString &language);
    QString preferredSubtitleLanguage() const;
    void setPreferredSubtitleLanguage(const QString &language);
    int imageCacheLimitMb() const;
    void setImageCacheLimitMb(int megabytes);
    bool showInMediaControls() const;
    void setShowInMediaControls(bool show);
    QString playbackQuality() const;
    void setPlaybackQuality(const QString &quality);
    bool isDirectPlayOnly() const;
    void setDirectPlayOnly(bool directPlayOnly);
    bool autoSkipSegments() const;
    void setAutoSkipSegments(bool enabled);
    bool audioPassthrough() const;
    void setAudioPassthrough(bool enabled);
    bool audioExclusive() const;
    void setAudioExclusive(bool enabled);
    QString audioDevice() const;
    void setAudioDevice(const QString &device);
    QString repeatMode() const;
    void setRepeatMode(const QString &mode);
    bool shuffleEnabled() const;
    void setShuffleEnabled(bool enabled);
    QString hdrToneMapping() const;
    void setHdrToneMapping(const QString &mode);
    QString subtitleSize() const;
    void setSubtitleSize(const QString &size);
    QString subtitleBackground() const;
    void setSubtitleBackground(const QString &background);
    QString subtitlePosition() const;
    void setSubtitlePosition(const QString &position);
    QString timeDisplay() const;
    void setTimeDisplay(const QString &mode);

    QStringList hiddenLibraryIds() const;
    void setHiddenLibraryIds(const QStringList &ids);
    QStringList libraryOrderIds() const;
    void setLibraryOrderIds(const QStringList &ids);
    QVariantMap libraryIcons() const;
    QString libraryIcon(const QString &libraryId) const;
    void setLibraryIcon(const QString &libraryId, const QString &iconName);

    QString theme() const;
    void setTheme(const QString &theme);
    QString accentColor() const;
    void setAccentColor(const QString &accent);
    int interfaceScale() const;
    void setInterfaceScale(int scale);
    QString posterSize() const;
    void setPosterSize(const QString &size);
    QString cornerStyle() const;
    void setCornerStyle(const QString &style);
    bool showTitlesUnderPosters() const;
    void setShowTitlesUnderPosters(bool show);
    bool homeHeroAutoRotate() const;
    void setHomeHeroAutoRotate(bool rotate);
    QString backdropDimming() const;
    void setBackdropDimming(const QString &dimming);
    bool reduceMotion() const;
    void setReduceMotion(bool reduce);
    QString scrollSpeed() const;
    void setScrollSpeed(const QString &speed);
    void resetAppearance();

    QString ensureDeviceId();
    void setSession(const QString &userId, const QString &userName, const QString &accessToken);
    void clearSession();

    bool save(QString *errorMessage = nullptr);

signals:
    void serverUrlChanged();
    void userNameChanged();
    void sessionChanged();
    void preferredAudioLanguageChanged();
    void preferredSubtitleLanguageChanged();
    void imageCacheLimitMbChanged();
    void showInMediaControlsChanged();
    void playbackQualityChanged();
    void directPlayOnlyChanged();
    void autoSkipSegmentsChanged();
    void audioPassthroughChanged();
    void audioExclusiveChanged();
    void audioDeviceChanged();
    void queueModeChanged();
    void hdrToneMappingChanged();
    void subtitleStyleChanged();
    void timeDisplayChanged();
    void libraryPreferencesChanged();
    void appearanceChanged();

private:
    void load();
    void apply(const QJsonObject &object);

    QString m_configPath;
    QString m_serverUrl = QStringLiteral("http://localhost:8096");
    QString m_userId;
    QString m_userName;
    QString m_deviceId;
    QString m_accessToken;
    QString m_preferredAudioLanguage;
    QString m_preferredSubtitleLanguage;
    int m_imageCacheLimitMb = 512;
    bool m_showInMediaControls = true;
    QString m_playbackQuality = QStringLiteral("auto");
    bool m_directPlayOnly = false;
    bool m_autoSkipSegments = false;
    bool m_audioPassthrough = false;
    bool m_audioExclusive = false;
    QString m_audioDevice = QStringLiteral("auto");
    QString m_repeatMode = QStringLiteral("off");
    bool m_shuffleEnabled = false;
    QString m_hdrToneMapping = QStringLiteral("auto");
    QString m_subtitleSize = QStringLiteral("normal");
    QString m_subtitleBackground = QStringLiteral("translucent");
    QString m_subtitlePosition = QStringLiteral("bottom");
    QString m_timeDisplay = QStringLiteral("endsAt");
    QStringList m_hiddenLibraryIds;
    QStringList m_libraryOrderIds;
    QVariantMap m_libraryIcons;
    QString m_theme = QStringLiteral("midnight");
    QString m_accentColor = QStringLiteral("ice");
    int m_interfaceScale = 100;
    QString m_posterSize = QStringLiteral("medium");
    QString m_cornerStyle = QStringLiteral("rounded");
    bool m_showTitlesUnderPosters = true;
    bool m_homeHeroAutoRotate = true;
    QString m_backdropDimming = QStringLiteral("normal");
    bool m_reduceMotion = false;
    QString m_scrollSpeed = QStringLiteral("normal");
};
