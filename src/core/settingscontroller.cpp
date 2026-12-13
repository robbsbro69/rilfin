#include "settingscontroller.h"

#include "authmanager.h"
#include "configstore.h"
#include "images/imagecache.h"
#include "playbackoptions.h"
#include "playbackprofiles.h"
#include "themepalette.h"

#include <QTimer>

SettingsController::SettingsController(ConfigStore *config,
                                       AuthManager *auth,
                                       ImageDiskCache *cache,
                                       QObject *parent)
    : QObject(parent)
    , m_config(config)
    , m_auth(auth)
    , m_cache(cache)
{
    Q_ASSERT(m_config);
    Q_ASSERT(m_auth);
    Q_ASSERT(m_cache);

    connect(m_config, &ConfigStore::userNameChanged, this, &SettingsController::accountChanged);
    connect(m_config, &ConfigStore::serverUrlChanged, this, &SettingsController::accountChanged);
    connect(m_config, &ConfigStore::sessionChanged, this, &SettingsController::accountChanged);
    connect(m_config, &ConfigStore::preferredAudioLanguageChanged,
            this, &SettingsController::preferencesChanged);
    connect(m_config, &ConfigStore::preferredSubtitleLanguageChanged,
            this, &SettingsController::preferencesChanged);
    connect(m_config, &ConfigStore::imageCacheLimitMbChanged,
            this, &SettingsController::preferencesChanged);
    connect(m_config, &ConfigStore::showInMediaControlsChanged,
            this, &SettingsController::preferencesChanged);
    connect(m_config, &ConfigStore::playbackQualityChanged,
            this, &SettingsController::preferencesChanged);
    connect(m_config, &ConfigStore::directPlayOnlyChanged,
            this, &SettingsController::preferencesChanged);
    connect(m_config, &ConfigStore::autoSkipSegmentsChanged,
            this, &SettingsController::preferencesChanged);
    connect(m_config, &ConfigStore::audioPassthroughChanged,
            this, &SettingsController::preferencesChanged);
    connect(m_config, &ConfigStore::audioExclusiveChanged,
            this, &SettingsController::preferencesChanged);
    connect(m_config, &ConfigStore::hdrToneMappingChanged,
            this, &SettingsController::preferencesChanged);
    connect(m_config, &ConfigStore::subtitleStyleChanged,
            this, &SettingsController::preferencesChanged);
    connect(m_config, &ConfigStore::timeDisplayChanged,
            this, &SettingsController::preferencesChanged);
    connect(m_config, &ConfigStore::appearanceChanged,
            this, &SettingsController::appearanceChanged);
    connect(m_cache, &ImageDiskCache::changed, this, &SettingsController::refreshCacheSize);
}

QString SettingsController::userName() const
{
    return m_config->userName();
}

QString SettingsController::serverUrl() const
{
    return m_config->serverUrl();
}

QString SettingsController::appVersion() const
{
    return QStringLiteral(RILFIN_VERSION);
}

QString SettingsController::preferredAudioLanguage() const
{
    return m_config->preferredAudioLanguage();
}

QString SettingsController::preferredSubtitleLanguage() const
{
    return m_config->preferredSubtitleLanguage();
}

int SettingsController::imageCacheLimitMb() const
{
    return m_config->imageCacheLimitMb();
}

bool SettingsController::showInMediaControls() const
{
    return m_config->showInMediaControls();
}

QString SettingsController::playbackQuality() const
{
    return m_config->playbackQuality();
}

bool SettingsController::directPlayOnly() const
{
    return m_config->isDirectPlayOnly();
}

QVariantList SettingsController::playbackQualities() const
{
    return playbackQualityOptions();
}

bool SettingsController::autoSkipSegments() const
{
    return m_config->autoSkipSegments();
}

bool SettingsController::audioPassthrough() const
{
    return m_config->audioPassthrough();
}

bool SettingsController::audioExclusive() const
{
    return m_config->audioExclusive();
}

QString SettingsController::hdrToneMapping() const
{
    return m_config->hdrToneMapping();
}

QVariantList SettingsController::hdrToneMappings() const
{
    return hdrToneMappingOptions();
}

QString SettingsController::subtitleSize() const
{
    return m_config->subtitleSize();
}

QString SettingsController::subtitleBackground() const
{
    return m_config->subtitleBackground();
}

QString SettingsController::subtitlePosition() const
{
    return m_config->subtitlePosition();
}

QVariantList SettingsController::subtitleSizes() const
{
    return subtitleSizeOptions();
}

QVariantList SettingsController::subtitleBackgrounds() const
{
    return subtitleBackgroundOptions();
}

QVariantList SettingsController::subtitlePositions() const
{
    return subtitlePositionOptions();
}

QString SettingsController::timeDisplay() const
{
    return m_config->timeDisplay();
}

QVariantList SettingsController::timeDisplays() const
{
    return timeDisplayOptions();
}

QString SettingsController::theme() const
{
    return m_config->theme();
}

QString SettingsController::accentColor() const
{
    return m_config->accentColor();
}

int SettingsController::interfaceScale() const
{
    return m_config->interfaceScale();
}

QString SettingsController::posterSize() const
{
    return m_config->posterSize();
}

QString SettingsController::cornerStyle() const
{
    return m_config->cornerStyle();
}

bool SettingsController::showTitlesUnderPosters() const
{
    return m_config->showTitlesUnderPosters();
}

bool SettingsController::homeHeroAutoRotate() const
{
    return m_config->homeHeroAutoRotate();
}

