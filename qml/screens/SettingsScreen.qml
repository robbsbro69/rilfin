import QtQuick
import Rilfin

FocusScope {
    id: root

    property var controller: app.settings
    property var cacheLimits: [128, 256, 512, 1024, 2048]
    property string openIconPickerLibraryId: ""
    readonly property var libraryIconOptions: [
        "film-slate", "television-simple", "sparkle", "popcorn",
        "monitor-play", "globe-hemisphere-west", "translate", "star",
        "mask-happy", "ghost", "sword", "heart",
        "stack", "queue", "folder", "squares-four"
    ]
    property bool ready: false

    signal requestRailFocus()

    function cacheSizeLabel() {
        const size = controller.imageCacheSizeMb
        if (size < 0.1) {
            return qsTr("0 MB")
        }
        if (size < 10) {
            return qsTr("%1 MB").arg(size.toFixed(1))
        }
        return qsTr("%1 MB").arg(Math.round(size))
    }

    function saveAudioLanguage() {
        if (root.ready) {
            controller.setPreferredAudioLanguage(audioField.text)
        }
    }

    function saveSubtitleLanguage() {
        if (root.ready) {
            controller.setPreferredSubtitleLanguage(subtitleField.text)
        }
    }

    function focusFirst() {
        forceActiveFocus()
        if (themeRepeater.count > 0) {
            const firstCard = themeRepeater.itemAt(0)
            if (firstCard) {
                firstCard.forceActiveFocus()
                return
            }
        }
        audioField.forceActiveFocus()
    }

    function libraryIsHidden(libraryId) {
        return app.home.hiddenLibraryIds.indexOf(libraryId) >= 0
    }

    Keys.onEscapePressed: root.requestRailFocus()

    Rectangle {
        anchors.fill: parent
        color: Theme.background
    }

    Flickable {
        id: flick

        anchors.fill: parent
        contentWidth: width
        contentHeight: content.implicitHeight + Theme.space7
        clip: true
        interactive: false
        boundsBehavior: Flickable.StopAtBounds

        WheelHandler {
            acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
            blocking: true
            onWheel: (event) => {
                const pixel = event.pixelDelta ? event.pixelDelta.y : 0
                const notches = pixel !== 0 ? 0 : (event.angleDelta ? event.angleDelta.y / 120.0 : 0)
                const delta = pixel !== 0
                    ? -pixel
                    : -notches * (Theme.space7 * 2) * Theme.wheelScrollSpeedMultiplier
                const maxY = Math.max(0, flick.contentHeight - flick.height)
                flick.contentY = Math.max(0, Math.min(maxY, flick.contentY + delta))
                event.accepted = true
            }
        }

        Column {
            id: content

            width: Math.min(flick.width - Theme.space7 * 2, Theme.settingsMaxWidth)
            x: (flick.width - width) / 2
            topPadding: Theme.space5
            spacing: Theme.space6

            Column {
                width: parent.width
                spacing: Theme.space2

                Text {
                    text: qsTr("Settings")
                    color: Theme.textPrimary
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.titleSize
                    font.weight: Theme.weightBold
                    font.letterSpacing: Theme.titleLetterSpacing
                }

                Text {
                    text: qsTr("Appearance, account, playback and storage.")
                    color: Theme.textSecondary
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.bodySize
                }
            }

            Column {
                width: parent.width
                spacing: Theme.space3

                Text {
                    text: qsTr("Appearance")
                    color: Theme.textSecondary
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.labelSize
                    font.weight: Theme.weightSemiBold
                    font.letterSpacing: Theme.headingLetterSpacing
                }

                Rectangle {
                    width: parent.width
                    height: appearanceColumn.implicitHeight + Theme.space5 * 2
                    radius: Theme.radiusLarge
                    color: Theme.surface
                    border.width: Theme.hairlineWidth
                    border.color: Theme.line

                    Column {
                        id: appearanceColumn

                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.verticalCenter: parent.verticalCenter
                        anchors.margins: Theme.space5
                        spacing: Theme.space5

                        Column {
                            width: parent.width
                            spacing: Theme.space3

                            Text {
                                text: qsTr("Theme")
                                color: Theme.textPrimary
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.labelSize
                                font.weight: Theme.weightMedium
                            }

                            Flow {
                                width: parent.width
                                spacing: Theme.space3

                                Repeater {
                                    id: themeRepeater

                                    model: root.controller.themes

                                    Item {
                                        id: themeCard

                                        required property int index
                                        required property var modelData

                                        readonly property bool selected:
                                            root.controller.theme === modelData.id

                                        objectName: "themeCard-" + modelData.id
                                        width: Theme.themeCardWidth
                                        height: Theme.themeCardHeight
                                        activeFocusOnTab: true

                                        Keys.onReturnPressed: root.controller.setTheme(modelData.id)
                                        Keys.onEnterPressed: root.controller.setTheme(modelData.id)
                                        Keys.onSpacePressed: root.controller.setTheme(modelData.id)

                                        Rectangle {
                                            anchors.fill: parent
                                            radius: Theme.radiusMedium
                                            color: modelData.background
                                            border.width: (themeCard.selected || themeCard.activeFocus)
                                                ? Theme.focusRingWidth : Theme.hairlineWidth
                                            border.color: themeCard.activeFocus
                                                ? Theme.focusRing
                                                : themeCard.selected
                                                    ? Theme.accent
                                                    : Theme.line

                                            Rectangle {
                                                id: previewSurface

                                                anchors.left: parent.left
                                                anchors.right: parent.right
                                                anchors.top: parent.top
                                                anchors.margins: Theme.space2
                                                height: Theme.themeCardPreviewHeight
                                                radius: Theme.radiusSmall
                                                color: modelData.surface
                                                border.width: Theme.hairlineWidth
                                                border.color: modelData.hairline

                                                Column {
                                                    anchors.left: parent.left
                                                    anchors.top: parent.top
                                                    anchors.margins: Theme.space2
                                                    spacing: Theme.space1

                                                    Rectangle {
                                                        width: previewSurface.width * 0.55
                                                        height: Theme.space2
                                                        radius: Theme.radiusPill
                                                        color: modelData.textPrimary
                                                    }

                                                    Rectangle {
                                                        width: previewSurface.width * 0.38
                                                        height: Theme.space1 + 2
                                                        radius: Theme.radiusPill
                                                        color: modelData.textSecondary
                                                    }

                                                    Row {
                                                        spacing: Theme.space1

                                                        Rectangle {
                                                            width: Theme.space4
                                                            height: Theme.space3
                                                            radius: Theme.radiusSmall
                                                            color: modelData.surfaceRaised
                                                        }

                                                        Rectangle {
                                                            width: Theme.space4
                                                            height: Theme.space3
                                                            radius: Theme.radiusSmall
                                                            color: modelData.surfaceRaised
                                                        }
                                                    }
                                                }

                                                Rectangle {
                                                    anchors.right: parent.right
                                                    anchors.bottom: parent.bottom
                                                    anchors.margins: Theme.space2
                                                    width: Theme.space4
                                                    height: Theme.space4
                                                    radius: width / 2
                                                    color: themeCard.selected
                                                        ? Theme.accent : modelData.accent
                                                }
                                            }

                                            Text {
                                                anchors.left: parent.left
                                                anchors.right: parent.right
                                                anchors.bottom: parent.bottom
                                                anchors.leftMargin: Theme.space2
                                                anchors.rightMargin: Theme.space2
                                                anchors.bottomMargin: Theme.space2
                                                text: modelData.name
                                                color: modelData.textPrimary
                                                font.family: Theme.fontFamily
                                                font.pixelSize: Theme.captionSize
                                                font.weight: themeCard.selected
                                                    ? Theme.weightSemiBold : Theme.weightMedium
                                                elide: Text.ElideRight
                                                maximumLineCount: 1
                                            }
                                        }

                                        MouseArea {
                                            anchors.fill: parent
                                            cursorShape: Qt.PointingHandCursor
                                            onClicked: {
                                                themeCard.forceActiveFocus()
                                                root.controller.setTheme(modelData.id)
                                            }
                                        }
                                    }
                                }
                            }
                        }

                        Column {
                            width: parent.width
                            spacing: Theme.space2

                            Text {
                                text: qsTr("Accent colour")
                                color: Theme.textPrimary
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.labelSize
                                font.weight: Theme.weightMedium
                            }

                            Flow {
                                width: parent.width
                                spacing: Theme.space2

                                Repeater {
                                    model: root.controller.currentThemeAccents

                                    Item {
                                        id: swatchItem

                                        required property int index
                                        required property var modelData

                                        readonly property bool selected:
                                            root.controller.accentColor === modelData.id

                                        objectName: "accentSwatch-" + modelData.id
                                        width: Theme.accentSwatchSize + Theme.space2
                                        height: Theme.accentSwatchSize + Theme.space2
                                        activeFocusOnTab: true

                                        Keys.onReturnPressed: root.controller.setAccentColor(modelData.id)
                                        Keys.onEnterPressed: root.controller.setAccentColor(modelData.id)
                                        Keys.onSpacePressed: root.controller.setAccentColor(modelData.id)

                                        Rectangle {
                                            anchors.fill: parent
                                            radius: width / 2
                                            color: Theme.transparent
                                            border.width: (swatchItem.selected || swatchItem.activeFocus)
                                                ? Theme.focusRingWidth : 0
                                            border.color: swatchItem.activeFocus
                                                ? Theme.focusRing : Theme.textPrimary
                                        }

                                        Rectangle {
                                            anchors.centerIn: parent
                                            width: Theme.accentSwatchSize
                                            height: Theme.accentSwatchSize
                                            radius: width / 2
                                            color: modelData.color
                                            border.width: Theme.hairlineWidth
                                            border.color: Theme.posterHairline
                                        }

                                        MouseArea {
                                            anchors.fill: parent
                                            cursorShape: Qt.PointingHandCursor
                                            onClicked: {
                                                swatchItem.forceActiveFocus()
                                                root.controller.setAccentColor(modelData.id)
                                            }
                                        }
                                    }
                                }
                            }
                        }

                        OptionRow {
                            label: qsTr("Interface scale")
                            prefix: "interfaceScale-"
                            currentValue: String(root.controller.interfaceScale)
                            options: [
                                { value: "90", label: "90%" },
                                { value: "100", label: "100%" },
                                { value: "110", label: "110%" },
                                { value: "125", label: "125%" }
                            ]
                            onSelected: (val) => root.controller.setInterfaceScale(Number(val))
                        }

                        OptionRow {
                            label: qsTr("Poster size")
                            prefix: "posterSize-"
                            currentValue: root.controller.posterSize
                            options: [
                                { value: "small", label: qsTr("Small") },
                                { value: "medium", label: qsTr("Medium") },
                                { value: "large", label: qsTr("Large") }
                            ]
                            onSelected: (val) => root.controller.setPosterSize(val)
                        }

                        OptionRow {
                            label: qsTr("Corner style")
                            prefix: "cornerStyle-"
                            currentValue: root.controller.cornerStyle
                            options: [
                                { value: "sharp", label: qsTr("Sharp") },
                                { value: "rounded", label: qsTr("Rounded") },
                                { value: "extra-rounded", label: qsTr("Extra rounded") }
                            ]
                            onSelected: (val) => root.controller.setCornerStyle(val)
                        }

                        ToggleSettingRow {
                            label: qsTr("Show titles under posters")
                            toggleObjectName: "showTitlesToggle"
                            checked: root.controller.showTitlesUnderPosters
                            onToggled: root.controller.setShowTitlesUnderPosters(
                                           !root.controller.showTitlesUnderPosters)
                        }

                        ToggleSettingRow {
                            label: qsTr("Home hero auto-rotate")
                            toggleObjectName: "heroRotateToggle"
                            checked: root.controller.homeHeroAutoRotate
                            onToggled: root.controller.setHomeHeroAutoRotate(
                                           !root.controller.homeHeroAutoRotate)
                        }

                        OptionRow {
                            label: qsTr("Backdrop dimming")
                            prefix: "backdropDimming-"
                            currentValue: root.controller.backdropDimming
                            options: [
                                { value: "light", label: qsTr("Light") },
                                { value: "normal", label: qsTr("Normal") },
                                { value: "strong", label: qsTr("Strong") }
                            ]
                            onSelected: (val) => root.controller.setBackdropDimming(val)
                        }

                        ToggleSettingRow {
                            label: qsTr("Reduce motion")
                            toggleObjectName: "reduceMotionToggle"
                            checked: root.controller.reduceMotion
                            onToggled: root.controller.setReduceMotion(
                                           !root.controller.reduceMotion)
                        }

                        OptionRow {
                            label: qsTr("Scroll speed")
                            prefix: "scrollSpeed-"
                            currentValue: root.controller.scrollSpeed
                            options: [
                                { value: "slow", label: qsTr("Slow") },
                                { value: "normal", label: qsTr("Normal") },
                                { value: "fast", label: qsTr("Fast") }
                            ]
                            onSelected: (val) => root.controller.setScrollSpeed(val)
                        }

                        RilfinButton {
                            objectName: "resetAppearanceButton"
                            width: Theme.space7 * 4 + Theme.space4
                            text: qsTr("Reset appearance")
                            onClicked: root.controller.resetAppearance()
                        }
                    }
                }
            }

            Column {
                width: parent.width
                spacing: Theme.space3

                Text {
                    text: qsTr("Account")
                    color: Theme.textSecondary
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.labelSize
                    font.weight: Theme.weightSemiBold
                    font.letterSpacing: Theme.headingLetterSpacing
                }

                Rectangle {
                    width: parent.width
                    height: accountColumn.implicitHeight + Theme.space5 * 2
                    radius: Theme.radiusLarge
                    color: Theme.surface
                    border.width: Theme.hairlineWidth
                    border.color: Theme.line

                    Column {
                        id: accountColumn

                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.verticalCenter: parent.verticalCenter
                        anchors.margins: Theme.space5
                        spacing: Theme.space4

                        SettingsRow {
                            label: qsTr("Signed in")
                            value: root.controller.userName
                        }

                        SettingsRow {
                            label: qsTr("Server")
                            value: root.controller.serverUrl
                        }

                        SettingsRow {
                            label: qsTr("Version")
                            value: root.controller.appVersion
                        }

                        Item {
                            width: parent.width
                            height: logoutButton.height

                            RilfinButton {
                                id: logoutButton
                                objectName: "logoutButton"

                                width: Theme.space7 * 4
                                text: qsTr("Sign out")
                                enabled: !app.auth.busy
                                onClicked: root.controller.logout()
                            }
                        }
                    }
                }
            }

            Column {
                width: parent.width
                spacing: Theme.space3

                Text {
                    text: qsTr("Playback")
                    color: Theme.textSecondary
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.labelSize
                    font.weight: Theme.weightSemiBold
                    font.letterSpacing: Theme.headingLetterSpacing
                }

                Rectangle {
                    width: parent.width
                    height: playbackColumn.implicitHeight + Theme.space5 * 2
                    radius: Theme.radiusLarge
                    color: Theme.surface
                    border.width: Theme.hairlineWidth
                    border.color: Theme.line

                    Column {
                        id: playbackColumn

                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.verticalCenter: parent.verticalCenter
                        anchors.margins: Theme.space5
                        spacing: Theme.space4

                        Row {
                            width: parent.width
                            spacing: Theme.space4

                            Column {
                                width: (parent.width - Theme.space4) / 2
                                spacing: Theme.space2

                                Text {
                                    text: qsTr("Preferred audio language")
                                    color: Theme.textPrimary
                                    font.family: Theme.fontFamily
                                    font.pixelSize: Theme.labelSize
                                    font.weight: Theme.weightMedium
                                }

                                RilfinTextField {
                                    id: audioField
                                    objectName: "preferredAudioField"
                                    accessibleName: qsTr("Preferred audio language")

                                    width: parent.width
                                    placeholderText: qsTr("File default")
                                    inputMethodHints: Qt.ImhNoAutoUppercase | Qt.ImhNoPredictiveText
                                    onAccepted: root.saveAudioLanguage()
                                    onHasActiveFocusChanged: {
                                        if (!hasActiveFocus) {
                                            root.saveAudioLanguage()
                                        }
                                    }
                                }
                            }

                            Column {
                                width: (parent.width - Theme.space4) / 2
                                spacing: Theme.space2

                                Text {
                                    text: qsTr("Preferred subtitle language")
                                    color: Theme.textPrimary
                                    font.family: Theme.fontFamily
                                    font.pixelSize: Theme.labelSize
                                    font.weight: Theme.weightMedium
                                }

                                RilfinTextField {
                                    id: subtitleField
                                    objectName: "preferredSubtitleField"
                                    accessibleName: qsTr("Preferred subtitle language")

                                    width: parent.width
                                    placeholderText: qsTr("eng (empty = off)")
                                    inputMethodHints: Qt.ImhNoAutoUppercase | Qt.ImhNoPredictiveText
                                    onAccepted: root.saveSubtitleLanguage()
                                    onHasActiveFocusChanged: {
                                        if (!hasActiveFocus) {
                                            root.saveSubtitleLanguage()
                                        }
                                    }
                                }
                            }
                        }

                        OptionRow {
                            objectName: "qualityRow"
                            label: qsTr("Quality")
                            prefix: "quality-"
                            currentValue: root.controller.playbackQuality
                            options: root.controller.playbackQualities
                            onSelected: (value) => root.controller.setPlaybackQuality(value)
                        }

                        ToggleSettingRow {
                            label: qsTr("Direct play only")
                            toggleObjectName: "directPlayOnlyToggle"
                            checked: root.controller.directPlayOnly
                            onToggled: root.controller.setDirectPlayOnly(!root.controller.directPlayOnly)
                        }

                        Text {
                            width: parent.width
                            text: qsTr("Auto plays the original file when the server and player support it and transcodes only when needed. Direct play only never transcodes; incompatible files will not play.")
                            color: Theme.textTertiary
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.captionSize
                            wrapMode: Text.WordWrap
                            lineHeight: Theme.bodyLineHeight
                        }

                        ToggleSettingRow {
                            label: qsTr("Auto-skip intro and credits")
                            toggleObjectName: "autoSkipSegmentsToggle"
                            checked: root.controller.autoSkipSegments
                            onToggled: root.controller.setAutoSkipSegments(!root.controller.autoSkipSegments)
                        }

                        Text {
                            width: parent.width
                            text: qsTr("Automatically seeks past intros and advances when credits begin. Requires a media-segment provider such as Intro Skipper on the Jellyfin server.")
                            color: Theme.textTertiary
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.captionSize
                            wrapMode: Text.WordWrap
                            lineHeight: Theme.bodyLineHeight
                        }

                        OptionRow {
                            objectName: "subtitleSizeRow"
                            label: qsTr("Subtitle size")
                            prefix: "subtitleSize-"
                            currentValue: root.controller.subtitleSize
                            options: root.controller.subtitleSizes
                            onSelected: (value) => root.controller.setSubtitleSize(value)
                        }

                        OptionRow {
                            objectName: "subtitleBackgroundRow"
                            label: qsTr("Subtitle background")
                            prefix: "subtitleBackground-"
                            currentValue: root.controller.subtitleBackground
                            options: root.controller.subtitleBackgrounds
                            onSelected: (value) => root.controller.setSubtitleBackground(value)
                        }

                        OptionRow {
                            objectName: "subtitlePositionRow"
                            label: qsTr("Subtitle position")
                            prefix: "subtitlePosition-"
                            currentValue: root.controller.subtitlePosition
                            options: root.controller.subtitlePositions
                            onSelected: (value) => root.controller.setSubtitlePosition(value)
                        }

                        Text {
                            width: parent.width
                            text: qsTr("Subtitle delay is adjusted in the player with Z and X, and reset with Shift+Z.")
                            color: Theme.textTertiary
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.captionSize
                            wrapMode: Text.WordWrap
                            lineHeight: Theme.bodyLineHeight
                        }

                        OptionRow {
                            objectName: "timeDisplayRow"
                            label: qsTr("Time display")
                            prefix: "timeDisplay-"
                            currentValue: root.controller.timeDisplay
                            options: root.controller.timeDisplays
                            onSelected: (value) => root.controller.setTimeDisplay(value)
                        }

                        OptionRow {
                            objectName: "hdrToneMappingRow"
                            label: qsTr("HDR tone mapping")
                            prefix: "hdrToneMapping-"
                            currentValue: root.controller.hdrToneMapping
                            options: root.controller.hdrToneMappings
                            onSelected: (value) => root.controller.setHdrToneMapping(value)
                        }

                        ToggleSettingRow {
                            label: qsTr("Audio passthrough")
                            toggleObjectName: "audioPassthroughToggle"
                            checked: root.controller.audioPassthrough
                            onToggled: root.controller.setAudioPassthrough(!root.controller.audioPassthrough)
                        }

                        ToggleSettingRow {
                            label: qsTr("Exclusive audio output")
                            toggleObjectName: "audioExclusiveToggle"
                            checked: root.controller.audioExclusive
                            onToggled: root.controller.setAudioExclusive(!root.controller.audioExclusive)
                        }

                        Text {
                            width: parent.width
                            text: qsTr("Audio passthrough sends AC3, E-AC3, DTS and TrueHD bitstreams to your receiver over HDMI. Exclusive output takes direct control of the audio device. Both are off by default. Turn them off if you use PipeWire mixing or ordinary speakers, or if playback does not start with passthrough enabled.")
                            color: Theme.textTertiary
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.captionSize
                            wrapMode: Text.WordWrap
                            lineHeight: Theme.bodyLineHeight
                        }

                        Row {
                            width: parent.width
                            spacing: Theme.space4

                            Text {
                                width: parent.width - toggle.width - Theme.space4
                                text: qsTr("Show in system media controls")
                                color: Theme.textPrimary
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.labelSize
                                font.weight: Theme.weightMedium
                                anchors.verticalCenter: parent.verticalCenter
                                wrapMode: Text.WordWrap
                            }

                            Rectangle {
                                id: toggle
                                objectName: "mediaControlsToggle"

                                readonly property bool enabledValue: root.controller.showInMediaControls

                                width: Theme.space7 + Theme.space4
                                height: Theme.space6
                                radius: Theme.radiusPill
                                color: enabledValue ? Theme.accent : Theme.surfaceRaised
                                border.width: activeFocus ? Theme.focusRingWidth : Theme.hairlineWidth
                                border.color: activeFocus ? Theme.focusRing : Theme.line
                                activeFocusOnTab: true
                                anchors.verticalCenter: parent.verticalCenter

                                Keys.onReturnPressed: root.controller.setShowInMediaControls(!enabledValue)
                                Keys.onEnterPressed: root.controller.setShowInMediaControls(!enabledValue)
                                Keys.onSpacePressed: root.controller.setShowInMediaControls(!enabledValue)

                                Rectangle {
                                    width: Theme.space5
                                    height: Theme.space5
                                    radius: Theme.radiusPill
                                    color: toggle.enabledValue ? Theme.accentText : Theme.textSecondary
                                    anchors.verticalCenter: parent.verticalCenter
                                    x: toggle.enabledValue
                                        ? toggle.width - width - Theme.space1
                                        : Theme.space1

                                    Behavior on x {
                                        NumberAnimation {
                                            duration: Theme.motionFast
                                            easing.type: Theme.easeOut
                                        }
                                    }
                                }

                                MouseArea {
                                    anchors.fill: parent
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: root.controller.setShowInMediaControls(!toggle.enabledValue)
                                }
                            }
                        }

                        Text {
                            width: parent.width
                            text: qsTr("Use ISO 639-2 codes such as eng, jpn or spa. Leave a field empty to use the file's default audio or to keep subtitles off.")
                            color: Theme.textTertiary
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.captionSize
                            wrapMode: Text.WordWrap
                            lineHeight: Theme.bodyLineHeight
                        }
                    }
                }
            }

            Column {
                width: parent.width
                spacing: Theme.space3

                Text {
                    text: qsTr("Image cache")
                    color: Theme.textSecondary
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.labelSize
                    font.weight: Theme.weightSemiBold
                    font.letterSpacing: Theme.headingLetterSpacing
                }

                Rectangle {
                    width: parent.width
                    height: cacheColumn.implicitHeight + Theme.space5 * 2
                    radius: Theme.radiusLarge
                    color: Theme.surface
                    border.width: Theme.hairlineWidth
                    border.color: Theme.line

                    Column {
                        id: cacheColumn

                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.verticalCenter: parent.verticalCenter
                        anchors.margins: Theme.space5
                        spacing: Theme.space4

                        Row {
                            width: parent.width
                            spacing: Theme.space4

                            Text {
                                text: qsTr("Limit")
                                color: Theme.textPrimary
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.labelSize
                                font.weight: Theme.weightMedium
                                width: Theme.space7 * 2
                                anchors.verticalCenter: parent.verticalCenter
                            }

                            Flow {
                                width: parent.width - Theme.space7 * 2 - Theme.space4
                                spacing: Theme.space2

                                Repeater {
                                    model: root.cacheLimits

                                    Rectangle {
                                        id: limitPill
                                        objectName: "cacheLimit" + modelData

                                        readonly property bool selected: root.controller.imageCacheLimitMb === modelData
                                        readonly property bool focused: activeFocus

                                        activeFocusOnTab: true
                                        width: limitLabel.implicitWidth + Theme.space4 * 2
                                        height: Theme.space6
                                        radius: Theme.radiusPill
                                        color: selected ? Theme.accent : Theme.surfaceRaised
                                        border.width: focused ? Theme.focusRingWidth : Theme.hairlineWidth
                                        border.color: focused ? Theme.focusRing : Theme.line

                                        Keys.onReturnPressed: root.controller.setImageCacheLimitMb(modelData)
                                        Keys.onEnterPressed: root.controller.setImageCacheLimitMb(modelData)
                                        Keys.onSpacePressed: root.controller.setImageCacheLimitMb(modelData)

                                        Text {
                                            id: limitLabel

                                            anchors.centerIn: parent
                                            text: qsTr("%1 MB").arg(modelData)
                                            color: limitPill.selected ? Theme.accentText : Theme.textSecondary
                                            font.family: Theme.fontFamily
                                            font.pixelSize: Theme.captionSize
                                            font.weight: limitPill.selected ? Theme.weightSemiBold : Theme.weightRegular
                                        }

                                        MouseArea {
                                            anchors.fill: parent
                                            cursorShape: Qt.PointingHandCursor
                                            onClicked: root.controller.setImageCacheLimitMb(modelData)
                                        }
                                    }
                                }
                            }
                        }

                        Row {
                            width: parent.width
                            spacing: Theme.space4

                            Text {
                                text: qsTr("Current size")
                                color: Theme.textPrimary
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.labelSize
                                font.weight: Theme.weightMedium
                                width: Theme.space7 * 2
                            }

                            Text {
                                text: root.cacheSizeLabel()
                                color: Theme.textSecondary
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.labelSize
                            }
                        }

                        Text {
                            width: parent.width
                            text: root.controller.imageCachePath
                            color: Theme.textTertiary
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.microSize
                            elide: Text.ElideMiddle
                        }

                        RilfinButton {
                            objectName: "clearCacheButton"
                            width: Theme.space7 * 4
                            text: qsTr("Clear cache")
                            onClicked: root.controller.clearImageCache()
                        }
                    }
                }
            }

            Column {
                width: parent.width
                spacing: Theme.space3

                Text {
                    text: qsTr("Library rail")
                    color: Theme.textSecondary
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.labelSize
                    font.weight: Theme.weightSemiBold
                    font.letterSpacing: Theme.headingLetterSpacing
                }

                Rectangle {
                    width: parent.width
                    height: libraryColumn.implicitHeight + Theme.space5 * 2
                    radius: Theme.radiusLarge
                    color: Theme.surface
                    border.width: Theme.hairlineWidth
                    border.color: Theme.line

                    Column {
                        id: libraryColumn

                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.verticalCenter: parent.verticalCenter
                        anchors.margins: Theme.space5
                        spacing: Theme.space1

                        Repeater {
                            model: app.home.allLibraries

                            Column {
                                id: libraryRow

                                required property int index
                                required property var modelData

                                readonly property string libraryId: modelData.id
                                readonly property bool hidden: root.libraryIsHidden(libraryId)
                                readonly property bool pickerOpen:
                                    root.openIconPickerLibraryId === libraryId
                                readonly property string currentIcon: {
                                    const icons = app.home.libraryIcons
                                    if (icons && icons[libraryId] !== undefined
                                        && icons[libraryId] !== "") {
                                        return icons[libraryId]
                                    }
                                    return modelData.iconKind !== undefined
                                        && modelData.iconKind !== ""
                                        ? modelData.iconKind : "squares-four"
                                }

                                width: libraryColumn.width
                                spacing: Theme.space2

                                Item {
                                    width: parent.width
                                    height: Theme.controlHeight + Theme.space2

                                    Rectangle {
                                        id: libraryIconButton

                                        objectName: "libraryIconButton-" + libraryRow.libraryId
                                        anchors.left: parent.left
                                        anchors.verticalCenter: parent.verticalCenter
                                        width: Theme.space6 + Theme.space1
                                        height: Theme.space6 + Theme.space1
                                        radius: Theme.radiusMedium
                                        color: libraryRow.pickerOpen || iconButtonMouse.containsMouse
                                            ? Theme.surfaceHover : Theme.surfaceRaised
                                        border.width: libraryIconButton.activeFocus
                                            ? Theme.focusRingWidth : Theme.hairlineWidth
                                        border.color: libraryIconButton.activeFocus
                                            ? Theme.focusRing
                                            : libraryRow.pickerOpen ? Theme.accent : Theme.line
                                        activeFocusOnTab: true

                                        Keys.onReturnPressed: root.openIconPickerLibraryId =
                                            libraryRow.pickerOpen ? "" : libraryRow.libraryId
                                        Keys.onEnterPressed: root.openIconPickerLibraryId =
                                            libraryRow.pickerOpen ? "" : libraryRow.libraryId
                                        Keys.onSpacePressed: root.openIconPickerLibraryId =
                                            libraryRow.pickerOpen ? "" : libraryRow.libraryId

                                        Icon {
                                            anchors.centerIn: parent
                                            name: libraryRow.currentIcon
                                            size: Theme.iconSize
                                            color: libraryRow.hidden
                                                ? Theme.textDisabled
                                                : libraryRow.pickerOpen
                                                    ? Theme.accent : Theme.textSecondary
                                        }

                                        MouseArea {
                                            id: iconButtonMouse

                                            anchors.fill: parent
                                            hoverEnabled: true
                                            cursorShape: Qt.PointingHandCursor
                                            onClicked: {
                                                libraryIconButton.forceActiveFocus()
                                                root.openIconPickerLibraryId =
                                                    libraryRow.pickerOpen ? "" : libraryRow.libraryId
                                            }
                                        }
                                    }

                                    Column {
                                        anchors.left: libraryIconButton.right
                                        anchors.leftMargin: Theme.space3
                                        anchors.right: libraryControls.left
                                        anchors.rightMargin: Theme.space3
                                        anchors.verticalCenter: parent.verticalCenter
                                        spacing: Theme.space1

                                        Text {
                                            width: parent.width
                                            text: modelData.name
                                            color: libraryRow.hidden
                                                ? Theme.textTertiary : Theme.textPrimary
                                            font.family: Theme.fontFamily
                                            font.pixelSize: Theme.labelSize
                                            font.weight: Theme.weightMedium
                                            elide: Text.ElideRight
                                            maximumLineCount: 1
                                        }

                                        Text {
                                            width: parent.width
                                            visible: libraryRow.hidden
                                            text: qsTr("Hidden from rail")
                                            color: Theme.textTertiary
                                            font.family: Theme.fontFamily
                                            font.pixelSize: Theme.captionSize
                                        }
                                    }

                                    Row {
                                        id: libraryControls

                                        anchors.right: parent.right
                                        anchors.verticalCenter: parent.verticalCenter
                                        spacing: Theme.space2

                                        SmallIconButton {
                                            objectName: "libraryUp-" + libraryRow.libraryId
                                            iconName: "chevron-up"
                                            enabled: libraryRow.index > 0
                                            onClicked: app.home.moveLibrary(libraryRow.libraryId, -1)
                                        }

                                        SmallIconButton {
                                            objectName: "libraryDown-" + libraryRow.libraryId
                                            iconName: "chevron-down"
                                            enabled: libraryRow.index
                                                < app.home.allLibraries.length - 1
                                            onClicked: app.home.moveLibrary(libraryRow.libraryId, 1)
                                        }

                                        LibraryToggle {
                                            objectName: "libraryToggle-" + libraryRow.libraryId
                                            checked: !libraryRow.hidden
                                            onClicked: app.home.setLibraryHidden(
                                                           libraryRow.libraryId,
                                                           !libraryRow.hidden)
                                        }
                                    }
                                }

                                Rectangle {
                                    width: parent.width
                                    height: iconPickerFlow.implicitHeight + Theme.space3 * 2
                                    radius: Theme.radiusMedium
                                    color: Theme.surfaceRaised
                                    border.width: Theme.hairlineWidth
                                    border.color: Theme.line
                                    visible: libraryRow.pickerOpen

                                    Flow {
                                        id: iconPickerFlow

                                        anchors.left: parent.left
                                        anchors.right: parent.right
                                        anchors.top: parent.top
                                        anchors.margins: Theme.space3
                                        spacing: Theme.space2

                                        Repeater {
                                            model: root.libraryIconOptions

                                            Rectangle {
                                                id: iconChoice

                                                required property int index
                                                required property string modelData

                                                readonly property bool selected:
                                                    libraryRow.currentIcon === modelData

                                                objectName: "libraryIcon-" + libraryRow.libraryId
                                                    + "-" + modelData
                                                width: Theme.space6 + Theme.space2
                                                height: Theme.space6 + Theme.space2
                                                radius: Theme.radiusMedium
                                                color: selected ? Theme.accentSurface
                                                    : iconChoiceMouse.containsMouse
                                                        ? Theme.surfaceHover : Theme.transparent
                                                border.width: iconChoice.activeFocus
                                                    ? Theme.focusRingWidth
                                                    : selected ? Theme.hairlineWidth : 0
                                                border.color: iconChoice.activeFocus
                                                    ? Theme.focusRing : Theme.accent
                                                activeFocusOnTab: true

                                                Keys.onReturnPressed: {
                                                    app.home.setLibraryIcon(libraryRow.libraryId,
                                                                            modelData)
                                                    root.openIconPickerLibraryId = ""
                                                    libraryIconButton.forceActiveFocus()
                                                }
                                                Keys.onEnterPressed: {
                                                    app.home.setLibraryIcon(libraryRow.libraryId,
                                                                            modelData)
                                                    root.openIconPickerLibraryId = ""
                                                    libraryIconButton.forceActiveFocus()
                                                }
                                                Keys.onSpacePressed: {
                                                    app.home.setLibraryIcon(libraryRow.libraryId,
                                                                            modelData)
                                                    root.openIconPickerLibraryId = ""
                                                    libraryIconButton.forceActiveFocus()
                                                }

                                                Icon {
                                                    anchors.centerIn: parent
                                                    name: iconChoice.modelData
                                                    filled: iconChoice.selected
                                                    size: Theme.iconSize
                                                    color: iconChoice.selected
                                                        ? Theme.accent : Theme.textPrimary
                                                }

                                                MouseArea {
                                                    id: iconChoiceMouse

                                                    anchors.fill: parent
                                                    hoverEnabled: true
                                                    cursorShape: Qt.PointingHandCursor
                                                    onClicked: {
                                                        iconChoice.forceActiveFocus()
                                                        app.home.setLibraryIcon(
                                                            libraryRow.libraryId, modelData)
                                                        root.openIconPickerLibraryId = ""
                                                    }
                                                }
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                }

                Text {
                    width: parent.width
                    text: qsTr("Reorder or hide libraries in the rail. Hidden libraries stay in your Jellyfin account.")
                    color: Theme.textTertiary
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.captionSize
                    wrapMode: Text.WordWrap
                    lineHeight: Theme.bodyLineHeight
                }
            }

            Text {
                width: parent.width
                visible: root.controller.errorMessage !== ""
                text: root.controller.errorMessage
                color: Theme.danger
                font.family: Theme.fontFamily
                font.pixelSize: Theme.labelSize
                wrapMode: Text.WordWrap
            }
        }
    }

    component SmallIconButton: Item {
        id: smallButton

        property string iconName: "chevron-up"

        signal clicked()

        width: Theme.space6
        height: Theme.space6
        opacity: smallButton.enabled ? 1.0 : Theme.disabledOpacity
        activeFocusOnTab: true

        Rectangle {
            anchors.fill: parent
            radius: Theme.radiusMedium
            color: smallMouse.containsMouse ? Theme.surfaceHover : Theme.transparent
            border.width: smallButton.activeFocus ? Theme.focusRingWidth : 0
            border.color: Theme.focus

            Icon {
                anchors.centerIn: parent
                name: smallButton.iconName
                size: Theme.iconSizeSmall
                color: smallButton.enabled ? Theme.textSecondary : Theme.textDisabled
            }
        }

        Keys.onReturnPressed: if (smallButton.enabled) smallButton.clicked()
        Keys.onEnterPressed: if (smallButton.enabled) smallButton.clicked()
        Keys.onSpacePressed: if (smallButton.enabled) smallButton.clicked()

        MouseArea {
            id: smallMouse

            anchors.fill: parent
            hoverEnabled: true
            enabled: smallButton.enabled
            cursorShape: Qt.PointingHandCursor
            onClicked: smallButton.clicked()
        }
    }

    component LibraryToggle: Rectangle {
        id: libraryToggle

        property bool checked: true

        signal clicked()

        width: Theme.space7 + Theme.space4
        height: Theme.space6
        radius: Theme.radiusPill
        color: checked ? Theme.accent : Theme.surfaceRaised
        border.width: activeFocus ? Theme.focusRingWidth : Theme.hairlineWidth
        border.color: activeFocus ? Theme.focusRing : Theme.line
        activeFocusOnTab: true

        Keys.onReturnPressed: libraryToggle.clicked()
        Keys.onEnterPressed: libraryToggle.clicked()
        Keys.onSpacePressed: libraryToggle.clicked()

        Rectangle {
            width: Theme.space5
            height: Theme.space5
            radius: Theme.radiusPill
            color: libraryToggle.checked ? Theme.accentText : Theme.textSecondary
            anchors.verticalCenter: parent.verticalCenter
            x: libraryToggle.checked
                ? libraryToggle.width - width - Theme.space1
                : Theme.space1

            Behavior on x {
                NumberAnimation {
                    duration: Theme.motionFast
                    easing.type: Theme.easeOut
                }
            }
        }

        MouseArea {
            anchors.fill: parent
            cursorShape: Qt.PointingHandCursor
            onClicked: libraryToggle.clicked()
        }
    }

    component OptionRow: Row {
        id: optionRow

        property string label: ""
        property string prefix: ""
        property string currentValue: ""
        property var options: []

        signal selected(string value)

        width: parent.width
        spacing: Theme.space4

        Text {
            width: Theme.space7 * 4
            text: optionRow.label
            color: Theme.textPrimary
            font.family: Theme.fontFamily
            font.pixelSize: Theme.labelSize
            font.weight: Theme.weightMedium
            anchors.verticalCenter: parent.verticalCenter
            wrapMode: Text.WordWrap
        }

        Flow {
            width: parent.width - Theme.space7 * 4 - Theme.space4
            spacing: Theme.space2

            Repeater {
                model: optionRow.options

                Rectangle {
                    id: optionPill

                    required property int index
                    required property var modelData

                    readonly property bool isSelected:
                        optionRow.currentValue === modelData.value

                    objectName: optionRow.prefix + modelData.value
                    activeFocusOnTab: true
                    width: optionLabel.implicitWidth + Theme.space4 * 2
                    height: Theme.space6
                    radius: Theme.radiusPill
                    color: isSelected ? Theme.accent : Theme.surfaceRaised
                    border.width: activeFocus ? Theme.focusRingWidth : Theme.hairlineWidth
                    border.color: activeFocus ? Theme.focusRing : Theme.line

                    Keys.onReturnPressed: optionRow.selected(modelData.value)
                    Keys.onEnterPressed: optionRow.selected(modelData.value)
                    Keys.onSpacePressed: optionRow.selected(modelData.value)

                    Text {
                        id: optionLabel

                        anchors.centerIn: parent
                        text: modelData.label
                        color: optionPill.isSelected ? Theme.accentText : Theme.textSecondary
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.captionSize
                        font.weight: optionPill.isSelected
                            ? Theme.weightSemiBold : Theme.weightRegular
                    }

                    MouseArea {
                        anchors.fill: parent
                        cursorShape: Qt.PointingHandCursor
                        onClicked: {
                            optionPill.forceActiveFocus()
                            optionRow.selected(modelData.value)
                        }
                    }
                }
            }
        }
    }

    component ToggleSettingRow: Row {
        id: toggleSettingRow

        property string label: ""
        property string toggleObjectName: ""
        property bool checked: false

        signal toggled()

        width: parent.width
        spacing: Theme.space4

        Text {
            width: parent.width - rowToggle.width - Theme.space4
            text: toggleSettingRow.label
            color: Theme.textPrimary
            font.family: Theme.fontFamily
            font.pixelSize: Theme.labelSize
            font.weight: Theme.weightMedium
            anchors.verticalCenter: parent.verticalCenter
            wrapMode: Text.WordWrap
        }

        LibraryToggle {
            id: rowToggle
            objectName: toggleSettingRow.toggleObjectName
            checked: toggleSettingRow.checked
            anchors.verticalCenter: parent.verticalCenter
            onClicked: toggleSettingRow.toggled()
        }
    }

    component SettingsRow: Item {
        id: rowItem

        property string label: ""
        property string value: ""

        width: parent.width
        height: Math.max(labelText.implicitHeight, valueText.implicitHeight) + Theme.space1

        Text {
            id: labelText

            anchors.left: parent.left
            anchors.verticalCenter: parent.verticalCenter
            width: Theme.space7 * 2
            text: rowItem.label
            color: Theme.textTertiary
            font.family: Theme.fontFamily
            font.pixelSize: Theme.labelSize
        }

        Text {
            id: valueText

            anchors.left: labelText.right
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            text: rowItem.value
            color: Theme.textPrimary
            font.family: Theme.fontFamily
            font.pixelSize: Theme.bodySize
            elide: Text.ElideRight
            maximumLineCount: 1
        }
    }

    Connections {
        target: root.controller

        function onPreferencesChanged() {
            if (!root.ready) {
                return
            }
            if (!audioField.hasActiveFocus) {
                audioField.text = root.controller.preferredAudioLanguage
            }
            if (!subtitleField.hasActiveFocus) {
                subtitleField.text = root.controller.preferredSubtitleLanguage
            }
        }
    }

    onVisibleChanged: {
        if (visible) {
            if (!ready) {
                audioField.text = controller.preferredAudioLanguage
                subtitleField.text = controller.preferredSubtitleLanguage
                ready = true
            }
            controller.refreshCacheSize()
        }
    }

    Component.onCompleted: {
        audioField.text = controller.preferredAudioLanguage
        subtitleField.text = controller.preferredSubtitleLanguage
        ready = true
    }
}
