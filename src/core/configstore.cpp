#include "configstore.h"

#include "playbackoptions.h"
#include "playbackprofiles.h"
#include "remotesubtitles.h"
#include "themepalette.h"

#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSaveFile>
#include <QStandardPaths>
#include <QUuid>

namespace {

constexpr QFileDevice::Permissions configPermissions =
    QFileDevice::ReadOwner | QFileDevice::WriteOwner;

QString configHomePath()
{
    QString configHome = qEnvironmentVariable("XDG_CONFIG_HOME");
    if (configHome.isEmpty() || !QDir::isAbsolutePath(configHome)) {
        configHome = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation);
    }
    return configHome;
}

QString defaultConfigPath()
{
    return QDir(configHomePath()).filePath(QStringLiteral("rilfin/config.json"));
}

// Reel was renamed to Rilfin before the first public release. Copy the old
// config once so existing sessions and preferences survive the rename; the
// old file is left in place and never modified.
void migrateLegacyConfig(const QString &configPath)
{
    const QString legacyPath =
        QDir(configHomePath()).filePath(QStringLiteral("reel/config.json"));
    if (QFileInfo::exists(configPath) || !QFileInfo::exists(legacyPath)) {
        return;
    }

    const QFileInfo info(configPath);
    QDir directory = info.absoluteDir();
    if (!directory.exists() && !QDir().mkpath(directory.absolutePath())) {
        return;
    }
    QFile::setPermissions(directory.absolutePath(),
                          QFileDevice::ReadOwner | QFileDevice::WriteOwner
                              | QFileDevice::ExeOwner);

    if (!QFile::copy(legacyPath, configPath)) {
        qWarning() << "Could not migrate the previous config file.";
        return;
    }
    QFile::setPermissions(configPath, configPermissions);
}

} // namespace

ConfigStore::ConfigStore(QObject *parent)
    : QObject(parent)
    , m_configPath(defaultConfigPath())
{
    migrateLegacyConfig(m_configPath);
    load();

    const bool configFileExists = QFileInfo::exists(m_configPath);
    const QString testDeviceId = qEnvironmentVariable("RILFIN_TEST_DEVICE_ID").trimmed();
    if (!testDeviceId.isEmpty()) {
        m_deviceId = testDeviceId;
    }

    const QString loadedDeviceId = m_deviceId;
    ensureDeviceId();
    if (m_deviceId != loadedDeviceId || !configFileExists) {
        QString error;
        if (!save(&error)) {
            qWarning() << "Could not create config:" << error;
        }
    }
}

QString ConfigStore::configFilePath() const
{
    return m_configPath;
}

QString ConfigStore::serverUrl() const
{
    return m_serverUrl;
}

void ConfigStore::setServerUrl(const QString &serverUrl)
{
    if (m_serverUrl == serverUrl) {
        return;
    }
    m_serverUrl = serverUrl;
    emit serverUrlChanged();
}

QString ConfigStore::userId() const
{
    return m_userId;
}

QString ConfigStore::userName() const
{
    return m_userName;
}

QString ConfigStore::deviceId() const
{
    return m_deviceId;
}

QString ConfigStore::accessToken() const
{
    return m_accessToken;
}

bool ConfigStore::hasSession() const
{
    return !m_accessToken.isEmpty() && !m_userId.isEmpty();
}

QString ConfigStore::preferredAudioLanguage() const
{
    return m_preferredAudioLanguage;
}

void ConfigStore::setPreferredAudioLanguage(const QString &language)
{
    const QString normalized = language.trimmed().toLower();
    if (m_preferredAudioLanguage == normalized) {
        return;
    }
    m_preferredAudioLanguage = normalized;
    emit preferredAudioLanguageChanged();
}

QString ConfigStore::preferredSubtitleLanguage() const
{
    return m_preferredSubtitleLanguage;
}

void ConfigStore::setPreferredSubtitleLanguage(const QString &language)
{
    const QString normalized = normalizeSubtitleLanguage(language);
    if (m_preferredSubtitleLanguage == normalized) {
        return;
    }
    m_preferredSubtitleLanguage = normalized;
    emit preferredSubtitleLanguageChanged();
}

