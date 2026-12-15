pragma Singleton

import QtQuick

QtObject {
    // Appearance settings (bound in Main.qml)
    property int interfaceScalePercent: 100
    property string posterSizeMode: "medium"
    property string cornerStyleMode: "rounded"
    property bool showTitlesUnderPosters: true
    property bool homeHeroAutoRotate: true
    property string backdropDimmingMode: "normal"
    property bool reduceMotion: false
    readonly property real uiScale: interfaceScalePercent / 100.0

    // Typography
    readonly property string fontFamily: "Inter"
    readonly property int weightRegular: Font.Normal
    readonly property int weightMedium: Font.Medium
    readonly property int weightSemiBold: Font.DemiBold
    readonly property int weightBold: Font.Bold

    readonly property int displaySize: Math.round(56 * uiScale)
    readonly property int titleSize: Math.round(32 * uiScale)
    readonly property int headingSize: Math.round(24 * uiScale)
    readonly property int subheadingSize: Math.round(18 * uiScale)
    readonly property int bodySize: Math.round(16 * uiScale)
    readonly property int labelSize: Math.round(14 * uiScale)
    readonly property int captionSize: Math.round(12 * uiScale)
    readonly property int microSize: Math.round(11 * uiScale)
    readonly property real bodyLineHeight: 1.35
    readonly property real headingLetterSpacing: -0.4
    readonly property real titleLetterSpacing: -0.6
    readonly property real heroTitleLetterSpacing: -1.2

    // Live palette (bound from SettingsController.palette in Main.qml).
    property var palette: ({})
    readonly property string themeId: palette.themeId || "midnight"
    readonly property string accentId: palette.accentId || "ice"
    readonly property bool light: palette.light === true

    readonly property color background: palette.background || "#08090B"
    readonly property color backgroundElevated: palette.backgroundElevated || "#0D0E11"
    readonly property color surface: palette.surface || "#111317"
    readonly property color surfaceRaised: palette.surfaceRaised || "#17191E"
    readonly property color surfaceHover: palette.surfaceHover || "#1E2127"
    readonly property color surfaceActive: palette.surfaceActive || "#252930"
    readonly property color hairline: palette.hairline || "#292D34"
    readonly property color line: hairline
    readonly property color lineStrong: palette.lineStrong || "#3A3F48"
    readonly property color textPrimary: palette.textPrimary || "#F4F4F2"
    readonly property color textSecondary: palette.textSecondary || "#A8ABB2"
    readonly property color textTertiary: palette.textTertiary || "#7E838D"
    readonly property color textDisabled: palette.textDisabled || "#4A4E56"
    readonly property color accent: palette.accent || "#D4E4F7"
    readonly property color accentText: palette.accentText || "#08090B"
    readonly property color accentSurface: palette.accentSurface || "#2ED4E4F7"
    readonly property color focusRing: palette.focusRing || "#D4E4F7"
    readonly property color focus: focusRing
    readonly property color scrim: palette.scrim || "#000000"
    readonly property color skeleton: palette.skeleton || "#1A1D22"
    readonly property color skeletonHighlight: palette.skeletonHighlight || "#24282F"
    readonly property color danger: palette.danger || "#F2A6A6"
    readonly property color success: palette.success || "#A8D5B5"
    readonly property color transparent: "#00000000"
    readonly property color scrimTransparent: palette.scrimTransparent || "#00000000"
    readonly property color scrimSoft: palette.scrimSoft || "#99000000"
    readonly property color scrimMedium: palette.scrimMedium || "#CC000000"
    readonly property color playerGradientStrong: palette.playerGradientStrong || "#99000000"
    readonly property color progressTrack: palette.progressTrack || "#40FFFFFF"
    readonly property color progressTrackOnLight: palette.progressTrackOnLight || "#33000000"
    readonly property color progressFill: palette.progressFill || accent
    readonly property color navRailBackground: palette.navRailBackground || "#0A0B0D"
    readonly property color heroTextPrimary: palette.heroTextPrimary || "#F4F4F2"
    readonly property color heroTextSecondary: palette.heroTextSecondary || "#D0D4DC"
    readonly property color heroTextTertiary: palette.heroTextTertiary || "#9CA3AF"

    // Spacing scale: 4 / 8 / 12 / 16 / 24 / 32 / 48
    readonly property int space1: Math.max(2, Math.round(4 * uiScale))
    readonly property int space2: Math.max(4, Math.round(8 * uiScale))
    readonly property int space3: Math.round(12 * uiScale)
    readonly property int space4: Math.round(16 * uiScale)
    readonly property int space5: Math.round(24 * uiScale)
    readonly property int space6: Math.round(32 * uiScale)
    readonly property int space7: Math.round(48 * uiScale)

    // Radius scale
    readonly property int radiusSmall: cornerStyleMode === "sharp" ? 2
        : cornerStyleMode === "extra-rounded" ? 6 : 4
    readonly property int radiusMedium: cornerStyleMode === "sharp" ? 3
        : cornerStyleMode === "extra-rounded" ? 14 : 8
    readonly property int radiusLarge: cornerStyleMode === "sharp" ? 4
        : cornerStyleMode === "extra-rounded" ? 24 : 16
    readonly property int radiusXLarge: cornerStyleMode === "sharp" ? 6
        : cornerStyleMode === "extra-rounded" ? 32 : 24
    readonly property int radiusPill: 999
    readonly property int posterRadius: cornerStyleMode === "sharp" ? 2
        : cornerStyleMode === "extra-rounded" ? 12 : 6

    // Motion
    readonly property int motionFast: reduceMotion ? 0 : 150
    readonly property int motionNormal: reduceMotion ? 0 : 200
    readonly property int motionSlow: reduceMotion ? 0 : 250
    readonly property int crossFadeCleanupDelay: reduceMotion ? 0 : 300
    readonly property int easeOut: Easing.OutCubic
    readonly property int easeInOut: Easing.InOutCubic

    // Layout
    readonly property int brandMarkSize: Math.round(28 * uiScale)
    readonly property int brandLogoWidth: Math.round(220 * uiScale)
    readonly property int brandLogoHeight: Math.round(64 * uiScale)
    readonly property int windowDefaultWidth: 1440
    readonly property int windowDefaultHeight: 900
    readonly property int windowMinimumWidth: 720
    readonly property int windowMinimumHeight: 480
    readonly property int navRailCollapsedWidth: Math.round(76 * uiScale)
    readonly property int navRailExpandedWidth: Math.round(236 * uiScale)
    readonly property int navRailExpandAt: 1180
    readonly property int contentMaxWidth: 1760
    readonly property int pageMargin: Math.round(48 * uiScale)
    readonly property int basePosterWidth: posterSizeMode === "small" ? 144
        : posterSizeMode === "large" ? 208 : 176
    readonly property int posterWidth: Math.round(basePosterWidth * uiScale)
    readonly property int posterHeight: Math.round(posterWidth * 1.5)
    readonly property int posterGap: Math.round(20 * uiScale)
    readonly property int posterGridGap: Math.round(20 * uiScale)
    readonly property int gridHeaderHeight: Math.round(72 * uiScale)
    readonly property int heroHeight: Math.round(520 * uiScale)
    readonly property real heroHeightRatio: 0.58
    readonly property int heroMaxHeight: 640
    readonly property int heroContentMaxWidth: 720
    readonly property int heroLogoMaxWidth: 460
    readonly property int heroLogoMaxHeight: 144
    readonly property int heroDotSize: Math.round(6 * uiScale)
    readonly property int heroDotActiveWidth: Math.round(20 * uiScale)
    readonly property int heroDotSpacing: Math.round(6 * uiScale)
    readonly property real detailHeroHeightRatio: 0.6
    readonly property int detailHeroMaxHeight: 720
    readonly property int detailContentMaxWidth: 1520
    readonly property int detailHeroContentMaxWidth: 760
    readonly property int detailLogoMaxWidth: 520
    readonly property int detailLogoMaxHeight: 168
    readonly property int detailSectionSpacing: Math.round(48 * uiScale)
    readonly property int detailColumnGap: Math.round(32 * uiScale)
    readonly property int detailMetaLineHeight: Math.round(22 * uiScale)
    readonly property int detailLabelWidth: Math.round(132 * uiScale)
    readonly property int detailMetaPillHeight: Math.round(22 * uiScale)
    readonly property int detailMetaPillPadding: Math.round(10 * uiScale)
    readonly property int detailPrimaryHeight: Math.round(52 * uiScale)
    readonly property int detailPrimaryMinWidth: Math.round(210 * uiScale)
    readonly property int detailRoundButtonSize: Math.round(44 * uiScale)
    readonly property int detailCastAvatarSize: Math.round(96 * uiScale)
    readonly property int detailCastItemWidth: Math.round(128 * uiScale)
    readonly property int detailCastSpacing: Math.round(24 * uiScale)
    readonly property int detailOverviewMaxLines: 3
    readonly property int detailFileInfoWidth: Math.round(560 * uiScale)
    readonly property int detailScrollMargin: Math.round(24 * uiScale)
    readonly property int detailHeroBottomMargin: Math.round(40 * uiScale)
    readonly property int personPhotoSize: Math.round(168 * uiScale)
    readonly property int personHeaderMaxWidth: 1100
    readonly property int personBioMaxLines: 4
    readonly property int personSectionSpacing: Math.round(32 * uiScale)
    readonly property int heroImageMaxWidth: 1280
    readonly property int heroImageMaxHeight: 640
    readonly property int heroButtonWidth: Math.round(144 * uiScale)
    readonly property int railItemHeight: Math.round(40 * uiScale)
    readonly property int railItemSpacing: Math.round(4 * uiScale)
    readonly property int railPadding: Math.round(12 * uiScale)
    readonly property int heroImageSizeStep: 256
    readonly property int shadowOffsetY: 6
    readonly property real shadowOpacity: 0.55
    readonly property int shimmerDuration: 1400
    readonly property real iconStrokeWidth: 1.5
    readonly property int progressBarHeight: 4
    readonly property int episodeThumbWidth: Math.round(220 * uiScale)
    readonly property int episodeThumbHeight: Math.round(124 * uiScale)
    readonly property int focusRingWidth: 2
    readonly property int focusRingOffset: 3
    readonly property int hairlineWidth: 1
    readonly property int controlHeight: Math.round(44 * uiScale)
    readonly property int formMaxWidth: Math.round(420 * uiScale)
    readonly property int searchFieldMaxWidth: Math.round(560 * uiScale)
    readonly property int settingsMaxWidth: Math.round(800 * uiScale)
    readonly property int playerOverlayMargin: Math.round(32 * uiScale)
    readonly property int playerControlHeight: Math.round(44 * uiScale)
    readonly property int playerProgressHeight: 4
    readonly property int playerControlsHeight: Math.round(132 * uiScale)
    readonly property int playerSeekStep: 5
    readonly property int playerVolumeStep: 5
    readonly property real playerSubtitleDelayStep: 0.1
    readonly property int playerHideDelay: 3200
    property real wheelScrollSpeedMultiplier: 1.0
    readonly property real wheelScrollRowsHome: 1.25
    readonly property real wheelScrollRowsGrid: 0.5
    readonly property int wheelScrollDuration: reduceMotion ? 0 : 120
    readonly property int wheelScrollActivityTimeout: 180
    readonly property int scrollThrottleInterval: 16
    readonly property int playerUpNextWidth: Math.round(360 * uiScale)
    readonly property int playerUpNextImageHeight: Math.round(202 * uiScale)
    readonly property int playerButtonSize: Math.round(44 * uiScale)
    readonly property int playerIconSize: Math.round(24 * uiScale)
    readonly property int playerTimeWidth: Math.round(64 * uiScale)
    readonly property int playerTimeWidthWide: Math.round(108 * uiScale)
    readonly property int miniPlayerWidth: Math.round(480 * uiScale)
    readonly property int miniPlayerHeight: Math.round(270 * uiScale)
    readonly property int miniPlayerMinWidth: Math.round(320 * uiScale)
    readonly property int miniPlayerMinHeight: Math.round(180 * uiScale)
    readonly property int playerMenuWidth: Math.round(320 * uiScale)
    readonly property int playerMenuRowHeight: Math.round(36 * uiScale)
    readonly property int playerMenuMaxHeight: Math.round(320 * uiScale)
    readonly property int seekPreviewWidth: 240
    readonly property int seekPreviewHeight: 135
    readonly property int seekPreviewTimeWidth: 96
    readonly property int seekPreviewTimeHeight: 28
    readonly property real playerGradientHeightRatio: 0.25
    readonly property int playerHelpWidth: Math.round(560 * uiScale)
    readonly property int playerStatsWidth: Math.round(380 * uiScale)
    readonly property int drawerMaxWidth: Math.round(720 * uiScale)
    readonly property int iconSize: Math.round(20 * uiScale)
    readonly property int iconSizeSmall: Math.round(16 * uiScale)
    readonly property int iconSizeLarge: Math.round(24 * uiScale)
    readonly property int themeCardWidth: Math.round(168 * uiScale)
    readonly property int themeCardHeight: Math.round(112 * uiScale)
    readonly property int themeCardPreviewHeight: Math.round(68 * uiScale)
    readonly property int accentSwatchSize: Math.round(28 * uiScale)

    // Opacity
    readonly property real opacityMuted: 0.62
    readonly property real opacitySubtle: 0.38
    readonly property real opacityScrimTop: 0.05
    readonly property real opacityScrimBottom: 0.96
    readonly property real opacityHover: 0.08
    readonly property color posterHairline: palette.posterHairline || "#14FFFFFF"
    readonly property color pillBackground: palette.pillBackground || "#66000000"
    readonly property real posterHoverScale: reduceMotion ? 1.0 : 1.04
    readonly property real disabledOpacity: 0.45
}
