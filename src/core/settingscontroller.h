#pragma once

#include <QObject>
#include <QString>
#include <QVariantList>
#include <QVariantMap>

class AuthManager;
class ConfigStore;
class ImageDiskCache;

class SettingsController : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString userName READ userName NOTIFY accountChanged)
    Q_PROPERTY(QString serverUrl READ serverUrl NOTIFY accountChanged)
    Q_PROPERTY(QString appVersion READ appVersion CONSTANT)
    Q_PROPERTY(QString preferredAudioLanguage READ preferredAudioLanguage NOTIFY preferencesChanged)
    Q_PROPERTY(QString preferredSubtitleLanguage READ preferredSubtitleLanguage NOTIFY preferencesChanged)
    Q_PROPERTY(int imageCacheLimitMb READ imageCacheLimitMb NOTIFY preferencesChanged)
    Q_PROPERTY(bool showInMediaControls READ showInMediaControls NOTIFY preferencesChanged)
    Q_PROPERTY(QString playbackQuality READ playbackQuality NOTIFY preferencesChanged)
    Q_PROPERTY(bool directPlayOnly READ directPlayOnly NOTIFY preferencesChanged)
    Q_PROPERTY(bool autoSkipSegments READ autoSkipSegments NOTIFY preferencesChanged)
    Q_PROPERTY(QVariantList playbackQualities READ playbackQualities CONSTANT)
    Q_PROPERTY(bool audioPassthrough READ audioPassthrough NOTIFY preferencesChanged)
    Q_PROPERTY(bool audioExclusive READ audioExclusive NOTIFY preferencesChanged)
    Q_PROPERTY(QString hdrToneMapping READ hdrToneMapping NOTIFY preferencesChanged)
    Q_PROPERTY(QVariantList hdrToneMappings READ hdrToneMappings CONSTANT)
    Q_PROPERTY(QString subtitleSize READ subtitleSize NOTIFY preferencesChanged)
    Q_PROPERTY(QString subtitleBackground READ subtitleBackground NOTIFY preferencesChanged)
    Q_PROPERTY(QString subtitlePosition READ subtitlePosition NOTIFY preferencesChanged)
    Q_PROPERTY(QVariantList subtitleSizes READ subtitleSizes CONSTANT)
    Q_PROPERTY(QVariantList subtitleBackgrounds READ subtitleBackgrounds CONSTANT)
    Q_PROPERTY(QVariantList subtitlePositions READ subtitlePositions CONSTANT)
    Q_PROPERTY(QString timeDisplay READ timeDisplay NOTIFY preferencesChanged)
    Q_PROPERTY(QVariantList timeDisplays READ timeDisplays CONSTANT)
    Q_PROPERTY(QString theme READ theme NOTIFY appearanceChanged)
    Q_PROPERTY(QString accentColor READ accentColor NOTIFY appearanceChanged)
    Q_PROPERTY(int interfaceScale READ interfaceScale NOTIFY appearanceChanged)
    Q_PROPERTY(QString posterSize READ posterSize NOTIFY appearanceChanged)
    Q_PROPERTY(QString cornerStyle READ cornerStyle NOTIFY appearanceChanged)
    Q_PROPERTY(bool showTitlesUnderPosters READ showTitlesUnderPosters NOTIFY appearanceChanged)
    Q_PROPERTY(bool homeHeroAutoRotate READ homeHeroAutoRotate NOTIFY appearanceChanged)
    Q_PROPERTY(QString backdropDimming READ backdropDimming NOTIFY appearanceChanged)
    Q_PROPERTY(bool reduceMotion READ reduceMotion NOTIFY appearanceChanged)
    Q_PROPERTY(QString scrollSpeed READ scrollSpeed NOTIFY appearanceChanged)
    Q_PROPERTY(double scrollSpeedMultiplier READ scrollSpeedMultiplier NOTIFY appearanceChanged)
    Q_PROPERTY(QVariantMap palette READ palette NOTIFY appearanceChanged)
    Q_PROPERTY(QVariantList themes READ themes CONSTANT)
    Q_PROPERTY(QVariantList currentThemeAccents READ currentThemeAccents NOTIFY appearanceChanged)
    Q_PROPERTY(double imageCacheSizeMb READ imageCacheSizeMb NOTIFY cacheChanged)
    Q_PROPERTY(QString imageCachePath READ imageCachePath NOTIFY cacheChanged)
    Q_PROPERTY(QString errorMessage READ errorMessage NOTIFY errorMessageChanged)