int ConfigStore::imageCacheLimitMb() const
{
    return m_imageCacheLimitMb;
}

void ConfigStore::setImageCacheLimitMb(int megabytes)
{
    const int clamped = qBound(32, megabytes, 4096);
    if (m_imageCacheLimitMb == clamped) {
        return;
    }
    m_imageCacheLimitMb = clamped;
    emit imageCacheLimitMbChanged();
}

QStringList ConfigStore::hiddenLibraryIds() const
{
    return m_hiddenLibraryIds;
}

void ConfigStore::setHiddenLibraryIds(const QStringList &ids)
{
    QStringList normalized = ids;
    normalized.removeDuplicates();
    if (m_hiddenLibraryIds == normalized) {
        return;
    }
    m_hiddenLibraryIds = normalized;
    emit libraryPreferencesChanged();
}

QStringList ConfigStore::libraryOrderIds() const
{
    return m_libraryOrderIds;
}

void ConfigStore::setLibraryOrderIds(const QStringList &ids)
{
    QStringList normalized = ids;
    normalized.removeDuplicates();
    if (m_libraryOrderIds == normalized) {
        return;
    }
    m_libraryOrderIds = normalized;
    emit libraryPreferencesChanged();
}

QVariantMap ConfigStore::libraryIcons() const
{
    return m_libraryIcons;
}

QString ConfigStore::libraryIcon(const QString &libraryId) const
{
    return m_libraryIcons.value(libraryId).toString();
}

void ConfigStore::setLibraryIcon(const QString &libraryId, const QString &iconName)
{
    if (libraryId.isEmpty()) {
        return;
    }
    const QString trimmed = iconName.trimmed();
    if (trimmed.isEmpty()) {
        if (!m_libraryIcons.contains(libraryId)) {
            return;
        }
        m_libraryIcons.remove(libraryId);
    } else {
        if (m_libraryIcons.value(libraryId).toString() == trimmed) {
            return;
        }
        m_libraryIcons.insert(libraryId, trimmed);
    }
    emit libraryPreferencesChanged();
}

QString ConfigStore::theme() const
{
    return m_theme;
}

void ConfigStore::setTheme(const QString &theme)
{
    const ThemeDefinition def = ThemePalette::themeById(theme);
    if (m_theme == def.id) {
        return;
    }
    m_theme = def.id;
    m_accentColor = def.defaultAccent;
    emit appearanceChanged();
}

QString ConfigStore::accentColor() const
{
    return m_accentColor;
}

void ConfigStore::setAccentColor(const QString &accent)
{
    const ThemeDefinition def = ThemePalette::themeById(m_theme);
    const QString normalized = accent.trimmed().toLower();
    QString target = def.defaultAccent;
    for (const ThemeAccent &item : def.accents) {
        if (item.id == normalized) {
            target = item.id;
            break;
        }
    }
    if (m_accentColor == target) {
        return;
    }
    m_accentColor = target;
    emit appearanceChanged();
}

int ConfigStore::interfaceScale() const
{
    return m_interfaceScale;
}

void ConfigStore::setInterfaceScale(int scale)
{
    int normalized = 100;
    if (scale == 90 || scale == 100 || scale == 110 || scale == 125) {
        normalized = scale;
    }
    if (m_interfaceScale == normalized) {
        return;
    }
    m_interfaceScale = normalized;
    emit appearanceChanged();
}

QString ConfigStore::posterSize() const
{
    return m_posterSize;
}

void ConfigStore::setPosterSize(const QString &size)
{
    QString normalized = size.trimmed().toLower();
    if (normalized != QStringLiteral("small")
        && normalized != QStringLiteral("medium")
        && normalized != QStringLiteral("large")) {
        normalized = QStringLiteral("medium");
    }
    if (m_posterSize == normalized) {
        return;
    }
    m_posterSize = normalized;
    emit appearanceChanged();
}

QString ConfigStore::cornerStyle() const
{
    return m_cornerStyle;
}

void ConfigStore::setCornerStyle(const QString &style)
{
    QString normalized = style.trimmed().toLower();
    if (normalized != QStringLiteral("sharp")
        && normalized != QStringLiteral("rounded")
        && normalized != QStringLiteral("extra-rounded")) {
        normalized = QStringLiteral("rounded");
    }
    if (m_cornerStyle == normalized) {
        return;
    }
    m_cornerStyle = normalized;
    emit appearanceChanged();
}

