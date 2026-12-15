import QtQuick
import QtQuick.Effects
import Rilfin

FocusScope {
    id: root

    objectName: "detailScreen"

    property var controller: app.detail
    property bool suspended: false
    property bool scrolling: false
    property int focusSection: 0
    property int actionIndex: 0
    property int castIndex: 0
    property int seasonIndex: 0
    property int episodeIndex: 0
    property int similarIndex: 0
    property int collectionIndex: 0
    property bool overviewExpanded: false
    property bool fileInfoOpen: false
    property string loadedItemId: ""

    property bool resumeDialogOpen: false
    property string pendingItemId: ""
    property real pendingStartTicks: 0
    property bool addToPlaylistOpen: false
    property bool addToPlaylistNewMode: false
    property int addToPlaylistIndex: 0
    property string newPlaylistName: ""
    property string statusText: ""

    signal backRequested()
    signal playRequested(string itemId, real startTicks)
    signal personActivated(string personId)
    signal itemActivated(string itemId)
    signal trailerRequested(string url, string title)

    readonly property var item: controller.item
    readonly property bool hasItem: item && item.id !== undefined && item.id !== ""
    readonly property bool hasCast: hasItem && item.cast !== undefined && item.cast.length > 0
    readonly property bool hasTrailer: hasItem && item.hasTrailer === true
    readonly property bool isSeries: hasItem && item.isSeries === true
    readonly property bool canAddToPlaylist: hasItem
        && item.type !== "Playlist" && item.type !== "BoxSet"
    readonly property int playlistActionIndex: 5 + (hasTrailer ? 1 : 0)
    readonly property int actionCount: 5 + (hasTrailer ? 1 : 0)
        + (canAddToPlaylist ? 1 : 0) + 1
    readonly property var addToPlaylistOptions: {
        const options = []
        const playlists = app.playlists.playlistOptions || []
        for (let i = 0; i < playlists.length; ++i) {
            options.push(playlists[i])
        }
        options.push({ id: "", name: qsTr("New playlist…"), count: 0 })
        return options
    }
    readonly property int heroHeight: Math.min(height * Theme.detailHeroHeightRatio,
                                                Theme.detailHeroMaxHeight)
    readonly property int backdropWidth: Math.min(
        Math.ceil(width / Theme.heroImageSizeStep) * Theme.heroImageSizeStep,
        Theme.heroImageMaxWidth)
    readonly property int backdropHeight: Math.min(
        Math.ceil(heroHeight / Theme.heroImageSizeStep) * Theme.heroImageSizeStep,
        Theme.heroImageMaxHeight)
    readonly property string backdropSource: !suspended && hasItem && item.backdropTag
        ? app.images.build(item.backdropItemId,
                           item.backdropIsPrimary ? "Primary" : "Backdrop",
                           0, item.backdropTag, backdropWidth, backdropHeight, 88)
        : ""
    readonly property string logoSource: !suspended && hasItem && item.logoTag
        ? app.images.build(item.logoItemId, "Logo", 0, item.logoTag,
                           Theme.detailLogoMaxWidth, Theme.detailLogoMaxHeight, 90)
        : ""
    readonly property var sectionList: {
        const list = [0]
        if (root.controller.hasCollectionItems) {
            list.push(5)
        }
        if (root.hasCast) {
            list.push(1)
        }
        if (root.controller.hasSeasons) {
            list.push(2)
        }
        if (root.controller.hasEpisodes) {
            list.push(3)
        }
        if (root.controller.hasSimilar) {
            list.push(4)
        }
        return list
    }
    readonly property int pageWidth: Math.min(width - Theme.pageMargin * 2,
                                              Theme.detailContentMaxWidth)
    readonly property int detailsColumns: pageWidth >= 1400 ? 4
        : pageWidth >= 700 ? 2 : 1
    readonly property int detailsCellWidth: (pageWidth
        - Theme.detailColumnGap * (detailsColumns - 1)) / detailsColumns

    function beginPlay(itemId, startTicks) {
        if (!itemId) {
            return
        }
        if (startTicks > 0) {
            pendingItemId = itemId
            pendingStartTicks = startTicks
            resumeDialogOpen = true
        } else {
            playRequested(itemId, 0)
        }
    }

    function requestEpisodePlay(itemId, startTicks) {
        beginPlay(itemId, startTicks)
    }

    function actionName(index) {
        if (index === 0) {
            return "play"
        }
        if (index === 1) {
            return "watched"
        }
        if (index === 2) {
            return "favorite"
        }
        if (index === 3) {
            return "like"
        }
        if (index === 4) {
            return "dislike"
        }
        let next = 5
        if (hasTrailer) {
            if (index === next) {
                return "trailer"
            }
            next += 1
        }
        if (canAddToPlaylist && index === next) {
            return "playlist"
        }
        return "info"
    }

    function activateAction(index) {
        const action = actionName(index)
        if (action === "play") {
            controller.requestPlay()
        } else if (action === "watched") {
            controller.toggleWatched()
        } else if (action === "favorite") {
            controller.toggleFavorite()
        } else if (action === "like") {
            controller.setRatingState(controller.ratingState === "like" ? "none" : "like")
        } else if (action === "dislike") {
            controller.setRatingState(controller.ratingState === "dislike" ? "none" : "dislike")
        } else if (action === "trailer") {
            const trailers = item.trailers || []
            if (trailers.length > 0) {
                trailerRequested(trailers[0].url,
                                 (item.title || "") + " — Trailer")
            }
        } else if (action === "playlist") {
            openAddToPlaylist()
        } else {
            fileInfoOpen = true
        }
    }

    function openAddToPlaylist() {
        addToPlaylistNewMode = false
        addToPlaylistIndex = 0
        newPlaylistName = ""
        app.playlists.refresh()
        addToPlaylistOpen = true
        forceActiveFocus()
    }

    function closeAddToPlaylist() {
        addToPlaylistOpen = false
        statusText = ""
        forceActiveFocus()
    }

    function confirmAddToPlaylist() {
        const options = addToPlaylistOptions
        if (addToPlaylistIndex < 0 || addToPlaylistIndex >= options.length) {
            return
        }
        const option = options[addToPlaylistIndex]
        if (option.id === "") {
            addToPlaylistNewMode = true
            newPlaylistName = ""
            Qt.callLater(function() {
                if (playlistNameField) {
                    playlistNameField.forceActiveFocus()
                }
            })
            return
        }
        app.playlists.addItemToPlaylist(option.id, root.item.id)
        statusText = qsTr("Added to %1").arg(option.name)
        closeAddToPlaylist()
    }

    function confirmCreatePlaylist() {
        const name = newPlaylistName.trim()
        if (name.length === 0) {
            return
        }
        app.playlists.createPlaylistWithItem(name, root.item.id)
        statusText = qsTr("Created \"%1\"").arg(name)
        closeAddToPlaylist()
    }

    function reveal(target, margin) {
        if (!target) {
            return
        }
        const point = target.mapToItem(column, 0, 0)
        const top = point.y
        const bottom = top + target.height
        const viewTop = flick.contentY
        const viewBottom = viewTop + flick.height
        const maxY = Math.max(0, flick.contentHeight - flick.height)
        if (top < viewTop + margin || bottom > viewBottom - margin) {
            wheelScroller.stop()
            if (top < viewTop + margin) {
                flick.contentY = Math.max(0, Math.min(maxY, top - margin))
            } else {
                flick.contentY = Math.max(0,
                                         Math.min(maxY, bottom - flick.height + margin))
            }
        }
    }

    function ensureContentVisible() {
        if (focusSection === 0) {
            reveal(heroContent, Theme.detailScrollMargin)
        } else if (focusSection === 1) {
            reveal(castBlock, Theme.detailScrollMargin)
        } else if (focusSection === 2) {
            reveal(seasonsBlock, Theme.detailScrollMargin)
        } else if (focusSection === 3) {
            const row = episodeRepeater.itemAt(episodeIndex)
            reveal(row, Theme.detailScrollMargin)
        } else if (focusSection === 4) {
            reveal(similarBlock, Theme.detailScrollMargin)
        } else if (focusSection === 5) {
            reveal(collectionBlock, Theme.detailScrollMargin)
        }
    }

    function moveSection(delta) {
        const list = sectionList
        let position = list.indexOf(focusSection)
        if (position < 0) {
            position = 0
        } else {
            position = Math.max(0, Math.min(list.length - 1, position + delta))
        }
        focusSection = list[position]
        ensureContentVisible()
    }

    function moveUp() {
        if (fileInfoOpen) {
            return
        }
        if (focusSection === 3 && episodeIndex > 0) {
            episodeIndex -= 1
            ensureContentVisible()
            return
        }
        moveSection(-1)
    }

    function moveDown() {
        if (fileInfoOpen) {
            return
        }
        moveSection(1)
    }

    function moveLeft() {
        if (fileInfoOpen) {
            return
        }
        if (focusSection === 0) {
            actionIndex = Math.max(0, actionIndex - 1)
        } else if (focusSection === 1) {
            castIndex = Math.max(0, castIndex - 1)
        } else if (focusSection === 2 && seasonIndex > 0) {
            seasonIndex -= 1
            const season = controller.seasons[seasonIndex]
            if (season) {
                controller.selectSeason(season.id)
            }
        } else if (focusSection === 4) {
            similarIndex = Math.max(0, similarIndex - 1)
            similarList.positionViewAtIndex(similarIndex, ListView.Contain)
        } else if (focusSection === 5) {
            collectionIndex = Math.max(0, collectionIndex - 1)
            collectionList.positionViewAtIndex(collectionIndex, ListView.Contain)
        }
    }

    function moveRight() {
        if (fileInfoOpen) {
            return
        }
        if (focusSection === 0) {
            actionIndex = Math.min(actionCount - 1, actionIndex + 1)
        } else if (focusSection === 1) {
            castIndex = Math.min((item.cast || []).length - 1, castIndex + 1)
        } else if (focusSection === 2 && seasonIndex < controller.seasons.length - 1) {
            seasonIndex += 1
            const season = controller.seasons[seasonIndex]
            if (season) {
                controller.selectSeason(season.id)
            }
        } else if (focusSection === 4) {
            similarIndex = Math.min(controller.similar.count - 1, similarIndex + 1)
            similarList.positionViewAtIndex(similarIndex, ListView.Contain)
        } else if (focusSection === 5) {
            collectionIndex = Math.min(controller.collectionItems.count - 1,
                                       collectionIndex + 1)
            collectionList.positionViewAtIndex(collectionIndex, ListView.Contain)
        }
    }

    function activateCurrent() {
        if (fileInfoOpen) {
            fileInfoOpen = false
            return
        }
        if (focusSection === 0) {
            activateAction(actionIndex)
        } else if (focusSection === 1) {
            const cast = item.cast || []
            if (castIndex >= 0 && castIndex < cast.length) {
                personActivated(cast[castIndex].id)
            }
        } else if (focusSection === 2) {
            const season = controller.seasons[seasonIndex]
            if (season) {
                controller.selectSeason(season.id)
            }
        } else if (focusSection === 3) {
            const itemId = controller.episodes.itemIdAt(episodeIndex)
            const ticks = controller.episodes.positionTicksAt(episodeIndex)
            requestEpisodePlay(itemId, ticks)
        } else if (focusSection === 4) {
            const itemId = controller.similar.itemIdAt(similarIndex)
            if (itemId !== "") {
                itemActivated(itemId)
            }
        } else if (focusSection === 5) {
            const itemId = controller.collectionItems.itemIdAt(collectionIndex)
            if (itemId !== "") {
                itemActivated(itemId)
            }
        }
    }

    function restoreCastFocus() {
        focusSection = 1
        forceActiveFocus()
        ensureContentVisible()
    }

    function resetView() {
        focusSection = 0
        actionIndex = 0
        collectionIndex = 0
        castIndex = 0
        seasonIndex = 0
        episodeIndex = 0
        similarIndex = 0
        overviewExpanded = false
        fileInfoOpen = false
        wheelScroller.stop()
        flick.contentY = 0
        if (visible) {
            forceActiveFocus()
        }
    }

    onVisibleChanged: {
        if (visible) {
            resetView()
            loadedItemId = item && item.id !== undefined ? item.id : ""
        }
    }

    Keys.onEscapePressed: {
        if (fileInfoOpen) {
            fileInfoOpen = false
        } else {
            root.backRequested()
        }
    }

    Keys.onPressed: (event) => {
        if (fileInfoOpen) {
            if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter
                || event.key === Qt.Key_Escape || event.key === Qt.Key_Backspace) {
                fileInfoOpen = false
                event.accepted = true
            }
            return
        }
        if (event.key === Qt.Key_Backspace) {
            root.backRequested()
            event.accepted = true
        } else if (event.key === Qt.Key_Up) {
            root.moveUp()
            event.accepted = true
        } else if (event.key === Qt.Key_Down) {
            root.moveDown()
            event.accepted = true
        } else if (event.key === Qt.Key_Left) {
            root.moveLeft()
            event.accepted = true
        } else if (event.key === Qt.Key_Right) {
            root.moveRight()
            event.accepted = true
        } else if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter) {
            root.activateCurrent()
            event.accepted = true
        } else if (event.key === Qt.Key_R
                   && (event.modifiers & (Qt.ControlModifier | Qt.AltModifier
                                          | Qt.ShiftModifier | Qt.MetaModifier)) === 0) {
            root.controller.refresh()
            event.accepted = true
        }
    }

    Rectangle {
        anchors.fill: parent
        color: Theme.background
    }

    Flickable {
        id: flick

        anchors.fill: parent
        contentWidth: width
        contentHeight: column.implicitHeight
        clip: true
        boundsBehavior: Flickable.StopAtBounds

        onContentYChanged: {
            root.scrolling = true
            scrollIdleTimer.restart()
        }
        onMovementStarted: wheelScroller.stop()

        WheelHandler {
            acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
            blocking: true
            onWheel: (event) => wheelScroller.handleWheel(event)
        }

        WheelScroller {
            id: wheelScroller

            target: flick
            animate: false
            stepPixels: (Theme.posterHeight + Theme.space6) * Theme.wheelScrollRowsGrid
        }

        Column {
            id: column

            width: flick.width

            Item {
                id: heroBlock

                width: parent.width
                height: Math.max(root.heroHeight,
                                 heroContent.implicitHeight
                                     + Theme.detailHeroBottomMargin + Theme.space5)

                CrossFadeImage {
                    id: detailBackdrop

                    anchors.fill: parent
                    source: root.backdropSource
                    fillMode: Image.PreserveAspectCrop
                    cache: false
                    visible: root.backdropSource !== ""
                }

                Skeleton {
                    anchors.fill: parent
                    cornerRadius: 0
                    visible: root.backdropSource !== ""
                        && (!root.hasItem
                            || (!detailBackdrop.ready
                                && detailBackdrop.currentStatus !== Image.Error))
                }

                Rectangle {
                    anchors.fill: parent
                    gradient: Gradient {
                        orientation: Gradient.Horizontal
                        GradientStop { position: 0.0; color: Theme.scrimMedium }
                        GradientStop { position: 0.42; color: Theme.scrimSoft }
                        GradientStop { position: 0.74; color: Theme.transparent }
                        GradientStop { position: 1.0; color: Theme.transparent }
                    }
                }

                Rectangle {
                    anchors.fill: parent
                    gradient: Gradient {
                        GradientStop { position: 0.0; color: Theme.scrimTransparent }
                        GradientStop { position: 0.36; color: Theme.scrimTransparent }
                        GradientStop { position: 0.78; color: Theme.scrimSoft }
                        GradientStop { position: 1.0; color: Theme.background }
                    }
                }

                RoundIconButton {
                    objectName: "detailBackButton"

                    anchors.left: parent.left
                    anchors.top: parent.top
                    anchors.margins: Theme.space5
                    iconName: "arrow-left"
                    label: qsTr("Back")
                    onClicked: root.backRequested()
                }

                Column {
                    id: heroContent

                    anchors.left: parent.left
                    anchors.bottom: parent.bottom
                    anchors.leftMargin: Theme.pageMargin
                    anchors.bottomMargin: Theme.detailHeroBottomMargin
                    width: Math.min(heroBlock.width - Theme.pageMargin * 2,
                                    Theme.detailHeroContentMaxWidth)
                    spacing: Theme.space3

                    Image {
                        id: heroLogo

                        width: Math.min(parent.width, Theme.detailLogoMaxWidth)
                        height: Theme.detailLogoMaxHeight
                        source: root.logoSource
                        fillMode: Image.PreserveAspectFit
                        horizontalAlignment: Image.AlignLeft
                        verticalAlignment: Image.AlignVCenter
                        asynchronous: true
                        cache: false
                        visible: root.logoSource !== "" && status === Image.Ready
                    }

                    Text {
                        id: heroTitle

                        width: parent.width
                        visible: !heroLogo.visible && root.hasItem
                        text: root.item.title || ""
                        color: Theme.heroTextPrimary
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.displaySize
                        font.weight: Theme.weightBold
                        font.letterSpacing: Theme.heroTitleLetterSpacing
                        wrapMode: Text.WordWrap
                        maximumLineCount: 2
                        elide: Text.ElideRight
                    }

                    Text {
                        width: parent.width
                        visible: root.isSeries && root.item.seriesName !== ""
                        text: root.item.seriesName || ""
                        color: Theme.heroTextSecondary
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.labelSize
                        font.weight: Theme.weightMedium
                        elide: Text.ElideRight
                    }

                    Row {
                        width: parent.width
                        height: Theme.detailMetaLineHeight
                        spacing: Theme.space2

                        Text {
                            height: parent.height
                            visible: text !== ""
                            text: root.item.year || ""
                            color: Theme.heroTextSecondary
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.labelSize
                            font.weight: Theme.weightMedium
                            verticalAlignment: Text.AlignVCenter
                        }

                        Text {
                            height: parent.height
                            visible: root.item.year !== "" && root.item.runtime !== ""
                            text: "·"
                            color: Theme.heroTextTertiary
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.labelSize
                            verticalAlignment: Text.AlignVCenter
                        }

                        Text {
                            height: parent.height
                            visible: text !== ""
                            text: root.item.runtime || ""
                            color: Theme.heroTextSecondary
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.labelSize
                            font.weight: Theme.weightMedium
                            verticalAlignment: Text.AlignVCenter
                        }

                        Text {
                            height: parent.height
                            visible: root.item.communityRating !== ""
                                && (root.item.year !== "" || root.item.runtime !== "")
                            text: "·"
                            color: Theme.heroTextTertiary
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.labelSize
                            verticalAlignment: Text.AlignVCenter
                        }

                        Row {
                            height: parent.height
                            spacing: Theme.space1
                            visible: root.item.communityRating !== ""

                            Text {
                                anchors.verticalCenter: parent.verticalCenter
                                text: "★"
                                color: Theme.heroTextPrimary
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.labelSize
                            }

                            Text {
                                anchors.verticalCenter: parent.verticalCenter
                                text: root.item.communityRating || ""
                                color: Theme.heroTextPrimary
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.labelSize
                                font.weight: Theme.weightMedium
                            }
                        }

                        MetaPill {
                            height: Theme.detailMetaLineHeight
                            visible: text !== ""
                            text: root.item.officialRating || ""
                        }

                        MetaPill {
                            height: Theme.detailMetaLineHeight
                            visible: text !== ""
                            text: root.item.criticRating !== ""
                                ? qsTr("Critics %1").arg(root.item.criticRating) : ""
                        }

                        Repeater {
                            model: root.item.badges || []

                            MetaPill {
                                height: Theme.detailMetaLineHeight
                                text: modelData
                            }
                        }
                    }

                    Text {
                        width: parent.width
                        visible: text !== ""
                        text: root.item.genres || ""
                        color: Theme.heroTextTertiary
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.labelSize
                        font.weight: Theme.weightMedium
                        elide: Text.ElideRight
                    }

                    Text {
                        width: parent.width
                        visible: text !== ""
                        text: root.item.tagline || ""
                        color: Theme.heroTextSecondary
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.bodySize
                        font.italic: true
                        wrapMode: Text.WordWrap
                        maximumLineCount: 2
                        elide: Text.ElideRight
                    }

                    Column {
                        width: parent.width
                        spacing: Theme.space1

                        Text {
                            id: overviewText

                            width: parent.width
                            text: root.item.overview || ""
                            visible: text !== ""
                            color: Theme.heroTextSecondary
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.bodySize
                            wrapMode: Text.WordWrap
                            maximumLineCount: root.overviewExpanded
                                ? -1 : Theme.detailOverviewMaxLines
                            elide: root.overviewExpanded ? Text.ElideNone : Text.ElideRight
                            lineHeight: Theme.bodyLineHeight
                        }

                        Text {
                            id: overviewToggle

                            visible: overviewText.truncated || root.overviewExpanded
                            text: root.overviewExpanded ? qsTr("Less") : qsTr("More")
                            color: Theme.heroTextPrimary
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.labelSize
                            font.weight: Theme.weightMedium
                            font.underline: pointer.containsMouse

                            MouseArea {
                                id: pointer

                                anchors.fill: parent
                                hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: root.overviewExpanded = !root.overviewExpanded
                            }
                        }
                    }

                    Row {
                        spacing: Theme.space3

                        PrimaryAction {
                            id: primaryAction

                            objectName: "detailPlayButton"
                            width: implicitWidth
                            label: root.controller.playLabel
                            enabled: root.controller.playEnabled && !root.controller.loading
                            progress: root.controller.playProgress
                            showProgress: root.controller.playStartTicks > 0
                                && root.controller.playProgress > 0
                            focused: root.focusSection === 0 && root.actionIndex === 0
                            onClicked: root.controller.requestPlay()
                        }

                        RoundIconButton {
                            objectName: "detailWatchedButton"
                            iconName: "check"
                            label: root.controller.watched
                                ? qsTr("Mark unwatched") : qsTr("Mark watched")
                            active: root.controller.watched
                            focused: root.focusSection === 0 && root.actionIndex === 1
                            onClicked: root.controller.toggleWatched()
                        }

                        RoundIconButton {
                            objectName: "detailFavoriteButton"
                            iconName: root.controller.favorite ? "heart-filled" : "heart"
                            label: root.controller.favorite
                                ? qsTr("Remove from favorites")
                                : qsTr("Add to favorites")
                            active: root.controller.favorite
                            focused: root.focusSection === 0 && root.actionIndex === 2
                            onClicked: root.controller.toggleFavorite()
                        }

                        RoundIconButton {
                            objectName: "detailLikeButton"
                            iconName: "thumbs-up"
                            label: root.controller.ratingState === "like"
                                ? qsTr("Remove like") : qsTr("Like")
                            active: root.controller.ratingState === "like"
                            focused: root.focusSection === 0 && root.actionIndex === 3
                            onClicked: root.controller.setRatingState(
                                root.controller.ratingState === "like" ? "none" : "like")
                        }

                        RoundIconButton {
                            objectName: "detailDislikeButton"
                            iconName: "thumbs-down"
                            label: root.controller.ratingState === "dislike"
                                ? qsTr("Remove dislike") : qsTr("Dislike")
                            active: root.controller.ratingState === "dislike"
                            focused: root.focusSection === 0 && root.actionIndex === 4
                            onClicked: root.controller.setRatingState(
                                root.controller.ratingState === "dislike" ? "none" : "dislike")
                        }

                        RoundIconButton {
                            objectName: "detailTrailerButton"
                            visible: root.hasTrailer
                            iconName: "film-reel"
                            label: qsTr("Play trailer")
                            focused: root.focusSection === 0
                                && root.actionIndex === (root.hasTrailer ? 5 : -1)
                            onClicked: root.activateAction(3)
                        }

                        RoundIconButton {
                            objectName: "detailPlaylistButton"
                            visible: root.canAddToPlaylist
                            iconName: "playlist"
                            label: qsTr("Add to playlist")
                            focused: root.focusSection === 0
                                && root.actionIndex === root.playlistActionIndex
                            onClicked: root.openAddToPlaylist()
                        }

                        RoundIconButton {
                            objectName: "detailInfoButton"
                            iconName: "dots-three"
                            label: qsTr("More")
                            focused: root.focusSection === 0
                                && root.actionIndex === root.actionCount - 1
                            onClicked: root.fileInfoOpen = true
                        }
                    }
                }
            }

            Item {
                width: parent.width
                height: Theme.space6
            }

            Column {
                id: sections

                width: root.pageWidth
                x: Theme.pageMargin
                spacing: Theme.space7

                Column {
                    id: collectionBlock

                    width: parent.width
                    spacing: Theme.space4
                    visible: root.controller.hasCollectionItems

                    SectionHeader {
                        text: qsTr("In this collection")
                    }

                    ListView {
                        id: collectionList

                        readonly property int edgePadding: Math.ceil(
                            Theme.posterWidth * (Theme.posterHoverScale - 1) / 2
                            + Theme.focusRingOffset + Theme.focusRingWidth)
                        readonly property int textAreaHeight: Theme.showTitlesUnderPosters
                            ? (Theme.space3 + Theme.space5 + Theme.space4) : 0

                        width: parent.width
                        height: Theme.posterHeight + textAreaHeight + edgePadding * 2
                        orientation: ListView.Horizontal
                        spacing: Theme.posterGap
                        clip: false
                        boundsBehavior: Flickable.StopAtBounds
                        model: root.controller.collectionItems
                        currentIndex: root.collectionIndex

                        delegate: MediaTile {
                            objectName: "collectionItem" + index
                            y: collectionList.edgePadding
                            z: root.focusSection === 5 && root.collectionIndex === index ? 1 : 0
                            width: Theme.posterWidth
                            tileWidth: Theme.posterWidth
                            tileHeight: Theme.posterHeight
                            title: model.title
                            subtitle: model.subtitle
                            imageSource: !root.suspended && model.imageTag
                                ? app.images.build(model.imageItemId, model.imageType, 0,
                                                   model.imageTag, Theme.posterWidth,
                                                   Theme.posterHeight, 80)
                                : ""
                            progress: model.progress
                            showProgress: model.showProgress
                            focused: root.focusSection === 5
                                && root.collectionIndex === index

                            onClicked: {
                                root.collectionIndex = index
                                root.focusSection = 5
                                root.forceActiveFocus()
                                root.itemActivated(model.itemId)
                            }
                        }
                    }
                }

                Column {
                    id: castBlock

                    width: parent.width
                    spacing: Theme.space4
                    visible: root.hasCast

                    SectionHeader {
                        text: qsTr("Cast & Crew")
                    }

                    Item {
                        id: castRow

                        width: parent.width
                        height: Theme.detailCastAvatarSize + Theme.space2
                            + Theme.space5 + Theme.space4

                        HoverHandler {
                            id: castHover
                        }

                        ListView {
                            id: castList

                            anchors.fill: parent
                            orientation: ListView.Horizontal
                            spacing: Theme.detailCastSpacing
                            clip: true
                            boundsBehavior: Flickable.StopAtBounds
                            model: root.item.cast || []
                            currentIndex: root.castIndex

                            WheelHandler {
                                acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
                                blocking: true
                                onWheel: (event) => {
                                    const maxX = Math.max(0, castList.contentWidth
                                                          - castList.width)
                                    const pixel = event.pixelDelta
                                        ? (event.pixelDelta.x !== 0
                                            ? event.pixelDelta.x : event.pixelDelta.y)
                                        : 0
                                    const angle = event.angleDelta
                                        ? (event.angleDelta.x !== 0
                                            ? event.angleDelta.x : event.angleDelta.y)
                                        : 0
                                    if (pixel !== 0) {
                                        castList.contentX = Math.max(0,
                                            Math.min(maxX, castList.contentX - pixel))
                                    } else if (angle !== 0) {
                                        castList.contentX = Math.max(0,
                                            Math.min(maxX, castList.contentX
                                                - angle / 120.0
                                                * (Theme.detailCastItemWidth
                                                   + Theme.detailCastSpacing)))
                                    }
                                    event.accepted = true
                                }
                            }

                            delegate: Item {
                                id: castItem

                                required property int index
                                required property var modelData

                                readonly property bool focused: root.focusSection === 1
                                    && root.castIndex === castItem.index
                                readonly property string initials: {
                                    const parts = (modelData.name || "").split(" ")
                                    let value = ""
                                    for (let i = 0; i < parts.length && value.length < 2; ++i) {
                                        if (parts[i].length > 0) {
                                            value += parts[i].charAt(0)
                                        }
                                    }
                                    return value.toUpperCase()
                                }

                                objectName: "castItem" + index
                                width: Theme.detailCastItemWidth
                                height: castRow.height

                                Item {
                                    id: avatarFrame

                                    width: Theme.detailCastAvatarSize
                                    height: Theme.detailCastAvatarSize
                                    anchors.horizontalCenter: parent.horizontalCenter

                                    Rectangle {
                                        anchors.fill: parent
                                        radius: width / 2
                                        color: Theme.surface

                                        Rectangle {
                                            id: avatarMask

                                            anchors.fill: parent
                                            radius: width / 2
                                            color: Theme.textPrimary
                                            visible: false
                                            layer.enabled: true
                                        }

                                        Image {
                                            anchors.fill: parent
                                            source: !root.suspended && modelData.imageTag
                                                ? app.images.build(modelData.imageItemId,
                                                                   "Primary", 0,
                                                                   modelData.imageTag,
                                                                   Theme.detailCastAvatarSize * 2,
                                                                   Theme.detailCastAvatarSize * 2,
                                                                   85)
                                                : ""
                                            fillMode: Image.PreserveAspectCrop
                                            asynchronous: true
                                            cache: false
                                            visible: status === Image.Ready
                                            layer.enabled: visible
                                            layer.effect: MultiEffect {
                                                maskEnabled: true
                                                maskSource: avatarMask
                                            }
                                        }

                                        Text {
                                            anchors.centerIn: parent
                                            visible: !modelData.imageTag
                                            text: castItem.initials
                                            color: Theme.textSecondary
                                            font.family: Theme.fontFamily
                                            font.pixelSize: Theme.headingSize
                                            font.weight: Theme.weightSemiBold
                                        }
                                    }

                                    Rectangle {
                                        anchors.fill: parent
                                        radius: width / 2
                                        color: Theme.transparent
                                        border.width: castItem.focused ? Theme.focusRingWidth : 0
                                        border.color: Theme.focus
                                    }
                                }

                                Text {
                                    id: castName

                                    anchors.top: avatarFrame.bottom
                                    anchors.topMargin: Theme.space2
                                    width: parent.width
                                    height: Theme.space5
                                    text: modelData.name || ""
                                    color: Theme.textPrimary
                                    font.family: Theme.fontFamily
                                    font.pixelSize: Theme.labelSize
                                    font.weight: Theme.weightMedium
                                    horizontalAlignment: Text.AlignHCenter
                                    wrapMode: Text.NoWrap
                                    elide: Text.ElideRight
                                    maximumLineCount: 1
                                }

                                Text {
                                    anchors.top: castName.bottom
                                    width: parent.width
                                    height: Theme.space4
                                    text: modelData.role || ""
                                    color: Theme.textSecondary
                                    font.family: Theme.fontFamily
                                    font.pixelSize: Theme.captionSize
                                    horizontalAlignment: Text.AlignHCenter
                                    elide: Text.ElideRight
                                    maximumLineCount: 1
                                }

                                MouseArea {
                                    anchors.fill: parent
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: {
                                        root.focusSection = 1
                                        root.castIndex = castItem.index
                                        root.forceActiveFocus()
                                        root.personActivated(modelData.id)
                                    }
                                }
                            }
                        }

                        Rectangle {
                            anchors.left: parent.left
                            anchors.top: parent.top
                            anchors.bottom: parent.bottom
                            width: Theme.space7
                            z: 1
                            visible: castList.contentX > 0
                            gradient: Gradient {
                                orientation: Gradient.Horizontal
                                GradientStop { position: 0.0; color: Theme.background }
                                GradientStop {
                                    position: 1.0
                                    color: Qt.rgba(Theme.background.r, Theme.background.g,
                                                   Theme.background.b, 0)
                                }
                            }
                        }

                        Rectangle {
                            anchors.right: parent.right
                            anchors.top: parent.top
                            anchors.bottom: parent.bottom
                            width: Theme.space7
                            z: 1
                            visible: castList.contentX < castList.contentWidth - castList.width - 1
                            gradient: Gradient {
                                orientation: Gradient.Horizontal
                                GradientStop {
                                    position: 0.0
                                    color: Qt.rgba(Theme.background.r, Theme.background.g,
                                                   Theme.background.b, 0)
                                }
                                GradientStop { position: 1.0; color: Theme.background }
                            }
                        }

                        Rectangle {
                            id: castLeftArrow

                            width: Theme.space6
                            height: Theme.space6
                            radius: width / 2
                            anchors.left: parent.left
                            anchors.leftMargin: Theme.space2
                            y: Theme.detailCastAvatarSize / 2 - height / 2
                            z: 2
                            color: Theme.surfaceRaised
                            border.width: Theme.hairlineWidth
                            border.color: Theme.line
                            visible: castHover.hovered && castList.contentX > 0

                            Icon {
                                anchors.centerIn: parent
                                name: "arrow-left"
                                size: Theme.iconSizeSmall
                                color: Theme.textPrimary
                            }

                            MouseArea {
                                anchors.fill: parent
                                cursorShape: Qt.PointingHandCursor
                                onClicked: castList.contentX = Math.max(0,
                                    castList.contentX - (Theme.detailCastItemWidth
                                                         + Theme.detailCastSpacing) * 3)
                            }
                        }

                        Rectangle {
                            id: castRightArrow

                            width: Theme.space6
                            height: Theme.space6
                            radius: width / 2
                            anchors.right: parent.right
                            anchors.rightMargin: Theme.space2
                            y: Theme.detailCastAvatarSize / 2 - height / 2
                            z: 2
                            color: Theme.surfaceRaised
                            border.width: Theme.hairlineWidth
                            border.color: Theme.line
                            visible: castHover.hovered
                                && castList.contentX < castList.contentWidth - castList.width - 1

                            Icon {
                                anchors.centerIn: parent
                                name: "arrow-right"
                                size: Theme.iconSizeSmall
                                color: Theme.textPrimary
                            }

                            MouseArea {
                                anchors.fill: parent
                                cursorShape: Qt.PointingHandCursor
                                onClicked: castList.contentX = Math.min(
                                    Math.max(0, castList.contentWidth - castList.width),
                                    castList.contentX + (Theme.detailCastItemWidth
                                                         + Theme.detailCastSpacing) * 3)
                            }
                        }
                    }
                }

                Column {
                    id: detailsBlock

                    width: parent.width
                    spacing: Theme.space4
                    visible: root.hasItem
                        && (root.item.details || []).length > 0

                    SectionHeader {
                        text: qsTr("Details")
                    }

                    Grid {
                        id: detailsGrid

                        width: parent.width
                        columns: root.detailsColumns
                        columnSpacing: Theme.detailColumnGap
                        rowSpacing: Theme.space5

                        Repeater {
                            model: root.item.details || []

                            Column {
                                width: root.detailsCellWidth
                                spacing: Theme.space1

                                Text {
                                    text: modelData.label || ""
                                    color: Theme.textTertiary
                                    font.family: Theme.fontFamily
                                    font.pixelSize: Theme.captionSize
                                    font.weight: Theme.weightMedium
                                }

                                Text {
                                    width: parent.width
                                    text: modelData.value || ""
                                    color: Theme.textPrimary
                                    font.family: Theme.fontFamily
                                    font.pixelSize: Theme.labelSize
                                    wrapMode: Text.WordWrap
                                    lineHeight: Theme.bodyLineHeight
                                }
                            }
                        }
                    }
                }

                Column {
                    id: seriesBlock

                    width: parent.width
                    spacing: Theme.space4
                    visible: root.isSeries

                    SectionHeader {
                        text: qsTr("Series")
                    }

                    Flow {
                        width: parent.width
                        spacing: Theme.space6

                        SeriesFact {
                            label: qsTr("Status")
                            value: root.item.status || qsTr("Unknown")
                        }

                        SeriesFact {
                            label: qsTr("Network")
                            value: (root.item.seriesStudio || "") !== ""
                                ? root.item.seriesStudio
                                : (root.item.studios || []).join(", ")
                        }

                        SeriesFact {
                            label: qsTr("Seasons")
                            value: String(root.controller.seasons.length)
                        }

                        SeriesFact {
                            label: qsTr("Episodes")
                            value: root.item.recursiveItemCount > 0
                                ? String(root.item.recursiveItemCount) : "—"
                        }
                    }
                }

                Column {
                    id: seasonsBlock

                    width: parent.width
                    spacing: Theme.space3
                    visible: root.controller.hasSeasons

                    SectionHeader {
                        text: qsTr("Seasons")
                    }

                    Flow {
                        width: parent.width
                        spacing: Theme.space2

                        Repeater {
                            model: root.controller.seasons

                            Rectangle {
                                id: seasonTab

                                readonly property bool selected:
                                    root.controller.selectedSeasonId === modelData.id
                                readonly property bool focused: root.focusSection === 2
                                    && root.seasonIndex === index

                                width: Math.max(Theme.space7 * 2,
                                                seasonLabel.implicitWidth + Theme.space4 * 2)
                                height: Theme.controlHeight
                                radius: Theme.radiusPill
                                color: selected ? Theme.textPrimary : Theme.surface
                                border.width: focused ? Theme.focusRingWidth : Theme.hairlineWidth
                                border.color: focused ? Theme.focus : Theme.line

                                Text {
                                    id: seasonLabel

                                    anchors.centerIn: parent
                                    text: modelData.name
                                    color: seasonTab.selected ? Theme.background
                                                              : Theme.textSecondary
                                    font.family: Theme.fontFamily
                                    font.pixelSize: Theme.labelSize
                                    font.weight: seasonTab.selected
                                        ? Theme.weightSemiBold : Theme.weightRegular
                                    elide: Text.ElideRight
                                }

                                MouseArea {
                                    anchors.fill: parent
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: {
                                        root.seasonIndex = index
                                        root.focusSection = 2
                                        root.forceActiveFocus()
                                        root.controller.selectSeason(modelData.id)
                                    }
                                }
                            }
                        }
                    }
                }

                Column {
                    id: episodesBlock

                    width: parent.width
                    spacing: Theme.space3
                    visible: root.controller.hasSeasons || root.controller.hasEpisodes

                    SectionHeader {
                        text: qsTr("Episodes")
                    }

                    Column {
                        width: parent.width
                        spacing: Theme.space2

                        Repeater {
                            id: episodeRepeater

                            model: root.controller.episodes

                            Item {
                                id: episodeWrapper

                                required property int index
                                required property string itemId
                                required property string title
                                required property string subtitle
                                required property string overview
                                required property string imageItemId
                                required property string imageTag
                                required property string imageType
                                required property real progress
                                required property bool showProgress
                                required property bool played
                                required property real positionTicks

                                width: parent.width
                                height: episodeRow.height

                                EpisodeRow {
                                    id: episodeRow
                                    objectName: "episode-" + episodeWrapper.itemId

                                    width: episodeWrapper.width
                                    title: episodeWrapper.title
                                    subtitle: episodeWrapper.subtitle
                                    overview: episodeWrapper.overview
                                    imageSource: !root.suspended && episodeWrapper.imageTag
                                        ? app.images.build(episodeWrapper.imageItemId,
                                                           episodeWrapper.imageType, 0,
                                                           episodeWrapper.imageTag,
                                                           Theme.episodeThumbWidth,
                                                           Theme.episodeThumbHeight, 80)
                                        : ""
                                    progress: episodeWrapper.progress
                                    showProgress: episodeWrapper.showProgress
                                    watched: episodeWrapper.played
                                    focused: root.focusSection === 3
                                        && root.episodeIndex === episodeWrapper.index
                                    paused: root.scrolling

                                    onClicked: {
                                        root.episodeIndex = episodeWrapper.index
                                        root.focusSection = 3
                                        root.forceActiveFocus()
                                        root.requestEpisodePlay(episodeWrapper.itemId,
                                                                episodeWrapper.positionTicks)
                                    }
                                }
                            }
                        }
                    }
                }

                Column {
                    id: similarBlock

                    width: parent.width
                    spacing: Theme.space4
                    visible: root.controller.hasSimilar

                    SectionHeader {
                        text: qsTr("More like this")
                    }

                    ListView {
                        id: similarList

                        readonly property int edgePadding: Math.ceil(
                            Theme.posterWidth * (Theme.posterHoverScale - 1) / 2
                            + Theme.focusRingOffset + Theme.focusRingWidth)
                        readonly property int textAreaHeight: Theme.showTitlesUnderPosters
                            ? (Theme.space3 + Theme.space5 + Theme.space4) : 0

                        width: parent.width
                        height: Theme.posterHeight + textAreaHeight + edgePadding * 2
                        orientation: ListView.Horizontal
                        spacing: Theme.posterGap
                        clip: false
                        boundsBehavior: Flickable.StopAtBounds
                        model: root.controller.similar
                        currentIndex: root.similarIndex

                        delegate: MediaTile {
                            objectName: "similarItem" + index
                            y: similarList.edgePadding
                            z: root.focusSection === 4 && root.similarIndex === index ? 1 : 0
                            width: Theme.posterWidth
                            tileWidth: Theme.posterWidth
                            tileHeight: Theme.posterHeight
                            title: model.title
                            subtitle: model.subtitle
                            imageSource: !root.suspended && model.imageTag
                                ? app.images.build(model.imageItemId, model.imageType, 0,
                                                   model.imageTag, Theme.posterWidth,
                                                   Theme.posterHeight, 80)
                                : ""
                            progress: model.progress
                            showProgress: model.showProgress
                            focused: root.focusSection === 4
                                && root.similarIndex === index

                            onClicked: {
                                root.similarIndex = index
                                root.focusSection = 4
                                root.forceActiveFocus()
                                root.itemActivated(model.itemId)
                            }
                        }
                    }
                }

                Item {
                    width: parent.width
                    height: Theme.space7
                }
            }
        }
    }

    Column {
        anchors.centerIn: parent
        width: Math.min(root.width - Theme.space7 * 2, Theme.formMaxWidth)
        spacing: Theme.space3
        visible: !root.hasItem && root.controller.errorMessage !== ""

        Text {
            width: parent.width
            text: root.controller.errorMessage
            color: Theme.danger
            font.family: Theme.fontFamily
            font.pixelSize: Theme.headingSize
            font.weight: Theme.weightSemiBold
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.WordWrap
        }
    }

    Rectangle {
        id: fileInfoOverlay

        anchors.fill: parent
        color: Theme.scrimSoft
        visible: root.fileInfoOpen

        MouseArea {
            anchors.fill: parent
            onClicked: root.fileInfoOpen = false
        }

        Rectangle {
            id: fileInfoCard

            objectName: "fileInfoDialog"
            anchors.centerIn: parent
            width: Math.min(root.width - Theme.space7 * 2, Theme.detailFileInfoWidth)
            height: Math.min(root.height - Theme.space7 * 2,
                             fileInfoColumn.implicitHeight + Theme.space5 * 2)
            radius: Theme.radiusLarge
            color: Theme.surfaceRaised
            border.width: Theme.hairlineWidth
            border.color: Theme.line

            Column {
                id: fileInfoColumn

                anchors.left: parent.left
                anchors.right: parent.right
                anchors.top: parent.top
                anchors.margins: Theme.space5
                spacing: Theme.space3

                Text {
                    text: qsTr("File info")
                    color: Theme.textPrimary
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.subheadingSize
                    font.weight: Theme.weightSemiBold
                }

                Repeater {
                    model: root.item.details || []

                    Row {
                        width: parent.width
                        spacing: Theme.space4

                        Text {
                            width: Theme.detailLabelWidth
                            text: modelData.label || ""
                            color: Theme.textTertiary
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.labelSize
                        }

                        Text {
                            width: parent.width - Theme.detailLabelWidth - Theme.space4
                            text: modelData.value || ""
                            color: Theme.textPrimary
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.labelSize
                            wrapMode: Text.WordWrap
                        }
                    }
                }

                Text {
                    width: parent.width
                    visible: root.item.path !== undefined && root.item.path !== ""
                    text: root.item.path || ""
                    color: Theme.textTertiary
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.captionSize
                    wrapMode: Text.WrapAnywhere
                }

                RoundIconButton {
                    objectName: "fileInfoClose"
                    horizontalAlignment: Qt.AlignRight
                    iconName: "x"
                    label: qsTr("Close")
                    onClicked: root.fileInfoOpen = false
                }
            }
        }
    }

    Connections {
        target: root.controller

        function onSelectedSeasonIdChanged() {
            root.episodeIndex = 0
            for (let i = 0; i < root.controller.seasons.length; ++i) {
                if (root.controller.seasons[i].id === root.controller.selectedSeasonId) {
                    root.seasonIndex = i
                    break
                }
            }
        }

        function onPlayRequested(itemId, startTicks) {
            root.beginPlay(itemId, startTicks)
        }

    }

    FocusScope {
        id: addToPlaylistDialog

        objectName: "addToPlaylistDialog"

        anchors.fill: parent
        visible: root.addToPlaylistOpen
        enabled: visible

        function activateOption() {
            root.confirmAddToPlaylist()
        }

        onVisibleChanged: {
            if (visible) {
                forceActiveFocus()
            }
        }

        Keys.onEscapePressed: {
            if (root.addToPlaylistNewMode) {
                root.addToPlaylistNewMode = false
            } else {
                root.closeAddToPlaylist()
            }
        }
        Keys.onUpPressed: {
            if (!root.addToPlaylistNewMode) {
                root.addToPlaylistIndex = Math.max(0, root.addToPlaylistIndex - 1)
            }
        }
        Keys.onDownPressed: {
            if (!root.addToPlaylistNewMode) {
                root.addToPlaylistIndex = Math.min(root.addToPlaylistOptions.length - 1,
                                                   root.addToPlaylistIndex + 1)
            }
        }
        Keys.onReturnPressed: {
            if (!root.addToPlaylistNewMode) {
                activateOption()
            }
        }
        Keys.onEnterPressed: {
            if (!root.addToPlaylistNewMode) {
                activateOption()
            }
        }

        Rectangle {
            anchors.fill: parent
            color: Theme.scrim
            opacity: Theme.opacityMuted
        }

        MouseArea {
            anchors.fill: parent
            onClicked: root.closeAddToPlaylist()
        }

        Rectangle {
            anchors.centerIn: parent
            width: Math.min(parent.width - Theme.space7 * 2, Theme.formMaxWidth)
            height: addContent.implicitHeight + Theme.space6 * 2
            radius: Theme.radiusLarge
            color: Theme.surfaceRaised
            border.width: Theme.hairlineWidth
            border.color: Theme.line

            Column {
                id: addContent

                anchors.centerIn: parent
                width: parent.width - Theme.space6 * 2
                spacing: Theme.space3

                Text {
                    width: parent.width
                    text: root.addToPlaylistNewMode
                        ? qsTr("New playlist")
                        : qsTr("Add to playlist")
                    color: Theme.textPrimary
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.headingSize
                    font.weight: Theme.weightSemiBold
                }

                Repeater {
                    model: root.addToPlaylistOptions

                    Rectangle {
                        id: optionRow

                        required property int index
                        required property var modelData

                        readonly property bool focused: !root.addToPlaylistNewMode
                            && root.addToPlaylistIndex === index
                        readonly property bool isNew: modelData.id === ""

                        objectName: "addToPlaylistOption" + index
                        width: addContent.width
                        height: Theme.controlHeight
                        radius: Theme.radiusMedium
                        visible: !root.addToPlaylistNewMode
                        color: focused ? Theme.surfaceHover
                            : optionMouse.containsMouse ? Theme.surface
                            : Theme.transparent
                        border.width: focused ? Theme.focusRingWidth : 0
                        border.color: Theme.focus

                        Text {
                            anchors.left: parent.left
                            anchors.leftMargin: Theme.space3
                            anchors.verticalCenter: parent.verticalCenter
                            text: modelData.name
                            color: Theme.textPrimary
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.bodySize
                            font.weight: optionRow.isNew
                                ? Theme.weightMedium : Theme.weightRegular
                        }

                        Text {
                            anchors.right: parent.right
                            anchors.rightMargin: Theme.space3
                            anchors.verticalCenter: parent.verticalCenter
                            visible: !optionRow.isNew && modelData.count > 0
                            text: modelData.count === 1
                                ? qsTr("1 item")
                                : qsTr("%1 items").arg(modelData.count)
                            color: Theme.textTertiary
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.captionSize
                        }

                        MouseArea {
                            id: optionMouse

                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: {
                                root.addToPlaylistIndex = optionRow.index
                                root.confirmAddToPlaylist()
                            }
                        }
                    }
                }

                Column {
                    width: parent.width
                    spacing: Theme.space3
                    visible: root.addToPlaylistNewMode

                    RilfinTextField {
                        id: playlistNameField

                        objectName: "newPlaylistNameField"
                        width: parent.width
                        placeholderText: qsTr("Playlist name")
                        accessibleName: qsTr("Playlist name")
                        onAccepted: root.confirmCreatePlaylist()
                        onEscapePressed: root.addToPlaylistNewMode = false
                    }

                    Row {
                        width: parent.width
                        spacing: Theme.space3

                        RilfinButton {
                            objectName: "createPlaylistFromDetailButton"
                            width: (parent.width - Theme.space3) / 2
                            text: qsTr("Create")
                            onClicked: root.confirmCreatePlaylist()
                        }

                        RilfinButton {
                            objectName: "cancelCreatePlaylistButton"
                            width: (parent.width - Theme.space3) / 2
                            text: qsTr("Cancel")
                            onClicked: root.addToPlaylistNewMode = false
                        }
                    }
                }

                RilfinButton {
                    objectName: "closeAddToPlaylistButton"
                    width: parent.width
                    text: qsTr("Cancel")
                    visible: !root.addToPlaylistNewMode
                    onClicked: root.closeAddToPlaylist()
                }
            }
        }
    }

    Rectangle {
        id: statusToast

        objectName: "detailStatusToast"

        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: Theme.space6
        width: statusLabel.implicitWidth + Theme.space5 * 2
        height: Theme.controlHeight
        radius: Theme.radiusPill
        color: Theme.surfaceRaised
        border.width: Theme.hairlineWidth
        border.color: Theme.line
        visible: root.statusText !== ""
        z: 10

        Text {
            id: statusLabel

            anchors.centerIn: parent
            text: root.statusText
            color: Theme.textPrimary
            font.family: Theme.fontFamily
            font.pixelSize: Theme.labelSize
            font.weight: Theme.weightMedium
        }

        Timer {
            interval: 2500
            running: statusToast.visible
            repeat: false
            onTriggered: root.statusText = ""
        }
    }

    Connections {
        target: app.playlists

        function onOperationFinished(ok, message) {
            if (!ok && message !== "") {
                root.statusText = message
            }
        }
    }

    ResumeDialog {
        anchors.fill: parent
        opened: root.resumeDialogOpen
        message: qsTr("Resume from %1, or start from the beginning?").arg(
                     RilfinTime.formatTicks(root.pendingStartTicks))
        resumeText: qsTr("Resume")
        startOverText: qsTr("Start over")
        onResumeClicked: {
            root.resumeDialogOpen = false
            root.playRequested(root.pendingItemId, root.pendingStartTicks)
        }
        onStartOverClicked: {
            root.resumeDialogOpen = false
            root.playRequested(root.pendingItemId, 0)
        }
        onCancelled: root.resumeDialogOpen = false
    }

    Component.onCompleted: {
        if (visible) {
            resetView()
        }
    }

    component MetaPill: Rectangle {
        id: pill

        property string text: ""

        visible: text !== ""
        width: pillLabel.implicitWidth + Theme.detailMetaPillPadding * 2
        height: Theme.detailMetaPillHeight
        radius: Theme.radiusPill
        color: Theme.pillBackground
        border.width: Theme.hairlineWidth
        border.color: Theme.lineStrong

        Text {
            id: pillLabel

            anchors.centerIn: parent
            text: pill.text
            color: Theme.heroTextSecondary
            font.family: Theme.fontFamily
            font.pixelSize: Theme.captionSize
            font.weight: Theme.weightMedium
        }
    }

    component RoundIconButton: Item {
        id: control

        property string iconName: "play"
        property string label: ""
        property bool focused: false
        property bool active: false
        property int horizontalAlignment: Qt.AlignLeft

        signal clicked()

        width: Theme.detailRoundButtonSize
        height: Theme.detailRoundButtonSize
        visible: true
        Accessible.role: Accessible.Button
        Accessible.name: control.label
        Accessible.focusable: true
        Accessible.onPressAction: control.clicked()

        Rectangle {
            anchors.fill: parent
            radius: width / 2
            color: control.active ? Theme.accent
                : mouse.containsMouse ? Theme.surfaceHover : Theme.surface
            border.width: control.focused ? Theme.focusRingWidth : Theme.hairlineWidth
            border.color: control.focused ? Theme.focusRing : Theme.line

            Icon {
                anchors.centerIn: parent
                name: control.iconName
                size: Theme.iconSize
                color: control.active ? Theme.accentText : Theme.textPrimary
            }
        }

        Rectangle {
            id: tooltip

            readonly property bool shown: delayTimer.armed && mouse.containsMouse
                && control.label !== ""

            anchors.top: parent.bottom
            anchors.topMargin: Theme.space2
            anchors.horizontalCenter: parent.horizontalCenter
            width: tooltipText.implicitWidth + Theme.space4 * 2
            height: Theme.space6
            radius: Theme.radiusMedium
            color: Theme.surfaceRaised
            border.width: Theme.hairlineWidth
            border.color: Theme.line
            visible: shown
            z: 100

            Text {
                id: tooltipText

                anchors.centerIn: parent
                text: control.label
                color: Theme.textPrimary
                font.family: Theme.fontFamily
                font.pixelSize: Theme.captionSize
            }
        }

        Timer {
            id: delayTimer

            property bool armed: false

            interval: 400
            running: mouse.containsMouse
            onTriggered: armed = true
            onRunningChanged: {
                if (!running) {
                    armed = false
                }
            }
        }

        MouseArea {
            id: mouse

            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: {
                root.forceActiveFocus()
                control.clicked()
            }
        }
    }

    component PrimaryAction: Item {
        id: control

        property string label: ""
        property bool focused: false
        property real progress: 0
        property bool showProgress: false

        signal clicked()

        height: Theme.detailPrimaryHeight
        implicitWidth: Math.max(Theme.detailPrimaryMinWidth,
                                primaryLabel.implicitWidth + Theme.space6 * 2
                                    + Theme.iconSize)

        Rectangle {
            id: primaryBackground

            anchors.fill: parent
            radius: Theme.radiusPill
            color: !control.enabled ? Theme.surface
                : mouse.containsMouse ? Qt.lighter(Theme.accent, 1.08) : Theme.accent
            border.width: control.focused ? Theme.focusRingWidth : 0
            border.color: Theme.focusRing

            Row {
                anchors.centerIn: parent
                spacing: Theme.space2

                Icon {
                    anchors.verticalCenter: parent.verticalCenter
                    name: "play"
                    size: Theme.iconSize
                    color: control.enabled ? Theme.accentText : Theme.textDisabled
                }

                Text {
                    id: primaryLabel

                    anchors.verticalCenter: parent.verticalCenter
                    text: control.label
                    color: control.enabled ? Theme.accentText : Theme.textDisabled
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.bodySize
                    font.weight: Theme.weightSemiBold
                }
            }

            Rectangle {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                anchors.margins: Theme.space1
                height: Theme.progressBarHeight
                radius: Theme.radiusPill
                color: Theme.progressTrackOnLight
                visible: control.showProgress

                Rectangle {
                    anchors.left: parent.left
                    anchors.top: parent.top
                    anchors.bottom: parent.bottom
                    width: parent.width * Math.max(0, Math.min(1, control.progress))
                    radius: Theme.radiusPill
                    color: Theme.accentText
                }
            }
        }

        MouseArea {
            id: mouse

            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: {
                if (!control.enabled) {
                    return
                }
                root.forceActiveFocus()
                control.clicked()
            }
        }
    }

    Timer {
        id: scrollIdleTimer
        interval: Theme.wheelScrollActivityTimeout
        repeat: false
        onTriggered: root.scrolling = false
    }

    component SectionHeader: Text {
        color: Theme.textPrimary
        font.family: Theme.fontFamily
        font.pixelSize: Theme.subheadingSize
        font.weight: Theme.weightSemiBold
        font.letterSpacing: Theme.headingLetterSpacing
    }

    component SeriesFact: Column {
        property string label: ""
        property string value: ""

        spacing: Theme.space1

        Text {
            text: parent.label
            color: Theme.textTertiary
            font.family: Theme.fontFamily
            font.pixelSize: Theme.captionSize
            font.weight: Theme.weightMedium
        }

        Text {
            text: parent.value !== "" ? parent.value : "—"
            color: Theme.textPrimary
            font.family: Theme.fontFamily
            font.pixelSize: Theme.labelSize
            font.weight: Theme.weightMedium
        }
    }
}
