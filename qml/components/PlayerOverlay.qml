import QtQuick
import QtQuick.Window
import Rilfin
import Rilfin.Player

FocusScope {
    id: root

    objectName: "playerOverlay"

    property var player: app.player
    property bool controlsVisible: true
    property bool scrubbing: false
    property bool helpVisible: false
    property bool statsVisible: false
    property bool remoteSearchActive: false
    readonly property bool audioMenuOpen: audioMenu.opened
    readonly property bool subtitleMenuOpen: subtitleMenu.opened
    readonly property bool remoteSubtitleMenuOpen: remoteSubtitleMenu.opened
    readonly property bool subtitleSyncMenuOpen: subtitleSyncMenu.opened
    readonly property bool qualityMenuOpen: qualityMenu.opened
    readonly property bool audioDeviceMenuOpen: audioDeviceMenu.opened
    readonly property bool sourceMenuOpen: sourceMenu.opened
    readonly property bool speedMenuOpen: speedMenu.opened
    readonly property bool aspectMenuOpen: aspectMenu.opened
    readonly property bool chapterMenuOpen: chapterMenu.opened
    readonly property bool menuOpen: audioMenuOpen || subtitleMenuOpen || remoteSubtitleMenuOpen
        || subtitleSyncMenuOpen || qualityMenuOpen || audioDeviceMenuOpen || sourceMenuOpen
        || speedMenuOpen || aspectMenuOpen || chapterMenuOpen || helpVisible || statsVisible

    visible: player.active
    enabled: visible
    focus: visible

    readonly property bool compact: width < Theme.navRailExpandAt
    readonly property bool mini: root.Window.window
        ? root.Window.window.miniPlayer === true : false
    readonly property real timeValue: player.position
    readonly property string positionLabel: RilfinTime.formatSeconds(player.position)
    readonly property string durationLabel: RilfinTime.formatSeconds(player.duration)
    readonly property string clockLabel: {
        if (player.timeDisplay === "remaining") {
            return qsTr("%1 left").arg(RilfinTime.formatSeconds(player.remainingSeconds))
        }
        if (player.timeDisplay === "total") {
            return root.durationLabel
        }
        return player.endTimeLabel
    }
    readonly property bool upNext: player.upNextVisible
    readonly property bool skipSegmentVisible: player.skipButtonVisible && !upNext

    function shortCodec(codec) {
        const value = (codec || "").trim().toLowerCase()
        if (value === "subrip" || value === "srt" || value === "mov_text"
            || value === "tx3g") {
            return "SRT"
        }
        if (value === "ass" || value === "ssa") {
            return "ASS"
        }
        if (value === "webvtt" || value === "vtt") {
            return "VTT"
        }
        if (value.indexOf("pgs") >= 0) {
            return "PGS"
        }
        return value !== "" ? value.toUpperCase() : ""
    }

    function languageIsUnknown(track) {
        const language = (track.languageName || track.language || "").trim().toLowerCase()
        return language === "" || language === "und" || language === "undefined"
            || language === "unknown" || language === "unk"
    }

    function trackLabel(track, subtitle) {
        if (!track) {
            return ""
        }
        const title = (track.title || "").trim()
        if (subtitle && languageIsUnknown(track)) {
            const codec = shortCodec(track.codec)
            let label = codec !== "" ? qsTr("Unknown") + " · " + codec : qsTr("Unknown")
            if (track.external) {
                label += " (" + qsTr("external") + ")"
            }
            return label
        }
        const language = (track.languageName || track.language || "").trim()
        if (language === "") {
            return title !== "" ? title : qsTr("Track")
        }
        if (title === "") {
            return language
        }
        const languageIndex = title.toLowerCase().indexOf(language.toLowerCase())
        if (languageIndex < 0) {
            return language + " · " + title
        }
        let rest = title.slice(0, languageIndex)
            + title.slice(languageIndex + language.length)
        rest = rest
            .replace(/\s*[-–—:;,]\s*[-–—:;,]\s*/g, " - ")
            .replace(/\s{2,}/g, " ")
            .replace(/^[\s\-–—:;,.\/|]+/, "")
            .replace(/[\s\-–—:;,.\/|]+$/, "")
            .trim()
        if (rest === "" || rest.toLowerCase() === language.toLowerCase()) {
            return language
        }
        return language + " · " + rest
    }

    function closeMenus() {
        audioMenu.close()
        subtitleMenu.close()
        remoteSubtitleMenu.close()
        subtitleSyncMenu.close()
        qualityMenu.close()
        audioDeviceMenu.close()
        sourceMenu.close()
        speedMenu.close()
        aspectMenu.close()
        chapterMenu.close()
    }

    function qualityIndex() {
        const options = root.player.qualityOptions || []
        for (let i = 0; i < options.length; ++i) {
            if (options[i].value === root.player.playbackQuality) {
                return i
            }
        }
        return 0
    }

    function openQualityMenu() {
        const options = root.player.qualityOptions || []
        if (options.length === 0) {
            return
        }
        closeMenus()
        const list = []
        for (let i = 0; i < options.length; ++i) {
            list.push({
                index: i,
                label: options[i].label,
                current: options[i].value === root.player.playbackQuality
            })
        }
        qualityMenu.openEntries(list, root.qualityIndex(), qsTr("Playback quality"))
    }

    function openAudioDeviceMenu() {
        const devices = root.player.audioDevices || []
        if (devices.length === 0) {
            return
        }
        closeMenus()
        const list = []
        let current = 0
        for (let i = 0; i < devices.length; ++i) {
            const selected = devices[i].name === root.player.audioDevice
            if (selected) {
                current = i
            }
            list.push({
                index: i,
                label: devices[i].description || devices[i].name,
                current: selected
            })
        }
        audioDeviceMenu.openEntries(list, current, qsTr("Audio output"))
    }

    function openSourceMenu() {
        const options = root.player.sourceOptions || []
        if (options.length < 2) {
            return
        }
        closeMenus()
        const list = []
        for (let i = 0; i < options.length; ++i) {
            list.push({
                index: options[i].index,
                label: options[i].label,
                current: options[i].current
            })
        }
        const current = root.player.sourceIndex
        sourceMenu.openEntries(list, current >= 0 ? current : 0, qsTr("Version"))
    }

    function speedIndex() {
        const options = root.player.playbackSpeedOptions || []
        for (let i = 0; i < options.length; ++i) {
            if (Math.abs(options[i].value - root.player.playbackSpeed) < 0.001) {
                return i
            }
        }
        return 0
    }

    function openSpeedMenu() {
        const options = root.player.playbackSpeedOptions || []
        if (options.length === 0) {
            return
        }
        closeMenus()
        const list = []
        for (let i = 0; i < options.length; ++i) {
            list.push({
                index: i,
                label: options[i].label,
                current: Math.abs(options[i].value - root.player.playbackSpeed) < 0.001
            })
        }
        speedMenu.openEntries(list, root.speedIndex(), qsTr("Playback speed"))
    }

    function openAspectMenu() {
        const options = root.player.aspectModes || []
        if (options.length === 0) {
            return
        }
        closeMenus()
        const list = []
        let current = 0
        for (let i = 0; i < options.length; ++i) {
            const selected = options[i].value === root.player.aspectMode
            if (selected) {
                current = i
            }
            list.push({
                index: i,
                label: options[i].label,
                current: selected
            })
        }
        aspectMenu.openEntries(list, current, qsTr("Aspect ratio"))
    }

    function chapterIndex() {
        const chapters = root.player.chapters || []
        const current = root.player.currentChapter
        return current >= 0 && current < chapters.length ? current : 0
    }

    function openChapterMenu() {
        const chapters = root.player.chapters || []
        if (chapters.length === 0) {
            return
        }
        closeMenus()
        const list = []
        for (let i = 0; i < chapters.length; ++i) {
            list.push({
                index: i,
                label: chapters[i].name,
                current: i === root.player.currentChapter
            })
        }
        chapterMenu.openEntries(list, root.chapterIndex(), qsTr("Chapters"))
    }

    function toggleHelp() {
        const opening = !helpVisible
        closeMenus()
        statsVisible = false
        helpVisible = opening
        if (opening) {
            showControls()
        } else {
            root.showControls()
        }
    }

    function toggleStats() {
        const opening = !statsVisible
        closeMenus()
        helpVisible = false
        statsVisible = opening
        if (opening) {
            showControls()
        } else {
            root.showControls()
        }
    }

    function openAudioMenu() {
        if (!root.player.audioTracks || root.player.audioTracks.length === 0) {
            return
        }
        closeMenus()
        audioMenu.openWith(root.player.audioTracks,
                           root.player.audioTrackIndex, false, qsTr("Audio"))
    }

    function openSubtitleMenu() {
        closeMenus()
        const tracks = root.player.subtitleTracks || []
        const list = [{ index: -1, label: qsTr("Off"),
                        current: root.player.subtitleTrackIndex < 0 }]
        let selected = 0
        for (let i = 0; i < tracks.length; ++i) {
            const current = i === root.player.subtitleTrackIndex
            if (current) {
                selected = list.length
            }
            list.push({
                index: i,
                label: root.trackLabel(tracks[i], true),
                current: current
            })
        }
        list.push({ index: -3, label: qsTr("Sync subtitles…"),
                    current: false })
        list.push({ index: -2, label: qsTr("Search online subtitles…"),
                    current: false })
        subtitleMenu.openEntries(list, selected, qsTr("Subtitles"))
    }

    function remoteSubtitleHeading() {
        return qsTr("%1 subtitles").arg(root.player.remoteSubtitleLanguageLabel
                                        || qsTr("English"))
    }

    function syncHeading() {
        const base = qsTr("Sync · offset %1 · speed %2")
            .arg(root.player.subtitleDelayLabel)
            .arg(root.player.subtitleSpeedLabel)
        if (root.player.subtitleTrackIndex < 0) {
            return base + qsTr(" · no soft subtitle selected")
        }
        return base
    }

    function openSubtitleSyncMenu(selectedIndex) {
        closeMenus()
        const list = [
            { index: 0, label: qsTr("Offset earlier 10 s"), current: false },
            { index: 1, label: qsTr("Offset earlier 1 s"), current: false },
            { index: 2, label: qsTr("Offset earlier 0.1 s"), current: false },
            { index: 3, label: qsTr("Reset offset"), current: false },
            { index: 4, label: qsTr("Offset later 0.1 s"), current: false },
            { index: 5, label: qsTr("Offset later 1 s"), current: false },
            { index: 6, label: qsTr("Offset later 10 s"), current: false },
            { index: 7, label: qsTr("Drift speed −1%"), current: false },
            { index: 8, label: qsTr("Reset drift speed"), current: false },
            { index: 9, label: qsTr("Drift speed +1%"), current: false }
        ]
        const current = selectedIndex >= 0 && selectedIndex < list.length
            ? selectedIndex : 3
        subtitleSyncMenu.openEntries(list, current, syncHeading())
    }

    function applySubtitleSyncAction(index) {
        const delay = root.player.subtitleDelay
        if (index === 0) {
            root.player.setSubtitleDelay(delay - 10)
        } else if (index === 1) {
            root.player.setSubtitleDelay(delay - 1)
        } else if (index === 2) {
            root.player.setSubtitleDelay(delay - 0.1)
        } else if (index === 3) {
            root.player.resetSubtitleDelay()
        } else if (index === 4) {
            root.player.setSubtitleDelay(delay + 0.1)
        } else if (index === 5) {
            root.player.setSubtitleDelay(delay + 1)
        } else if (index === 6) {
            root.player.setSubtitleDelay(delay + 10)
        } else if (index === 7) {
            root.player.adjustSubtitleSpeed(-0.01)
        } else if (index === 8) {
            root.player.resetSubtitleSpeed()
        } else if (index === 9) {
            root.player.adjustSubtitleSpeed(0.01)
        }
        subtitleSyncMenu.openEntries(subtitleSyncMenu.entries, index, syncHeading())
    }

    function searchRemoteSubtitles() {
        closeMenus()
        remoteSearchActive = true
        remoteSubtitleMenu.openEntries(
            [{ index: -1, label: qsTr("Searching…"), current: false }],
            0, remoteSubtitleHeading())
        root.player.searchRemoteSubtitles("")
    }

    function showControls() {
        controlsVisible = true
        if (hideTimer) {
            hideTimer.restart()
        }
    }

    function toggleFullscreen() {
        const win = root.Window.window
        if (!win) {
            return
        }
        win.visibility = win.visibility === Window.FullScreen
            ? Window.Windowed
            : Window.FullScreen
    }

    function toggleMiniPlayer() {
        const win = root.Window.window
        if (win && typeof win.toggleMiniPlayer === "function") {
            win.toggleMiniPlayer()
        }
    }

    function closePlayer() {
        Qt.callLater(function() {
            if (root.upNext) {
                player.cancelUpNext()
            } else {
                player.stop()
            }
        })
    }

    Keys.onPressed: (event) => {
        root.showControls()
        const helpKey = event.key === Qt.Key_Question || event.text === "?"
        if (root.helpVisible && (event.key === Qt.Key_Escape || helpKey)) {
            root.helpVisible = false
            event.accepted = true
        } else if (root.statsVisible && (event.key === Qt.Key_Escape || event.key === Qt.Key_I)) {
            root.statsVisible = false
            event.accepted = true
        } else if (root.helpVisible || root.statsVisible) {
            event.accepted = true
        } else if (helpKey) {
            root.toggleHelp()
            event.accepted = true
        } else if (event.key === Qt.Key_I) {
            root.toggleStats()
            event.accepted = true
        } else if ((event.key === Qt.Key_Return || event.key === Qt.Key_Enter)
                   && root.skipSegmentVisible) {
            player.skipSegment()
            event.accepted = true
        } else if (event.key === Qt.Key_Space) {
            player.togglePause()
            event.accepted = true
        } else if (event.key === Qt.Key_Left) {
            player.seekBy(-Theme.playerSeekStep)
            event.accepted = true
        } else if (event.key === Qt.Key_Right) {
            player.seekBy(Theme.playerSeekStep)
            event.accepted = true
        } else if (event.key === Qt.Key_Up) {
            player.setVolume(player.volume + Theme.playerVolumeStep)
            event.accepted = true
        } else if (event.key === Qt.Key_Down) {
            player.setVolume(player.volume - Theme.playerVolumeStep)
            event.accepted = true
        } else if (event.key === Qt.Key_F) {
            root.toggleFullscreen()
            event.accepted = true
        } else if (event.key === Qt.Key_P) {
            root.toggleMiniPlayer()
            event.accepted = true
        } else if (event.key === Qt.Key_PageUp) {
            player.playPrevious()
            event.accepted = true
        } else if (event.key === Qt.Key_PageDown) {
            player.playNext()
            event.accepted = true
        } else if (event.key === Qt.Key_S) {
            player.cycleSubtitles()
            event.accepted = true
        } else if (event.key === Qt.Key_A) {
            player.cycleAudio()
            event.accepted = true
        } else if (event.key === Qt.Key_Z
                   && (event.modifiers & Qt.ShiftModifier)) {
            player.resetSubtitleDelay()
            event.accepted = true
        } else if (event.key === Qt.Key_Z) {
            player.adjustSubtitleDelay(-Theme.playerSubtitleDelayStep)
            event.accepted = true
        } else if (event.key === Qt.Key_X) {
            player.adjustSubtitleDelay(Theme.playerSubtitleDelayStep)
            event.accepted = true
        } else if (event.key === Qt.Key_Comma) {
            player.previousChapter()
            event.accepted = true
        } else if (event.key === Qt.Key_Period) {
            player.nextChapter()
            event.accepted = true
        } else if (event.key === Qt.Key_C) {
            root.chapterMenuOpen ? chapterMenu.close() : root.openChapterMenu()
            event.accepted = true
        } else if (event.key === Qt.Key_BracketLeft) {
            player.adjustPlaybackSpeed(-1)
            event.accepted = true
        } else if (event.key === Qt.Key_BracketRight) {
            player.adjustPlaybackSpeed(1)
            event.accepted = true
        } else if (event.key === Qt.Key_V) {
            player.cycleAspectMode()
            event.accepted = true
        } else if (event.key === Qt.Key_Plus || event.key === Qt.Key_Equal) {
            player.adjustVideoZoom(0.05)
            event.accepted = true
        } else if (event.key === Qt.Key_Minus) {
            player.adjustVideoZoom(-0.05)
            event.accepted = true
        } else if (event.key === Qt.Key_0) {
            player.setVideoZoom(0)
            event.accepted = true
        } else if (event.key === Qt.Key_N) {
            player.playNext()
            event.accepted = true
        } else if (event.key === Qt.Key_Escape || event.key === Qt.Key_Backspace) {
            root.closePlayer()
            event.accepted = true
        }
    }

    onVisibleChanged: {
        if (visible) {
            helpVisible = false
            statsVisible = false
            controlsVisible = true
            hideTimer.restart()
            forceActiveFocus()
        } else {
            helpVisible = false
            statsVisible = false
            hideTimer.stop()
        }
    }

    Rectangle {
        anchors.fill: parent
        color: Theme.scrim
    }

    MpvItem {
        id: video

        anchors.fill: parent
        objectName: "mpvVideo"

        Component.onCompleted: root.player.attachVideo(video)
    }

    MouseArea {
        id: interactionLayer

        anchors.fill: parent
        hoverEnabled: true
        cursorShape: root.controlsVisible ? Qt.ArrowCursor : Qt.BlankCursor
        acceptedButtons: Qt.LeftButton | Qt.RightButton

        onPositionChanged: root.showControls()
        onEntered: root.showControls()
        onClicked: {
            root.showControls()
            if (mouse.button === Qt.LeftButton) {
                root.player.togglePause()
            }
        }
        onDoubleClicked: root.toggleFullscreen()
    }

    Rectangle {
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        height: Math.round(parent.height * Theme.playerGradientHeightRatio)
        gradient: Gradient {
            GradientStop { position: 0.0; color: Theme.playerGradientStrong }
            GradientStop { position: 1.0; color: Theme.scrimTransparent }
        }
        opacity: root.controlsVisible && !root.mini ? 1.0 : 0.0

        Behavior on opacity {
            NumberAnimation {
                duration: Theme.motionNormal
                easing.type: Theme.easeOut
            }
        }
    }

    Rectangle {
        anchors.bottom: parent.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        height: Math.round(parent.height * Theme.playerGradientHeightRatio)
        gradient: Gradient {
            GradientStop { position: 0.0; color: Theme.scrimTransparent }
            GradientStop { position: 1.0; color: Theme.playerGradientStrong }
        }
        opacity: root.controlsVisible ? 1.0 : 0.0

        Behavior on opacity {
            NumberAnimation {
                duration: Theme.motionNormal
                easing.type: Theme.easeOut
            }
        }
    }

    Item {
        id: topBar

        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.margins: Theme.playerOverlayMargin
        height: Theme.controlHeight
        opacity: root.controlsVisible && !root.mini ? 1.0 : 0.0
        visible: !root.mini

        Behavior on opacity {
            NumberAnimation {
                duration: Theme.motionNormal
                easing.type: Theme.easeOut
            }
        }

        Row {
            anchors.left: parent.left
            anchors.verticalCenter: parent.verticalCenter
            spacing: Theme.space4

            PlayerIconButton {
                objectName: "backButton"
                iconName: "arrow-left"
                accessibleName: qsTr("Back")
                onClicked: root.closePlayer()
            }

            Column {
                anchors.verticalCenter: parent.verticalCenter
                spacing: Theme.space1

                Text {
                    width: Math.min(root.width - Theme.space7 * 8, Theme.heroContentMaxWidth)
                    text: root.player.title
                    color: Theme.textPrimary
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.subheadingSize
                    font.weight: Theme.weightSemiBold
                    elide: Text.ElideRight
                    maximumLineCount: 1
                }

                Text {
                    width: Math.min(root.width - Theme.space7 * 8, Theme.heroContentMaxWidth)
                    text: root.player.subtitle
                    color: Theme.textSecondary
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.captionSize
                    elide: Text.ElideRight
                    maximumLineCount: 1
                }
            }
        }

        Rectangle {
            objectName: "subtitleDelayPill"

            readonly property bool offsetShown: Math.abs(root.player.subtitleDelay) > 0.001
            readonly property bool speedShown: Math.abs(root.player.subtitleSpeed - 1.0) > 0.0005
            readonly property bool shown: offsetShown || speedShown

            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            width: subtitleDelayText.implicitWidth + Theme.space4 * 2
            height: Theme.space6
            radius: Theme.radiusPill
            color: Theme.surfaceRaised
            border.width: Theme.hairlineWidth
            border.color: Theme.line
            visible: shown

            Text {
                id: subtitleDelayText

                anchors.centerIn: parent
                text: {
                    const parts = []
                    if (parent.offsetShown) {
                        parts.push(qsTr("Subtitles %1").arg(root.player.subtitleDelayLabel))
                    }
                    if (parent.speedShown) {
                        parts.push(qsTr("speed %1").arg(root.player.subtitleSpeedLabel))
                    }
                    return parts.join(" · ")
                }
                color: Theme.textPrimary
                font.family: Theme.fontFamily
                font.pixelSize: Theme.captionSize
            }
        }

    }

    Item {
        id: bottomBar

        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.margins: Theme.playerOverlayMargin
        height: Theme.playerControlsHeight
        opacity: root.controlsVisible ? 1.0 : 0.0

        Behavior on opacity {
            NumberAnimation {
                duration: Theme.motionNormal
                easing.type: Theme.easeOut
            }
        }

        Column {
            anchors.fill: parent
            spacing: Theme.space2

            Row {
                width: parent.width
                spacing: Theme.space3

                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    width: Theme.playerTimeWidth
                    text: root.positionLabel
                    color: Theme.textPrimary
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.captionSize
                    font.weight: Theme.weightMedium
                    horizontalAlignment: Text.AlignRight
                }

                SeekBar {
                    id: progressBar
                    objectName: "seekBar"

                    anchors.verticalCenter: parent.verticalCenter
                    width: parent.width - Theme.playerTimeWidth
                        - Theme.playerTimeWidthWide - Theme.space3 * 2
                    value: root.timeValue
                    maximum: Math.max(0, root.player.duration)
                    markers: root.player.chapters.map(function(chapter) {
                        return root.player.duration > 0
                            ? chapter.startSeconds / root.player.duration : 0
                    })
                    bufferedRanges: root.player.bufferedRanges.map(function(range) {
                        const duration = Math.max(1, root.player.duration)
                        return {
                            start: range.start / duration,
                            end: range.end / duration
                        }
                    })
                    interactive: root.player.duration > 0 && root.player.errorMessage === ""
                    onSeekRequested: (value) => root.player.seekTo(value)
                }

                Text {
                    objectName: "playerDurationLabel"
                    anchors.verticalCenter: parent.verticalCenter
                    width: Theme.playerTimeWidthWide
                    text: root.durationLabel
                    color: Theme.textPrimary
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.captionSize
                    font.weight: Theme.weightMedium
                    horizontalAlignment: Text.AlignLeft
                    elide: Text.ElideRight
                }
            }

            Row {
                width: parent.width
                spacing: Theme.space4

                PlayerIconButton {
                    objectName: "previousEpisodeButton"
                    iconName: "skip-back"
                    accessibleName: qsTr("Previous episode")
                    visible: root.player.hasPreviousEpisode
                    onClicked: root.player.playPrevious()
                }

                Item {
                    objectName: "playerPlayButton"

                    width: Theme.playerButtonSize
                    height: Theme.playerButtonSize

                    Rectangle {
                        anchors.fill: parent
                        radius: Theme.radiusPill
                        color: playPointer.containsMouse ? Theme.surfaceHover : Theme.transparent

                        Icon {
                            anchors.centerIn: parent
                            name: root.player.paused ? "play" : "pause"
                            size: Theme.playerIconSize
                            color: Theme.textPrimary
                        }
                    }

                    MouseArea {
                        id: playPointer

                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: root.player.togglePause()
                    }
                }

                PlayerIconButton {
                    objectName: "nextEpisodeButton"
                    iconName: "skip-forward"
                    accessibleName: qsTr("Next episode")
                    visible: root.player.hasNextEpisode
                    onClicked: root.player.playNext()
                }

                Item {
                    width: Theme.playerButtonSize
                    height: Theme.playerButtonSize
                    visible: !root.mini

                    Rectangle {
                        anchors.fill: parent
                        radius: Theme.radiusPill
                        color: backPointer.containsMouse ? Theme.surfaceHover : Theme.transparent

                        Icon {
                            anchors.centerIn: parent
                            name: "rotate-ccw"
                            size: Theme.playerIconSize
                            color: Theme.textSecondary
                        }
                    }

                    MouseArea {
                        id: backPointer

                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: root.player.seekBy(-Theme.playerSeekStep)
                    }
                }

                Item {
                    width: Theme.playerButtonSize
                    height: Theme.playerButtonSize
                    visible: !root.mini

                    Rectangle {
                        anchors.fill: parent
                        radius: Theme.radiusPill
                        color: forwardPointer.containsMouse ? Theme.surfaceHover : Theme.transparent

                        Icon {
                            anchors.centerIn: parent
                            name: "rotate-cw"
                            size: Theme.playerIconSize
                            color: Theme.textSecondary
                        }
                    }

                    MouseArea {
                        id: forwardPointer

                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: root.player.seekBy(Theme.playerSeekStep)
                    }
                }

                Item {
                    width: Theme.playerButtonSize
                    height: Theme.playerButtonSize
                    visible: !root.mini

                    Rectangle {
                        anchors.fill: parent
                        radius: Theme.radiusPill
                        color: volumeIconPointer.containsMouse ? Theme.surfaceHover : Theme.transparent

                        Icon {
                            anchors.centerIn: parent
                            name: root.player.muted || root.player.volume === 0 ? "volume-x" : "volume-2"
                            size: Theme.playerIconSize
                            color: Theme.textSecondary
                        }
                    }

                    MouseArea {
                        id: volumeIconPointer

                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: root.player.toggleMute()
                    }
                }

                SeekBar {
                    anchors.verticalCenter: parent.verticalCenter
                    width: Theme.space7 * 2
                    visible: !root.mini
                    value: root.player.volume
                    maximum: 100
                    barHeight: Theme.playerProgressHeight
                    showHandle: true
                    onSeekRequested: (value) => root.player.setVolume(Math.round(value))
                }

                Item {
                    width: Theme.space3
                    height: 1
                    visible: !root.mini
                }

                PlayerTrackButton {
                    id: audioButton
                    visible: !root.mini
                    compact: root.compact
                    objectName: "audioButton"
                    iconName: "languages"
                    label: audioLabel
                    onClicked: root.audioMenuOpen ? audioMenu.close() : root.openAudioMenu()

                    readonly property string audioLabel: {
                        if (!root.player.audioTracks || root.player.audioTracks.length === 0) {
                            return qsTr("Audio")
                        }
                        const index = root.player.audioTrackIndex
                        if (index < 0 || index >= root.player.audioTracks.length) {
                            return qsTr("Audio")
                        }
                        return root.trackLabel(root.player.audioTracks[index], false)
                    }
                }

                PlayerTrackButton {
                    id: audioDeviceButton
                    objectName: "audioDeviceButton"
                    visible: !root.mini && !root.compact
                        && (root.player.audioDevices || []).length > 1
                    compact: root.compact
                    iconName: "speaker-high"
                    label: root.player.audioDeviceLabel
                    onClicked: root.audioDeviceMenuOpen
                        ? audioDeviceMenu.close() : root.openAudioDeviceMenu()
                }

                PlayerTrackButton {
                    id: subtitleButton
                    objectName: "subtitleButton"
                    visible: !root.mini
                    compact: root.compact
                    iconName: "subtitles"
                    label: subtitleLabel
                    onClicked: root.subtitleMenuOpen ? subtitleMenu.close() : root.openSubtitleMenu()

                    readonly property string subtitleLabel: {
                        if (!root.player.subtitleTracks || root.player.subtitleTracks.length === 0) {
                            return qsTr("Subtitles off")
                        }
                        const index = root.player.subtitleTrackIndex
                        if (index < 0 || index >= root.player.subtitleTracks.length) {
                            return qsTr("Subtitles off")
                        }
                        return root.trackLabel(root.player.subtitleTracks[index], true)
                    }
                }

                PlayerTrackButton {
                    id: qualityButton
                    objectName: "qualityButton"
                    visible: !root.mini
                    compact: root.compact
                    iconName: "monitor-play"
                    label: root.player.qualityLabel
                    onClicked: root.qualityMenuOpen ? qualityMenu.close() : root.openQualityMenu()
                }

                PlayerTrackButton {
                    id: sourceButton
                    objectName: "sourceButton"
                    visible: !root.mini && root.player.hasMultipleSources
                    compact: root.compact
                    iconName: "film-strip"
                    label: root.player.sourceLabel
                    onClicked: root.sourceMenuOpen ? sourceMenu.close() : root.openSourceMenu()
                }

                PlayerTrackButton {
                    id: speedButton
                    objectName: "speedButton"
                    visible: !root.mini
                    compact: root.compact
                    iconName: "clock"
                    label: root.player.playbackSpeedLabel
                    onClicked: root.speedMenuOpen ? speedMenu.close() : root.openSpeedMenu()
                }

                PlayerTrackButton {
                    id: aspectButton
                    objectName: "aspectButton"
                    visible: !root.mini
                    compact: root.compact
                    iconName: "corners-out"
                    label: root.player.aspectLabel
                    onClicked: root.aspectMenuOpen ? aspectMenu.close() : root.openAspectMenu()
                }

                PlayerIconButton {
                    id: chaptersButton
                    objectName: "chaptersButton"
                    iconName: "list"
                    accessibleName: qsTr("Chapters")
                    visible: !root.mini && root.player.chapters.length > 0
                    onClicked: root.chapterMenuOpen ? chapterMenu.close() : root.openChapterMenu()
                }

                PlayerIconButton {
                    objectName: "repeatButton"
                    iconName: root.player.repeatMode === "one" ? "repeat-once" : "repeat"
                    iconColor: root.player.repeatMode === "off"
                        ? Theme.textSecondary : Theme.accent
                    accessibleName: root.player.repeatModeLabel
                    visible: !root.mini && !root.compact && root.player.queueActive
                    onClicked: root.player.cycleRepeatMode()
                }

                PlayerIconButton {
                    objectName: "shuffleButton"
                    iconName: "shuffle"
                    iconColor: root.player.shuffleEnabled
                        ? Theme.accent : Theme.textSecondary
                    accessibleName: qsTr("Shuffle")
                    visible: !root.mini && !root.compact && root.player.queueActive
                    onClicked: root.player.toggleShuffle()
                }

                PlayerIconButton {
                    objectName: "miniButton"
                    iconName: root.mini ? "corners-out" : "corners-in"
                    accessibleName: qsTr("Mini player")
                    onClicked: root.toggleMiniPlayer()
                }

                PlayerIconButton {
                    objectName: "helpButton"
                    iconName: "help-circle"
                    accessibleName: qsTr("Keyboard shortcuts")
                    visible: !root.mini
                    onClicked: root.toggleHelp()
                }

                Text {
                    objectName: "playerTimeLabel"
                    anchors.verticalCenter: parent.verticalCenter
                    width: Theme.playerTimeWidthWide
                    text: root.clockLabel
                    color: Theme.textSecondary
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.captionSize
                    verticalAlignment: Text.AlignVCenter
                    horizontalAlignment: Text.AlignLeft
                    elide: Text.ElideRight
                    visible: !root.mini && !root.compact

                    MouseArea {
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: root.player.cycleTimeDisplay()
                    }
                }
            }
        }
    }

    component PlayerIconButton: Item {
        id: iconButton

        property string iconName: "play"
        property string accessibleName: ""
        property color iconColor: Theme.textPrimary
        signal clicked()

        width: Theme.playerButtonSize
        height: Theme.playerButtonSize
        Accessible.role: Accessible.Button
        Accessible.name: iconButton.accessibleName

        Rectangle {
            anchors.fill: parent
            radius: Theme.radiusPill
            color: iconPointer.containsMouse ? Theme.surfaceHover : Theme.transparent
            border.width: iconButton.activeFocus ? Theme.focusRingWidth : 0
            border.color: Theme.focus
        }

        Icon {
            anchors.centerIn: parent
            name: iconButton.iconName
            size: Theme.playerIconSize
            color: iconButton.iconColor
        }

        MouseArea {
            id: iconPointer

            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: {
                iconButton.forceActiveFocus()
                iconButton.clicked()
            }
        }
    }

    component PlayerTrackButton: Item {
        id: trackButton

        property string iconName: "languages"
        property string label: ""
        property bool compact: false
        signal clicked()

        height: Theme.playerButtonSize
        width: trackButton.compact ? Theme.playerButtonSize
                                  : labelText.implicitWidth + Theme.space6

        Rectangle {
            anchors.fill: parent
            radius: Theme.radiusPill
            color: trackPointer.containsMouse ? Theme.surfaceHover : Theme.transparent
        }

        Row {
            anchors.centerIn: parent
            spacing: Theme.space2

            Icon {
                anchors.verticalCenter: parent.verticalCenter
                name: trackButton.iconName
                size: Theme.iconSizeSmall
                color: Theme.textSecondary
            }

            Text {
                id: labelText

                anchors.verticalCenter: parent.verticalCenter
                width: Math.min(implicitWidth, Theme.space7 * 3)
                text: trackButton.label
                visible: !trackButton.compact
                color: Theme.textSecondary
                font.family: Theme.fontFamily
                font.pixelSize: Theme.captionSize
                elide: Text.ElideRight
                maximumLineCount: 1
            }
        }

        MouseArea {
            id: trackPointer

            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: trackButton.clicked()
        }
    }

    TrackMenu {
        id: audioMenu
        objectName: "audioMenu"
        menuName: "audio"
        anchorItem: audioButton
        onChosen: (index) => {
            root.player.selectAudio(index)
            close()
        }
    }

    TrackMenu {
        id: subtitleMenu
        objectName: "subtitleMenu"
        menuName: "subtitle"
        anchorItem: subtitleButton
        onChosen: (index) => {
            close()
            if (index === -2) {
                root.searchRemoteSubtitles()
            } else if (index === -3) {
                root.openSubtitleSyncMenu(3)
            } else {
                root.player.selectSubtitle(index)
            }
        }
    }

    TrackMenu {
        id: subtitleSyncMenu
        objectName: "subtitleSyncMenu"
        menuName: "subtitleSync"
        anchorItem: subtitleButton
        closeOnChoose: false
        onChosen: (index) => {
            root.applySubtitleSyncAction(index)
        }
    }

    TrackMenu {
        id: remoteSubtitleMenu
        objectName: "remoteSubtitleMenu"
        menuName: "remoteSubtitle"
        anchorItem: subtitleButton
        onOpenedChanged: {
            if (!opened) {
                root.remoteSearchActive = false
            }
        }
        onChosen: (index) => {
            if (index === -2) {
                root.searchRemoteSubtitles()
                return
            }
            const results = root.player.remoteSubtitles || []
            if (index >= 0 && index < results.length) {
                root.player.downloadRemoteSubtitle(results[index].id)
            }
            close()
        }
    }

    TrackMenu {
        id: audioDeviceMenu
        objectName: "audioDeviceMenu"
        menuName: "audioDevice"
        anchorItem: audioDeviceButton
        onChosen: (index) => {
            const devices = root.player.audioDevices || []
            if (index >= 0 && index < devices.length) {
                root.player.setAudioDevice(devices[index].name)
            }
            close()
        }
    }

    TrackMenu {
        id: qualityMenu
        objectName: "qualityMenu"
        menuName: "quality"
        anchorItem: qualityButton
        onChosen: (index) => {
            const options = root.player.qualityOptions || []
            if (index >= 0 && index < options.length) {
                root.player.setPlaybackQuality(options[index].value)
            }
            close()
        }
    }

    TrackMenu {
        id: sourceMenu
        objectName: "sourceMenu"
        menuName: "source"
        anchorItem: sourceButton
        onChosen: (index) => {
            root.player.selectSource(index)
            close()
        }
    }

    TrackMenu {
        id: speedMenu
        objectName: "speedMenu"
        menuName: "speed"
        anchorItem: speedButton
        onChosen: (index) => {
            const options = root.player.playbackSpeedOptions || []
            if (index >= 0 && index < options.length) {
                root.player.setPlaybackSpeed(options[index].value)
            }
            close()
        }
    }

    TrackMenu {
        id: aspectMenu
        objectName: "aspectMenu"
        menuName: "aspect"
        anchorItem: aspectButton
        onChosen: (index) => {
            const options = root.player.aspectModes || []
            if (index >= 0 && index < options.length) {
                root.player.setAspectMode(options[index].value)
            }
            close()
        }
    }

    TrackMenu {
        id: chapterMenu
        objectName: "chapterMenu"
        menuName: "chapter"
        anchorItem: chaptersButton
        onChosen: (index) => {
            root.player.seekToChapter(index)
            close()
        }
    }

    Rectangle {
        id: helpCard

        anchors.centerIn: parent
        width: Math.min(root.width - Theme.playerOverlayMargin * 2, Theme.playerHelpWidth)
        height: helpContent.implicitHeight + Theme.space5 * 2
        radius: Theme.radiusLarge
        color: Theme.surfaceRaised
        border.width: Theme.hairlineWidth
        border.color: Theme.line
        visible: root.helpVisible
        opacity: root.helpVisible ? 1.0 : 0.0
        z: 30

        Behavior on opacity {
            NumberAnimation {
                duration: Theme.motionFast
                easing.type: Theme.easeOut
            }
        }

        Column {
            id: helpContent

            anchors.fill: parent
            anchors.margins: Theme.space5
            spacing: Theme.space3

            Text {
                width: parent.width
                text: qsTr("Keyboard shortcuts")
                color: Theme.textPrimary
                font.family: Theme.fontFamily
                font.pixelSize: Theme.subheadingSize
                font.weight: Theme.weightSemiBold
            }

            Column {
                width: parent.width
                spacing: Theme.space2

                Repeater {
                    model: [
                        { key: "Space", action: qsTr("Play / pause") },
                        { key: "← / →", action: qsTr("Seek back / forward 5 s") },
                        { key: "↑ / ↓", action: qsTr("Volume up / down") },
                        { key: "F", action: qsTr("Toggle fullscreen") },
                        { key: "P", action: qsTr("Toggle mini player") },
                        { key: "PageUp / PageDown", action: qsTr("Previous / next episode") },
                        { key: "S", action: qsTr("Cycle subtitles") },
                        { key: "A", action: qsTr("Cycle audio") },
                        { key: "[ / ]", action: qsTr("Playback speed down / up") },
                        { key: "V", action: qsTr("Cycle aspect ratio") },
                        { key: "+ / -", action: qsTr("Zoom in / out") },
                        { key: "0", action: qsTr("Reset zoom") },
                        { key: "Z / X", action: qsTr("Subtitles earlier / later 0.1 s") },
                        { key: "Shift+Z", action: qsTr("Reset subtitle offset") },
                        { key: ", / .", action: qsTr("Previous / next chapter") },
                        { key: "C", action: qsTr("Chapter list") },
                        { key: "N", action: qsTr("Next episode") },
                        { key: "Return", action: qsTr("Skip intro / credits") },
                        { key: "I", action: qsTr("Playback stats") },
                        { key: "?", action: qsTr("Show or close this help") },
                        { key: "Esc", action: qsTr("Close menu, overlay or player") }
                    ]

                    delegate: Row {
                        width: helpContent.width
                        spacing: Theme.space4

                        Text {
                            width: Theme.space7 * 2 + Theme.space4
                            text: modelData.key
                            color: Theme.textPrimary
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.captionSize
                            font.weight: Theme.weightSemiBold
                        }

                        Text {
                            width: parent.width - Theme.space7 * 2 - Theme.space4 - Theme.space4
                            text: modelData.action
                            color: Theme.textSecondary
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.captionSize
                            wrapMode: Text.WordWrap
                        }
                    }
                }
            }
        }

        MouseArea {
            anchors.fill: parent
            hoverEnabled: true
        }
    }

    Rectangle {
        id: statsCard

        readonly property var rows: {
            const resolution = root.player.videoWidth > 0 && root.player.videoHeight > 0
                ? root.player.videoWidth + " × " + root.player.videoHeight
                : ""
            const video = [root.player.videoCodec, resolution]
                .filter(function(value) { return value !== "" }).join(" · ")
            const sourceLabels = {
                "DirectPlay": qsTr("Direct play"),
                "DirectStream": qsTr("Direct stream"),
                "Transcode": qsTr("Transcode")
            }
            const source = root.player.badge === "LOCAL"
                ? qsTr("Local")
                : (sourceLabels[root.player.playMethod] || qsTr("Stream"))
            const rows = [
                { label: qsTr("Source"), value: source },
                { label: qsTr("Quality"), value: root.player.qualityLabel },
                { label: qsTr("Speed"), value: root.player.playbackSpeedLabel },
                { label: qsTr("Aspect"), value: root.player.aspectLabel
                    + (Math.abs(root.player.videoZoom) > 0.001
                       ? " · zoom " + root.player.videoZoom.toFixed(2) : "") },
                { label: qsTr("Audio output"), value: root.player.audioOutputMode },
                { label: qsTr("Subtitles"), value: root.player.subtitleStyleLabel
                    + (Math.abs(root.player.subtitleDelay) > 0.001
                       ? " · delay " + root.player.subtitleDelay.toFixed(1) + " s" : "") },
                { label: qsTr("Chapter"), value: root.player.currentChapterName !== ""
                    ? root.player.currentChapterName : qsTr("None") },
                { label: qsTr("HDR"), value: root.player.hdrActive
                    ? root.player.videoRangeLabel + " · "
                      + root.player.hdrToneMappingLabel
                    : (root.player.videoRangeLabel !== ""
                       ? root.player.videoRangeLabel : qsTr("SDR")) },
                { label: qsTr("Hardware decode"),
                  value: root.player.hwdec !== "" ? root.player.hwdec : qsTr("None") },
                { label: qsTr("Video"),
                  value: video !== "" ? video : qsTr("Unknown") },
                { label: qsTr("Audio codec"),
                  value: root.player.audioCodec !== "" ? root.player.audioCodec : qsTr("Unknown") }
            ]
            if (root.player.droppedFrames >= 0) {
                rows.push({ label: qsTr("Dropped frames"),
                            value: String(root.player.droppedFrames) })
            }
            return rows
        }

        anchors.centerIn: parent
        width: Math.min(root.width - Theme.playerOverlayMargin * 2, Theme.playerStatsWidth)
        height: statsContent.implicitHeight + Theme.space5 * 2
        radius: Theme.radiusLarge
        color: Theme.surfaceRaised
        border.width: Theme.hairlineWidth
        border.color: Theme.line
        visible: root.statsVisible
        opacity: root.statsVisible ? 1.0 : 0.0
        z: 30

        Behavior on opacity {
            NumberAnimation {
                duration: Theme.motionFast
                easing.type: Theme.easeOut
            }
        }

        Column {
            id: statsContent

            anchors.fill: parent
            anchors.margins: Theme.space5
            spacing: Theme.space3

            Text {
                width: parent.width
                text: qsTr("Playback stats")
                color: Theme.textPrimary
                font.family: Theme.fontFamily
                font.pixelSize: Theme.subheadingSize
                font.weight: Theme.weightSemiBold
            }

            Column {
                width: parent.width
                spacing: Theme.space2

                Repeater {
                    model: statsCard.rows

                    delegate: Row {
                        width: statsContent.width
                        spacing: Theme.space4

                        Text {
                            width: Theme.space7 * 3
                            text: modelData.label
                            color: Theme.textTertiary
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.captionSize
                        }

                        Text {
                            width: parent.width - Theme.space7 * 3 - Theme.space4
                            text: modelData.value
                            color: Theme.textPrimary
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.captionSize
                            wrapMode: Text.WordWrap
                        }
                    }
                }
            }
        }

        MouseArea {
            anchors.fill: parent
            hoverEnabled: true
        }
    }

    Item {
        id: statusArea

        anchors.centerIn: parent
        width: Math.min(root.width - Theme.space7 * 2, Theme.formMaxWidth)
        visible: root.player.loading || root.player.errorMessage !== ""
        height: statusColumn.implicitHeight

        Column {
            id: statusColumn

            anchors.fill: parent
            spacing: Theme.space4

            Text {
                width: parent.width
                text: root.player.errorMessage !== ""
                    ? root.player.errorMessage
                    : qsTr("Preparing playback…")
                color: root.player.errorMessage !== ""
                    ? Theme.danger
                    : Theme.textSecondary
                font.family: Theme.fontFamily
                font.pixelSize: Theme.headingSize
                font.weight: Theme.weightSemiBold
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.WordWrap
            }

            Text {
                width: parent.width
                visible: root.player.errorMessage === ""
                text: root.player.badge === "LOCAL"
                    ? qsTr("Opening the local file")
                    : qsTr("Contacting the Jellyfin server")
                color: Theme.textTertiary
                font.family: Theme.fontFamily
                font.pixelSize: Theme.bodySize
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.WordWrap
            }

            RilfinButton {
                anchors.horizontalCenter: parent.horizontalCenter
                width: Theme.heroButtonWidth
                visible: root.player.errorMessage !== ""
                text: qsTr("Close")
                onClicked: root.player.stop()
            }
        }
    }

    Item {
        id: seekPreview

        readonly property var tp: root.player.trickplayInfo
        readonly property bool hasThumbnail: root.player.trickplayAvailable
            && tp.thumbnailCount !== undefined && tp.thumbnailCount > 0
        readonly property int thumbIndex: hasThumbnail
            ? Math.min(tp.thumbnailCount - 1,
                       Math.floor(progressBar.previewSeconds * 1000 / tp.intervalMs))
            : 0
        readonly property rect cell: hasThumbnail
            ? Qt.rect((thumbIndex % tp.tileWidth) * tp.thumbWidth,
                      (Math.floor(thumbIndex / tp.tileWidth) % tp.tileHeight) * tp.thumbHeight,
                      tp.thumbWidth, tp.thumbHeight)
            : Qt.rect(0, 0, 0, 0)

        width: hasThumbnail ? Theme.seekPreviewWidth : Theme.seekPreviewTimeWidth
        height: hasThumbnail
            ? Theme.seekPreviewHeight + Theme.space2 + Theme.seekPreviewTimeHeight
            : Theme.seekPreviewTimeHeight
        visible: progressBar.hovering || progressBar.scrubbing
        z: 12

        x: Math.max(Theme.playerOverlayMargin,
                    Math.min(root.width - width - Theme.playerOverlayMargin,
                             progressBar.mapToItem(root, 0, 0).x
                             + progressBar.width * progressBar.previewFraction - width / 2))
        y: progressBar.mapToItem(root, 0, 0).y - height - Theme.space3

        Rectangle {
            anchors.fill: parent
            radius: Theme.radiusMedium
            color: Theme.surfaceRaised
            border.width: Theme.hairlineWidth
            border.color: Theme.line
            clip: true
        }

        Column {
            anchors.fill: parent
            anchors.margins: seekPreview.hasThumbnail ? Theme.space1 : 0
            spacing: Theme.space1

            Image {
                width: parent.width
                height: Theme.seekPreviewHeight
                visible: seekPreview.hasThumbnail
                source: seekPreview.hasThumbnail
                    ? root.player.trickplayTileUrl(seekPreview.thumbIndex)
                    : ""
                sourceClipRect: seekPreview.cell
                fillMode: Image.Stretch
                asynchronous: true
                cache: false
                smooth: true
            }

            Text {
                width: parent.width
                height: seekPreview.hasThumbnail
                    ? Theme.seekPreviewTimeHeight - Theme.space1 * 2
                    : Theme.seekPreviewTimeHeight
                verticalAlignment: Text.AlignVCenter
                horizontalAlignment: Text.AlignHCenter
                text: RilfinTime.formatSeconds(progressBar.previewSeconds)
                color: Theme.textPrimary
                font.family: Theme.fontFamily
                font.pixelSize: Theme.captionSize
                font.weight: Theme.weightMedium
            }
        }
    }

    RilfinButton {
        id: skipSegmentButton
        objectName: "skipSegmentButton"
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.rightMargin: Theme.playerOverlayMargin
        anchors.bottomMargin: Theme.playerControlsHeight + Theme.space5
        width: Theme.space7 * 4
        text: root.player.skipLabel
        visible: root.skipSegmentVisible && !root.mini
        focusPolicy: Qt.NoFocus
        z: 15
        onClicked: root.player.skipSegment()
    }

    Rectangle {
        id: upNextCard
        objectName: "upNextCard"

        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.rightMargin: Theme.playerOverlayMargin
        anchors.bottomMargin: Theme.playerControlsHeight + Theme.space6
        width: Theme.playerUpNextWidth
        height: upNextContent.implicitHeight + Theme.space5 * 2
        radius: Theme.radiusLarge
        color: Theme.surfaceRaised
        border.width: Theme.hairlineWidth
        border.color: Theme.line
        visible: root.upNext && !root.mini
        opacity: root.upNext && !root.mini ? 1.0 : 0.0

        Behavior on opacity {
            NumberAnimation {
                duration: Theme.motionNormal
                easing.type: Theme.easeOut
            }
        }

        Column {
            id: upNextContent

            anchors.fill: parent
            anchors.margins: Theme.space5
            spacing: Theme.space3

            Text {
                width: parent.width
                text: qsTr("Up next in %1s").arg(root.player.upNextSeconds)
                color: Theme.textSecondary
                font.family: Theme.fontFamily
                font.pixelSize: Theme.captionSize
                font.weight: Theme.weightMedium
            }

            Rectangle {
                width: parent.width
                height: Theme.playerUpNextImageHeight
                radius: Theme.radiusMedium
                color: Theme.surface
                clip: true

                Image {
                    id: upNextImage

                    anchors.fill: parent
                    source: root.player.upNext.imageTag
                        ? app.images.build(root.player.upNext.imageItemId,
                                           root.player.upNext.isBackdrop ? "Backdrop" : "Primary",
                                           0, root.player.upNext.imageTag,
                                           Math.round(upNextCard.width - Theme.space5 * 2),
                                           Theme.playerUpNextImageHeight, 80)
                        : ""
                    fillMode: Image.PreserveAspectCrop
                    asynchronous: true
                    cache: false
                    visible: status === Image.Ready
                }

                Icon {
                    anchors.centerIn: parent
                    visible: upNextImage.status !== Image.Ready
                    name: "tv"
                    size: Theme.iconSizeLarge
                    color: Theme.textTertiary
                }

                Rectangle {
                    anchors.fill: parent
                    gradient: Gradient {
                        GradientStop { position: 0.45; color: Theme.scrimTransparent }
                        GradientStop { position: 1.0; color: Theme.scrimMedium }
                    }
                }
            }

            Text {
                width: parent.width
                text: root.player.upNext.title || ""
                color: Theme.textPrimary
                font.family: Theme.fontFamily
                font.pixelSize: Theme.subheadingSize
                font.weight: Theme.weightSemiBold
                elide: Text.ElideRight
                maximumLineCount: 1
            }

            Text {
                width: parent.width
                text: root.player.upNext.subtitle || ""
                color: Theme.textSecondary
                font.family: Theme.fontFamily
                font.pixelSize: Theme.labelSize
                elide: Text.ElideRight
                maximumLineCount: 1
            }

            Row {
                width: parent.width
                spacing: Theme.space2

                RilfinButton {
                    objectName: "upNextPlayButton"

                    width: (parent.width - Theme.space2) / 2
                    text: qsTr("Play now")
                    onClicked: root.player.playNext()
                }

                RilfinButton {
                    objectName: "upNextDismissButton"

                    width: (parent.width - Theme.space2) / 2
                    text: qsTr("Dismiss")
                    onClicked: root.player.dismissUpNext()
                }
            }
        }
    }

    component TrackMenu: FocusScope {
        id: menu

        property bool opened: false
        property Item anchorItem: null
        property string heading: ""
        property string menuName: "track"
        property var entries: []
        property int currentIndex: 0
        property bool closeOnChoose: true

        signal chosen(int index)

        width: Theme.playerMenuWidth
        height: headerItem.implicitHeight + Theme.space2 * 2
            + Math.min(Theme.playerMenuMaxHeight,
                       Math.max(Theme.playerMenuRowHeight, entries.length * Theme.playerMenuRowHeight))
        visible: opened
        z: 20
        focus: opened

        x: 0
        y: 0

        function reposition() {
            if (!anchorItem) {
                return
            }

            const anchor = anchorItem.mapToItem(root, 0, 0)
            const margin = Theme.playerOverlayMargin
            const center = anchor.x + anchorItem.width / 2
            const nextX = Math.max(margin,
                                   Math.min(root.width - width - margin,
                                            center - width / 2))
            let nextY = anchor.y - height - Theme.space2
            if (nextY < margin) {
                nextY = Math.min(root.height - height - margin,
                                 anchor.y + anchorItem.height + Theme.space2)
            }
            menu.x = nextX
            menu.y = Math.max(margin, nextY)
        }

        function openEntries(list, selectedIndex, title) {
            if (!list || list.length === 0) {
                return
            }
            entries = list
            heading = title
            currentIndex = selectedIndex >= 0 && selectedIndex < list.length
                ? selectedIndex
                : 0
            opened = true
            Qt.callLater(function() {
                menu.reposition()
                menu.forceActiveFocus()
                trackList.positionViewAtIndex(menu.currentIndex, ListView.Contain)
            })
        }

        function openWith(tracks, current, includeOff, title) {
            const list = []
            if (includeOff) {
                list.push({ index: -1, label: qsTr("Off"), current: current < 0 })
            }
            for (let i = 0; i < (tracks ? tracks.length : 0); ++i) {
                list.push({
                    index: i,
                    label: root.trackLabel(tracks[i], menu.menuName === "subtitle"),
                    current: i === current
                })
            }
            if (list.length === 0) {
                return
            }
            let selected = 0
            for (let j = 0; j < list.length; ++j) {
                if (list[j].current) {
                    selected = j
                    break
                }
            }
            openEntries(list, selected, title)
        }

        function close() {
            if (!opened) {
                return
            }
            opened = false
            root.showControls()
            root.forceActiveFocus()
        }

        function chooseCurrent() {
            if (currentIndex < 0 || currentIndex >= entries.length) {
                return
            }
            chosen(entries[currentIndex].index)
        }

        Keys.onUpPressed: (event) => {
            menu.currentIndex = Math.max(0, menu.currentIndex - 1)
            trackList.positionViewAtIndex(menu.currentIndex, ListView.Contain)
            event.accepted = true
        }
        Keys.onDownPressed: (event) => {
            menu.currentIndex = Math.min(menu.entries.length - 1, menu.currentIndex + 1)
            trackList.positionViewAtIndex(menu.currentIndex, ListView.Contain)
            event.accepted = true
        }
        Keys.onReturnPressed: (event) => {
            menu.chooseCurrent()
            event.accepted = true
        }
        Keys.onEnterPressed: (event) => {
            menu.chooseCurrent()
            event.accepted = true
        }
        Keys.onEscapePressed: (event) => {
            menu.close()
            event.accepted = true
        }
        Keys.onSpacePressed: (event) => {
            menu.chooseCurrent()
            event.accepted = true
        }

        onOpenedChanged: {
            if (opened) {
                root.controlsVisible = true
                if (root.hideTimer) {
                    root.hideTimer.stop()
                }
            }
        }

        Connections {
            target: root

            function onWidthChanged() {
                if (menu.opened) {
                    menu.reposition()
                }
            }

            function onHeightChanged() {
                if (menu.opened) {
                    menu.reposition()
                }
            }
        }

        Connections {
            target: menu.anchorItem

            function onXChanged() {
                if (menu.opened) {
                    menu.reposition()
                }
            }

            function onYChanged() {
                if (menu.opened) {
                    menu.reposition()
                }
            }

            function onWidthChanged() {
                if (menu.opened) {
                    menu.reposition()
                }
            }

            function onHeightChanged() {
                if (menu.opened) {
                    menu.reposition()
                }
            }
        }

        Rectangle {
            anchors.fill: parent
            radius: Theme.radiusLarge
            color: Theme.surfaceRaised
            border.width: Theme.hairlineWidth
            border.color: Theme.line
        }

        Text {
            id: headerItem

            x: Theme.space4
            y: Theme.space2
            width: parent.width - Theme.space4 * 2
            text: menu.heading
            color: Theme.textTertiary
            font.family: Theme.fontFamily
            font.pixelSize: Theme.microSize
            font.weight: Theme.weightSemiBold
            font.letterSpacing: Theme.headingLetterSpacing
            elide: Text.ElideRight
        }

        ListView {
            id: trackList

            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: headerItem.bottom
            anchors.topMargin: Theme.space2
            anchors.bottom: parent.bottom
            anchors.bottomMargin: Theme.space2
            anchors.leftMargin: Theme.space2
            anchors.rightMargin: Theme.space2
            clip: true
            model: menu.entries
            currentIndex: menu.currentIndex

            delegate: Rectangle {
                id: row

                required property int index
                required property var modelData

                objectName: menu.menuName + "TrackItem" + index
                width: trackList.width
                height: Theme.playerMenuRowHeight
                radius: Theme.radiusMedium
                color: index === menu.currentIndex
                    ? Theme.surfaceHover
                    : rowPointer.containsMouse
                        ? Theme.surface
                        : Theme.transparent

                Text {
                    anchors.left: parent.left
                    anchors.leftMargin: Theme.space3
                    anchors.right: currentMark.left
                    anchors.rightMargin: Theme.space2
                    anchors.verticalCenter: parent.verticalCenter
                    text: row.modelData.label
                    color: row.modelData.current ? Theme.textPrimary : Theme.textSecondary
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.captionSize
                    font.weight: row.modelData.current ? Theme.weightSemiBold : Theme.weightRegular
                    elide: Text.ElideRight
                    maximumLineCount: 1
                }

                Icon {
                    id: currentMark

                    anchors.right: parent.right
                    anchors.rightMargin: Theme.space3
                    anchors.verticalCenter: parent.verticalCenter
                    name: "check"
                    size: Theme.iconSizeSmall
                    color: Theme.textPrimary
                    visible: row.modelData.current
                }

                MouseArea {
                    id: rowPointer

                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: {
                        menu.currentIndex = row.index
                        menu.chosen(row.modelData.index)
                        if (menu.closeOnChoose) {
                            menu.close()
                        }
                    }
                }
            }
        }
    }

    Connections {
        target: root.player

        function onRemoteSubtitlesChanged() {
            if (!root.remoteSearchActive) {
                return
            }
            const results = root.player.remoteSubtitles || []
            const error = root.player.remoteSubtitlesError || ""
            const language = root.player.remoteSubtitleLanguageLabel
                || qsTr("English")
            const list = []
            if (root.player.remoteSubtitlesLoading) {
                list.push({ index: -1, label: qsTr("Searching…"), current: false })
            } else if (error !== "") {
                list.push({ index: -1, label: error, current: false })
                list.push({ index: -2, label: qsTr("Try again"), current: false })
            } else if (results.length === 0) {
                list.push({ index: -1,
                            label: qsTr("No %1 subtitles found for this episode")
                                       .arg(language),
                            current: false })
                list.push({ index: -2, label: qsTr("Try again"), current: false })
            } else {
                for (let i = 0; i < results.length; ++i) {
                    list.push({ index: i, label: results[i].label, current: false })
                }
                list.push({ index: -2, label: qsTr("Search again"), current: false })
            }
            remoteSubtitleMenu.openEntries(list, 0, qsTr("%1 subtitles").arg(language))
        }
    }

    Timer {
        id: hideTimer

        interval: Theme.playerHideDelay
        repeat: false
        running: root.visible && !root.player.paused && !root.upNext && !root.menuOpen
        onTriggered: {
            if (!root.player.paused && !root.upNext) {
                root.controlsVisible = false
            }
        }
    }
}