bool ConfigStore::showTitlesUnderPosters() const
{
    return m_showTitlesUnderPosters;
}

void ConfigStore::setShowTitlesUnderPosters(bool show)
{
    if (m_showTitlesUnderPosters == show) {
        return;
    }
    m_showTitlesUnderPosters = show;
    emit appearanceChanged();
}

bool ConfigStore::homeHeroAutoRotate() const
{
    return m_homeHeroAutoRotate;
}

void ConfigStore::setHomeHeroAutoRotate(bool rotate)
{
    if (m_homeHeroAutoRotate == rotate) {
        return;
    }
    m_homeHeroAutoRotate = rotate;
    emit appearanceChanged();
}

QString ConfigStore::backdropDimming() const
{
    return m_backdropDimming;
}

void ConfigStore::setBackdropDimming(const QString &dimming)
{
    QString normalized = dimming.trimmed().toLower();
    if (normalized != QStringLiteral("light")
        && normalized != QStringLiteral("normal")
        && normalized != QStringLiteral("strong")) {
        normalized = QStringLiteral("normal");
    }
    if (m_backdropDimming == normalized) {
        return;
    }
    m_backdropDimming = normalized;
    emit appearanceChanged();
}

bool ConfigStore::reduceMotion() const
{
    return m_reduceMotion;
}

void ConfigStore::setReduceMotion(bool reduce)
{
    if (m_reduceMotion == reduce) {
        return;
    }
    m_reduceMotion = reduce;
    emit appearanceChanged();
}

QString ConfigStore::scrollSpeed() const
{
    return m_scrollSpeed;
}

void ConfigStore::setScrollSpeed(const QString &speed)
{
    QString normalized = speed.trimmed().toLower();
    if (normalized != QStringLiteral("slow")
        && normalized != QStringLiteral("normal")
        && normalized != QStringLiteral("fast")) {
        normalized = QStringLiteral("normal");
    }
    if (m_scrollSpeed == normalized) {
        return;
    }
    m_scrollSpeed = normalized;
    emit appearanceChanged();
}

void ConfigStore::resetAppearance()
{
    m_theme = QStringLiteral("midnight");
    m_accentColor = QStringLiteral("ice");
    m_interfaceScale = 100;
    m_posterSize = QStringLiteral("medium");
    m_cornerStyle = QStringLiteral("rounded");
    m_showTitlesUnderPosters = true;
    m_homeHeroAutoRotate = true;
    m_backdropDimming = QStringLiteral("normal");
    m_reduceMotion = false;
    m_scrollSpeed = QStringLiteral("normal");
    emit appearanceChanged();
}

bool ConfigStore::showInMediaControls() const
{
    return m_showInMediaControls;
}

void ConfigStore::setShowInMediaControls(bool show)
{
    if (m_showInMediaControls == show) {
        return;
    }
    m_showInMediaControls = show;
    emit showInMediaControlsChanged();
}

QString ConfigStore::playbackQuality() const
{
    return m_playbackQuality;
}

void ConfigStore::setPlaybackQuality(const QString &quality)
{
    const QString normalized = isPlaybackQualityId(quality)
        ? quality
        : defaultPlaybackQualityId();
    if (m_playbackQuality == normalized) {
        return;
    }
    m_playbackQuality = normalized;
    emit playbackQualityChanged();
}

bool ConfigStore::isDirectPlayOnly() const
{
    return m_directPlayOnly;
}

void ConfigStore::setDirectPlayOnly(bool directPlayOnly)
{
    if (m_directPlayOnly == directPlayOnly) {
        return;
    }
    m_directPlayOnly = directPlayOnly;
    emit directPlayOnlyChanged();
}

bool ConfigStore::autoSkipSegments() const
{
    return m_autoSkipSegments;
}

void ConfigStore::setAutoSkipSegments(bool enabled)
{
    if (m_autoSkipSegments == enabled) {
        return;
    }
    m_autoSkipSegments = enabled;
    emit autoSkipSegmentsChanged();
}