public:
    explicit SettingsController(ConfigStore *config,
                                AuthManager *auth,
                                ImageDiskCache *cache,
                                QObject *parent = nullptr);

    QString userName() const;
    QString serverUrl() const;
    QString appVersion() const;
    QString preferredAudioLanguage() const;
    QString preferredSubtitleLanguage() const;
    int imageCacheLimitMb() const;
    bool showInMediaControls() const;
    QString playbackQuality() const;
    bool directPlayOnly() const;
    bool autoSkipSegments() const;
    QVariantList playbackQualities() const;
    bool audioPassthrough() const;
    bool audioExclusive() const;
    QString hdrToneMapping() const;
    QVariantList hdrToneMappings() const;
    QString subtitleSize() const;
    QString subtitleBackground() const;
    QString subtitlePosition() const;
    QVariantList subtitleSizes() const;
    QVariantList subtitleBackgrounds() const;
    QVariantList subtitlePositions() const;
    QString timeDisplay() const;
    QVariantList timeDisplays() const;
    QString theme() const;
    QString accentColor() const;
    int interfaceScale() const;
    QString posterSize() const;
    QString cornerStyle() const;
    bool showTitlesUnderPosters() const;
    bool homeHeroAutoRotate() const;
    QString backdropDimming() const;
    bool reduceMotion() const;
    QString scrollSpeed() const;
    double scrollSpeedMultiplier() const;
    QVariantMap palette() const;
    QVariantList themes() const;
    QVariantList currentThemeAccents() const;
    double imageCacheSizeMb() const;
    QString imageCachePath() const;
    QString errorMessage() const;

    Q_INVOKABLE void setPreferredAudioLanguage(const QString &language);
    Q_INVOKABLE void setPreferredSubtitleLanguage(const QString &language);
    Q_INVOKABLE void setImageCacheLimitMb(int megabytes);
    Q_INVOKABLE void setShowInMediaControls(bool show);
    Q_INVOKABLE void setPlaybackQuality(const QString &quality);
    Q_INVOKABLE void setDirectPlayOnly(bool directPlayOnly);
    Q_INVOKABLE void setAutoSkipSegments(bool enabled);
    Q_INVOKABLE void setAudioPassthrough(bool enabled);
    Q_INVOKABLE void setAudioExclusive(bool enabled);
    Q_INVOKABLE void setHdrToneMapping(const QString &mode);
    Q_INVOKABLE void setSubtitleSize(const QString &size);
    Q_INVOKABLE void setSubtitleBackground(const QString &background);
    Q_INVOKABLE void setSubtitlePosition(const QString &position);
    Q_INVOKABLE void setTimeDisplay(const QString &mode);
    Q_INVOKABLE void setTheme(const QString &theme);
    Q_INVOKABLE void setAccentColor(const QString &accent);
    Q_INVOKABLE void setInterfaceScale(int scale);
    Q_INVOKABLE void setPosterSize(const QString &size);
    Q_INVOKABLE void setCornerStyle(const QString &style);
    Q_INVOKABLE void setShowTitlesUnderPosters(bool show);
    Q_INVOKABLE void setHomeHeroAutoRotate(bool rotate);
    Q_INVOKABLE void setBackdropDimming(const QString &dimming);
    Q_INVOKABLE void setReduceMotion(bool reduce);
    Q_INVOKABLE void setScrollSpeed(const QString &speed);
    Q_INVOKABLE void resetAppearance();
    Q_INVOKABLE void clearImageCache();
    Q_INVOKABLE void refreshCacheSize();
    Q_INVOKABLE void logout();

signals:
    void accountChanged();
    void preferencesChanged();
    void appearanceChanged();
    void cacheChanged();
    void errorMessageChanged();

private:
    void savePreferences();

    ConfigStore *m_config = nullptr;
    AuthManager *m_auth = nullptr;
    ImageDiskCache *m_cache = nullptr;
    QString m_errorMessage;
};