QString SettingsController::backdropDimming() const
{
    return m_config->backdropDimming();
}

bool SettingsController::reduceMotion() const
{
    return m_config->reduceMotion();
}

QString SettingsController::scrollSpeed() const
{
    return m_config->scrollSpeed();
}

double SettingsController::scrollSpeedMultiplier() const
{
    const QString speed = m_config->scrollSpeed();
    if (speed == QStringLiteral("slow")) {
        return 0.5;
    }
    if (speed == QStringLiteral("fast")) {
        return 1.5;
    }
    return 1.0;
}

QVariantMap SettingsController::palette() const
{
    return ThemePalette::resolve(m_config->theme(),
                                 m_config->accentColor(),
                                 m_config->backdropDimming());
}

QVariantList SettingsController::themes() const
{
    return ThemePalette::themeListVariant();
}

QVariantList SettingsController::currentThemeAccents() const
{
    return ThemePalette::accentsVariant(m_config->theme());
}

double SettingsController::imageCacheSizeMb() const
{
    return static_cast<double>(m_cache->sizeBytes()) / (1024.0 * 1024.0);
}

QString SettingsController::imageCachePath() const
{
    return m_cache->directory();
}

QString SettingsController::errorMessage() const
{
    return m_errorMessage;
}

void SettingsController::setPreferredAudioLanguage(const QString &language)
{
    m_config->setPreferredAudioLanguage(language);
    savePreferences();
}

void SettingsController::setPreferredSubtitleLanguage(const QString &language)
{
    m_config->setPreferredSubtitleLanguage(language);
    savePreferences();
}

void SettingsController::setImageCacheLimitMb(int megabytes)
{
    m_config->setImageCacheLimitMb(megabytes);
    m_cache->setLimitBytes(static_cast<qint64>(m_config->imageCacheLimitMb())
                           * 1024LL * 1024LL);
    savePreferences();
    refreshCacheSize();
}

void SettingsController::setShowInMediaControls(bool show)
{
    m_config->setShowInMediaControls(show);
    savePreferences();
}

void SettingsController::setPlaybackQuality(const QString &quality)
{
    m_config->setPlaybackQuality(quality);
    savePreferences();
}

void SettingsController::setDirectPlayOnly(bool directPlayOnly)
{
    m_config->setDirectPlayOnly(directPlayOnly);
    savePreferences();
}

void SettingsController::setAutoSkipSegments(bool enabled)
{
    m_config->setAutoSkipSegments(enabled);
    savePreferences();
}

void SettingsController::setAudioPassthrough(bool enabled)
{
    m_config->setAudioPassthrough(enabled);
    savePreferences();
}

void SettingsController::setAudioExclusive(bool enabled)
{
    m_config->setAudioExclusive(enabled);
    savePreferences();
}

void SettingsController::setHdrToneMapping(const QString &mode)
{
    m_config->setHdrToneMapping(mode);
    savePreferences();
}

void SettingsController::setSubtitleSize(const QString &size)
{
    m_config->setSubtitleSize(size);
    savePreferences();
}

void SettingsController::setSubtitleBackground(const QString &background)
{
    m_config->setSubtitleBackground(background);
    savePreferences();
}

void SettingsController::setSubtitlePosition(const QString &position)
{
    m_config->setSubtitlePosition(position);
    savePreferences();
}

void SettingsController::setTimeDisplay(const QString &mode)
{
    m_config->setTimeDisplay(mode);
    savePreferences();
}

void SettingsController::setTheme(const QString &theme)
{
    m_config->setTheme(theme);
    savePreferences();
}

void SettingsController::setAccentColor(const QString &accent)
{
    m_config->setAccentColor(accent);
    savePreferences();
}

void SettingsController::setInterfaceScale(int scale)
{
    m_config->setInterfaceScale(scale);
    savePreferences();
}

void SettingsController::setPosterSize(const QString &size)
{
    m_config->setPosterSize(size);
    savePreferences();
}

void SettingsController::setCornerStyle(const QString &style)
{
    m_config->setCornerStyle(style);
    savePreferences();
}

void SettingsController::setShowTitlesUnderPosters(bool show)
{
    m_config->setShowTitlesUnderPosters(show);
    savePreferences();
}

void SettingsController::setHomeHeroAutoRotate(bool rotate)
{
    m_config->setHomeHeroAutoRotate(rotate);
    savePreferences();
}

void SettingsController::setBackdropDimming(const QString &dimming)
{
    m_config->setBackdropDimming(dimming);
    savePreferences();
}

void SettingsController::setReduceMotion(bool reduce)
{
    m_config->setReduceMotion(reduce);
    savePreferences();
}

void SettingsController::setScrollSpeed(const QString &speed)
{
    m_config->setScrollSpeed(speed);
    savePreferences();
}

void SettingsController::resetAppearance()
{
    m_config->resetAppearance();
    savePreferences();
}

void SettingsController::clearImageCache()
{
    m_cache->clear();
    refreshCacheSize();
}

void SettingsController::refreshCacheSize()
{
    emit cacheChanged();
}

void SettingsController::logout()
{
    m_auth->logout();
}

void SettingsController::savePreferences()
{
    QString error;
    if (m_config->save(&error)) {
        return;
    }
    if (m_errorMessage != error) {
        m_errorMessage = error;
        emit errorMessageChanged();
    }
    QTimer::singleShot(4000, this, [this] {
        if (!m_errorMessage.isEmpty()) {
            m_errorMessage.clear();
            emit errorMessageChanged();
        }
    });
}