bool ConfigStore::audioPassthrough() const
{
    return m_audioPassthrough;
}

void ConfigStore::setAudioPassthrough(bool enabled)
{
    if (m_audioPassthrough == enabled) {
        return;
    }
    m_audioPassthrough = enabled;
    emit audioPassthroughChanged();
}

bool ConfigStore::audioExclusive() const
{
    return m_audioExclusive;
}

void ConfigStore::setAudioExclusive(bool enabled)
{
    if (m_audioExclusive == enabled) {
        return;
    }
    m_audioExclusive = enabled;
    emit audioExclusiveChanged();
}

QString ConfigStore::audioDevice() const
{
    return m_audioDevice;
}

void ConfigStore::setAudioDevice(const QString &device)
{
    const QString normalized = device.trimmed();
    if (m_audioDevice == normalized) {
        return;
    }
    m_audioDevice = normalized.isEmpty() ? QStringLiteral("auto") : normalized;
    emit audioDeviceChanged();
}

QString ConfigStore::repeatMode() const
{
    return m_repeatMode;
}

void ConfigStore::setRepeatMode(const QString &mode)
{
    const QString normalized = mode.trimmed().toLower();
    const QString next = (normalized == QStringLiteral("one")
                          || normalized == QStringLiteral("all"))
        ? normalized
        : QStringLiteral("off");
    if (m_repeatMode == next) {
        return;
    }
    m_repeatMode = next;
    emit queueModeChanged();
}

bool ConfigStore::shuffleEnabled() const
{
    return m_shuffleEnabled;
}

void ConfigStore::setShuffleEnabled(bool enabled)
{
    if (m_shuffleEnabled == enabled) {
        return;
    }
    m_shuffleEnabled = enabled;
    emit queueModeChanged();
}

QString ConfigStore::hdrToneMapping() const
{
    return m_hdrToneMapping;
}

QString ConfigStore::subtitleSize() const
{
    return m_subtitleSize;
}

QString ConfigStore::subtitleBackground() const
{
    return m_subtitleBackground;
}

QString ConfigStore::subtitlePosition() const
{
    return m_subtitlePosition;
}

QString ConfigStore::timeDisplay() const
{
    return m_timeDisplay;
}

void ConfigStore::setHdrToneMapping(const QString &mode)
{
    const QString normalized = isHdrToneMappingId(mode)
        ? mode.trimmed().toLower()
        : defaultHdrToneMappingId();
    if (m_hdrToneMapping == normalized) {
        return;
    }
    m_hdrToneMapping = normalized;
    emit hdrToneMappingChanged();
}

void ConfigStore::setSubtitleSize(const QString &size)
{
    const QString normalized = isSubtitleSize(size) ? size.trimmed().toLower()
                                                    : defaultSubtitleSize();
    if (m_subtitleSize == normalized) {
        return;
    }
    m_subtitleSize = normalized;
    emit subtitleStyleChanged();
}

void ConfigStore::setSubtitleBackground(const QString &background)
{
    const QString normalized = isSubtitleBackground(background)
        ? background.trimmed().toLower()
        : defaultSubtitleBackground();
    if (m_subtitleBackground == normalized) {
        return;
    }
    m_subtitleBackground = normalized;
    emit subtitleStyleChanged();
}

void ConfigStore::setSubtitlePosition(const QString &position)
{
    const QString normalized = isSubtitlePosition(position)
        ? position.trimmed().toLower()
        : defaultSubtitlePosition();
    if (m_subtitlePosition == normalized) {
        return;
    }
    m_subtitlePosition = normalized;
    emit subtitleStyleChanged();
}

void ConfigStore::setTimeDisplay(const QString &mode)
{
    const QString normalized = isTimeDisplay(mode) ? normalizeTimeDisplay(mode)
                                                   : defaultTimeDisplay();
    if (m_timeDisplay == normalized) {
        return;
    }
    m_timeDisplay = normalized;
    emit timeDisplayChanged();
}

QString ConfigStore::ensureDeviceId()
{
    if (m_deviceId.isEmpty()) {
        m_deviceId = QUuid::createUuid().toString(QUuid::WithoutBraces);
    }
    return m_deviceId;
}

void ConfigStore::setSession(const QString &userId, const QString &userName, const QString &accessToken)
{
    m_userId = userId;
    m_userName = userName;
    m_accessToken = accessToken;
    emit userNameChanged();
    emit sessionChanged();
}

void ConfigStore::clearSession()
{
    const bool hadSession = hasSession();
    const bool hadUserName = !m_userName.isEmpty();
    m_userId.clear();
    m_userName.clear();
    m_accessToken.clear();
    if (hadUserName) {
        emit userNameChanged();
    }
    if (hadSession) {
        emit sessionChanged();
    }
}

bool ConfigStore::save(QString *errorMessage)
{
    ensureDeviceId();

    const QFileInfo info(m_configPath);
    QDir directory = info.absoluteDir();
    if (!directory.exists() && !QDir().mkpath(directory.absolutePath())) {
        if (errorMessage) {
            *errorMessage = QStringLiteral("Could not create the config directory.");
        }
        return false;
    }
    QFile::setPermissions(directory.absolutePath(),
                          QFileDevice::ReadOwner | QFileDevice::WriteOwner
                              | QFileDevice::ExeOwner);

    QSaveFile file(m_configPath);
    if (!file.open(QIODevice::WriteOnly)) {
        if (errorMessage) {
            *errorMessage = file.errorString();
        }
        return false;
    }
    file.setPermissions(configPermissions);

    QJsonObject object;
    object.insert(QStringLiteral("serverUrl"), m_serverUrl);
    object.insert(QStringLiteral("userId"), m_userId);
    object.insert(QStringLiteral("userName"), m_userName);
    object.insert(QStringLiteral("deviceId"), m_deviceId);
    object.insert(QStringLiteral("accessToken"), m_accessToken);
    object.insert(QStringLiteral("preferredAudioLanguage"), m_preferredAudioLanguage);
    object.insert(QStringLiteral("preferredSubtitleLanguage"), m_preferredSubtitleLanguage);
    object.insert(QStringLiteral("imageCacheLimitMb"), m_imageCacheLimitMb);
    object.insert(QStringLiteral("showInMediaControls"), m_showInMediaControls);
    object.insert(QStringLiteral("playbackQuality"), m_playbackQuality);
    object.insert(QStringLiteral("directPlayOnly"), m_directPlayOnly);
    object.insert(QStringLiteral("autoSkipSegments"), m_autoSkipSegments);
    object.insert(QStringLiteral("audioPassthrough"), m_audioPassthrough);
    object.insert(QStringLiteral("audioExclusive"), m_audioExclusive);
    object.insert(QStringLiteral("audioDevice"), m_audioDevice);
    object.insert(QStringLiteral("repeatMode"), m_repeatMode);
    object.insert(QStringLiteral("shuffleEnabled"), m_shuffleEnabled);
    object.insert(QStringLiteral("hdrToneMapping"), m_hdrToneMapping);
    object.insert(QStringLiteral("subtitleSize"), m_subtitleSize);
    object.insert(QStringLiteral("subtitleBackground"), m_subtitleBackground);
    object.insert(QStringLiteral("subtitlePosition"), m_subtitlePosition);
    object.insert(QStringLiteral("timeDisplay"), m_timeDisplay);
    object.insert(QStringLiteral("hiddenLibraryIds"), QJsonArray::fromStringList(m_hiddenLibraryIds));
    object.insert(QStringLiteral("libraryOrderIds"), QJsonArray::fromStringList(m_libraryOrderIds));
    object.insert(QStringLiteral("libraryIcons"), QJsonObject::fromVariantMap(m_libraryIcons));
    object.insert(QStringLiteral("theme"), m_theme);
    object.insert(QStringLiteral("accentColor"), m_accentColor);
    object.insert(QStringLiteral("interfaceScale"), m_interfaceScale);
    object.insert(QStringLiteral("posterSize"), m_posterSize);
    object.insert(QStringLiteral("cornerStyle"), m_cornerStyle);
    object.insert(QStringLiteral("showTitlesUnderPosters"), m_showTitlesUnderPosters);
    object.insert(QStringLiteral("homeHeroAutoRotate"), m_homeHeroAutoRotate);
    object.insert(QStringLiteral("backdropDimming"), m_backdropDimming);
    object.insert(QStringLiteral("reduceMotion"), m_reduceMotion);
    object.insert(QStringLiteral("scrollSpeed"), m_scrollSpeed);

    const QByteArray data = QJsonDocument(object).toJson(QJsonDocument::Indented);
    if (file.write(data) != data.size()) {
        if (errorMessage) {
            *errorMessage = file.errorString();
        }
        file.cancelWriting();
        return false;
    }
    if (!file.commit()) {
        if (errorMessage) {
            *errorMessage = file.errorString();
        }
        return false;
    }

    QFile::setPermissions(m_configPath, configPermissions);
    return true;
}

void ConfigStore::load()
{
    QFile file(m_configPath);
    if (!file.exists()) {
        return;
    }

    QFile::setPermissions(m_configPath, configPermissions);

    if (!file.open(QIODevice::ReadOnly)) {
        qWarning() << "Could not read config:" << file.errorString();
        return;
    }

    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(file.readAll(), &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
        qWarning() << "Config is not valid JSON; ignoring it.";
        return;
    }

    apply(document.object());
}

void ConfigStore::apply(const QJsonObject &object)
{
    const QString serverUrl = object.value(QStringLiteral("serverUrl")).toString();
    if (!serverUrl.isEmpty()) {
        m_serverUrl = serverUrl;
    }
    m_userId = object.value(QStringLiteral("userId")).toString();
    m_userName = object.value(QStringLiteral("userName")).toString();
    m_deviceId = object.value(QStringLiteral("deviceId")).toString();
    m_accessToken = object.value(QStringLiteral("accessToken")).toString();
    m_preferredAudioLanguage =
        object.value(QStringLiteral("preferredAudioLanguage")).toString().trimmed().toLower();
    m_preferredSubtitleLanguage = normalizeSubtitleLanguage(
        object.value(QStringLiteral("preferredSubtitleLanguage")).toString());
    const int limit = object.value(QStringLiteral("imageCacheLimitMb")).toInt(512);
    m_imageCacheLimitMb = qBound(32, limit, 4096);
    m_showInMediaControls =
        object.value(QStringLiteral("showInMediaControls")).toBool(true);
    const QString quality =
        object.value(QStringLiteral("playbackQuality")).toString().trimmed().toLower();
    m_playbackQuality = isPlaybackQualityId(quality)
        ? quality
        : defaultPlaybackQualityId();
    m_directPlayOnly = object.value(QStringLiteral("directPlayOnly")).toBool(false);
    m_autoSkipSegments =
        object.value(QStringLiteral("autoSkipSegments")).toBool(false);
    m_audioPassthrough =
        object.value(QStringLiteral("audioPassthrough")).toBool(false);
    m_audioExclusive =
        object.value(QStringLiteral("audioExclusive")).toBool(false);
    const QString audioDevice =
        object.value(QStringLiteral("audioDevice")).toString().trimmed();
    m_audioDevice = audioDevice.isEmpty() ? QStringLiteral("auto") : audioDevice;
    const QString repeatMode =
        object.value(QStringLiteral("repeatMode")).toString().trimmed().toLower();
    m_repeatMode = (repeatMode == QStringLiteral("one")
                    || repeatMode == QStringLiteral("all"))
        ? repeatMode
        : QStringLiteral("off");
    m_shuffleEnabled =
        object.value(QStringLiteral("shuffleEnabled")).toBool(false);
    const QString toneMapping =
        object.value(QStringLiteral("hdrToneMapping")).toString().trimmed().toLower();
    m_hdrToneMapping = isHdrToneMappingId(toneMapping)
        ? toneMapping
        : defaultHdrToneMappingId();
    const QString subtitleSize =
        object.value(QStringLiteral("subtitleSize")).toString().trimmed().toLower();
    m_subtitleSize = isSubtitleSize(subtitleSize)
        ? subtitleSize
        : defaultSubtitleSize();
    const QString subtitleBackground =
        object.value(QStringLiteral("subtitleBackground")).toString().trimmed().toLower();
    m_subtitleBackground = isSubtitleBackground(subtitleBackground)
        ? subtitleBackground
        : defaultSubtitleBackground();
    const QString subtitlePosition =
        object.value(QStringLiteral("subtitlePosition")).toString().trimmed().toLower();
    m_subtitlePosition = isSubtitlePosition(subtitlePosition)
        ? subtitlePosition
        : defaultSubtitlePosition();
    const QString timeDisplay =
        object.value(QStringLiteral("timeDisplay")).toString().trimmed();
    m_timeDisplay = isTimeDisplay(timeDisplay)
        ? normalizeTimeDisplay(timeDisplay)
        : defaultTimeDisplay();
    m_hiddenLibraryIds.clear();
    for (const QJsonValue &value :
         object.value(QStringLiteral("hiddenLibraryIds")).toArray()) {
        if (!value.toString().isEmpty() && !m_hiddenLibraryIds.contains(value.toString())) {
            m_hiddenLibraryIds.append(value.toString());
        }
    }
    m_libraryOrderIds.clear();
    for (const QJsonValue &value :
         object.value(QStringLiteral("libraryOrderIds")).toArray()) {
        if (!value.toString().isEmpty() && !m_libraryOrderIds.contains(value.toString())) {
            m_libraryOrderIds.append(value.toString());
        }
    }
    m_libraryIcons.clear();
    const QJsonObject iconsObj = object.value(QStringLiteral("libraryIcons")).toObject();
    for (auto it = iconsObj.begin(); it != iconsObj.end(); ++it) {
        if (!it.key().isEmpty() && !it.value().toString().isEmpty()) {
            m_libraryIcons.insert(it.key(), it.value().toString());
        }
    }
    const ThemeDefinition def = ThemePalette::themeById(
        object.value(QStringLiteral("theme")).toString(QStringLiteral("midnight")));
    m_theme = def.id;
    const QString rawAccent =
        object.value(QStringLiteral("accentColor")).toString().trimmed().toLower();
    m_accentColor = def.defaultAccent;
    for (const ThemeAccent &accent : def.accents) {
        if (accent.id == rawAccent) {
            m_accentColor = accent.id;
            break;
        }
    }
    const int scale = object.value(QStringLiteral("interfaceScale")).toInt(100);
    m_interfaceScale = (scale == 90 || scale == 100 || scale == 110 || scale == 125)
        ? scale : 100;
    const QString posterSize =
        object.value(QStringLiteral("posterSize")).toString().trimmed().toLower();
    m_posterSize = (posterSize == QStringLiteral("small")
                    || posterSize == QStringLiteral("medium")
                    || posterSize == QStringLiteral("large"))
        ? posterSize : QStringLiteral("medium");
    const QString cornerStyle =
        object.value(QStringLiteral("cornerStyle")).toString().trimmed().toLower();
    m_cornerStyle = (cornerStyle == QStringLiteral("sharp")
                     || cornerStyle == QStringLiteral("rounded")
                     || cornerStyle == QStringLiteral("extra-rounded"))
        ? cornerStyle : QStringLiteral("rounded");
    m_showTitlesUnderPosters =
        object.value(QStringLiteral("showTitlesUnderPosters")).toBool(true);
    m_homeHeroAutoRotate =
        object.value(QStringLiteral("homeHeroAutoRotate")).toBool(true);
    const QString dimming =
        object.value(QStringLiteral("backdropDimming")).toString().trimmed().toLower();
    if (dimming == QStringLiteral("light")
        || dimming == QStringLiteral("normal")
        || dimming == QStringLiteral("strong")) {
        m_backdropDimming = dimming;
    } else {
        m_backdropDimming = QStringLiteral("normal");
    }
    m_reduceMotion = object.value(QStringLiteral("reduceMotion")).toBool(false);
    const QString scrollSpeed =
        object.value(QStringLiteral("scrollSpeed")).toString().trimmed().toLower();
    if (scrollSpeed == QStringLiteral("slow")
        || scrollSpeed == QStringLiteral("normal")
        || scrollSpeed == QStringLiteral("fast")) {
        m_scrollSpeed = scrollSpeed;
    } else {
        m_scrollSpeed = QStringLiteral("normal");
    }
}
