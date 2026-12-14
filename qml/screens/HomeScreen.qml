import QtQuick
import Rilfin

Item {
    id: homeScreen

    objectName: "homeScreen"

    property var home: app.home
    property bool suspended: false
    property int focusRow: -1
    property int focusIndex: 0
    property int heroIndex: 0
    property var focusableRows: []

    readonly property bool contentActive: contentScope.activeFocus
    readonly property int heroHeight: Math.min(height * Theme.heroHeightRatio, Theme.heroMaxHeight)

    signal requestRailFocus()
    signal itemActivated(string itemId)

    function collectRows() {
        const rows = []
        if (continueRow.itemCount > 0) {
            rows.push(continueRow)
        }
        if (nextUpRow.itemCount > 0) {
            rows.push(nextUpRow)
        }
        if (favoritesRow.itemCount > 0) {
            rows.push(favoritesRow)
        }
        for (let i = 0; i < latestRepeater.count; ++i) {
            const wrapper = latestRepeater.itemAt(i)
            if (wrapper && wrapper.rowItem && wrapper.rowItem.itemCount > 0) {
                rows.push(wrapper.rowItem)
            }
        }
        return rows
    }

    function rebuildRows() {
        const rows = collectRows()
        focusableRows = rows
        if (focusRow >= rows.length) {
            focusRow = rows.length > 0 ? rows.length - 1 : -1
            focusIndex = 0
        }
        Qt.callLater(updateActiveRows)
    }

    function focusContent() {
        contentScope.forceActiveFocus()
        if (focusableRows.length === 0) {
            focusRow = -1
            focusIndex = 0
        }
        ensureVisible()
    }

    function focusLibrary(libraryId) {
        for (let i = 0; i < focusableRows.length; ++i) {
            if (focusableRows[i].libraryId === libraryId) {
                focusRow = i
                focusIndex = 0
                contentScope.forceActiveFocus()
                ensureVisible()
                return
            }
        }
        focusContent()
    }

    function scheduleActiveRows() {
        if (!activeRowsTimer.running) {
            activeRowsTimer.start()
        }
    }

    function scrollByPixels(pixels) {
        const maxY = Math.max(0, flick.contentHeight - flick.height)
        const target = Math.max(0, Math.min(maxY, flick.contentY + pixels))
        wheelAnimation.stop()
        wheelAnimation.from = flick.contentY
        wheelAnimation.to = target
        wheelAnimation.start()
    }

    function handleWheel(event) {
        const pixelDelta = event.pixelDelta ? event.pixelDelta.y : 0
        if (pixelDelta !== 0) {
            wheelAnimation.stop()
            const maxY = Math.max(0, flick.contentHeight - flick.height)
            flick.contentY = Math.max(0, Math.min(maxY, flick.contentY - pixelDelta))
            event.accepted = true
            return
        }
        const angleDelta = event.angleDelta ? event.angleDelta.y : 0
        if (angleDelta !== 0) {
            const notches = angleDelta / 120.0
            const rowStep = Theme.posterHeight + Theme.space6 + Theme.space4 + Theme.space5
            scrollByPixels(-notches * rowStep * Theme.wheelScrollRowsHome
                           * Theme.wheelScrollSpeedMultiplier)
            event.accepted = true
        }
    }

    function updateActiveRows() {
        if (!visible) {
            return
        }

        const buffer = Theme.space7 * 4
        const viewTop = flick.contentY
        const viewBottom = viewTop + flick.height
        const rows = [continueRow, nextUpRow, favoritesRow]
        for (let i = 0; i < latestRepeater.count; ++i) {
            const wrapper = latestRepeater.itemAt(i)
            if (wrapper && wrapper.rowItem) {
                rows.push(wrapper.rowItem)
            }
        }

        for (let i = 0; i < rows.length; ++i) {
            const row = rows[i]
            if (!row) {
                continue
            }
            row.updateVisibility()
            const top = row.mapToItem(column, 0, 0).y
            const bottom = top + row.height
            row.active = bottom > viewTop - buffer && top < viewBottom + buffer
        }
    }

    function setFocus(row, index) {
        const rowIndex = focusableRows.indexOf(row)
        if (rowIndex < 0) {
            return
        }
        focusRow = rowIndex
        focusIndex = Math.max(0, Math.min(index, row.itemCount - 1))
        contentScope.forceActiveFocus()
        ensureVisible()
    }

    function ensureVisible() {
        if (focusRow === -1) {
            flick.contentY = 0
            return
        }

        const row = focusableRows[focusRow]
        if (!row) {
            return
        }

        const point = row.mapToItem(column, 0, 0)
        const top = point.y
        const bottom = top + row.height
        const margin = Theme.space4

        wheelAnimation.stop()
        if (top < flick.contentY + margin) {
            flick.contentY = Math.max(0, top - margin)
        } else if (bottom > flick.contentY + flick.height - margin) {
            flick.contentY = Math.min(Math.max(0, flick.contentHeight - flick.height),
                                      bottom - flick.height + margin)
        }
    }

    function activateRow(row, index) {
        if (!row || !row.sourceModel || row.itemCount <= 0) {
            return
        }
        const itemId = row.sourceModel.itemIdAt(index)
        if (itemId !== "") {
            itemActivated(itemId)
        }
    }

    function currentHeroItemId() {
        const items = home.heroItems
        if (items && heroIndex >= 0 && heroIndex < items.length) {
            return items[heroIndex].itemId || ""
        }
        return home.hero.itemId || ""
    }

    function selectHero(index) {
        if (!home.heroItems || home.heroItems.length === 0) {
            return
        }
        heroIndex = Math.max(0, Math.min(home.heroItems.length - 1, index))
        heroTimer.restart()
    }

    function activateFocused() {
        if (focusRow === -1) {
            const heroItemId = currentHeroItemId()
            if (heroItemId !== "") {
                itemActivated(heroItemId)
            }
            return
        }
        if (focusRow < 0 || focusRow >= focusableRows.length) {
            return
        }
        activateRow(focusableRows[focusRow], focusIndex)
    }

    Rectangle {
        anchors.fill: parent
        color: Theme.background
    }

    Flickable {
        id: flick

        objectName: "homeFlickable"

        anchors.fill: parent
        contentWidth: width
        contentHeight: column.implicitHeight
        clip: true
        boundsBehavior: Flickable.StopAtBounds

        onContentYChanged: homeScreen.scheduleActiveRows()
        onHeightChanged: homeScreen.scheduleActiveRows()
        onContentHeightChanged: homeScreen.scheduleActiveRows()
        onMovementStarted: wheelAnimation.stop()
        onMovementEnded: homeScreen.scheduleActiveRows()

        WheelHandler {
            acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
            blocking: true
            onWheel: (event) => homeScreen.handleWheel(event)
        }

        NumberAnimation {
            id: wheelAnimation
            target: flick
            property: "contentY"
            duration: Theme.wheelScrollDuration
            easing.type: Theme.easeOut
        }

        Column {
            id: column

            width: flick.width

            HeroBanner {
                id: heroBanner

                width: parent.width
                height: homeScreen.heroHeight
                hero: homeScreen.home.heroItems.length > 0
                    ? homeScreen.home.heroItems[homeScreen.heroIndex]
                    : homeScreen.home.hero
                heroCount: homeScreen.home.heroItems.length
                heroIndex: homeScreen.heroIndex
                suspended: homeScreen.suspended
                focused: homeScreen.contentActive && homeScreen.focusRow === -1
                visible: hasHero
                onActionClicked: homeScreen.activateFocused()
                onHeroSelected: (index) => homeScreen.selectHero(index)
            }

            Skeleton {
                width: parent.width
                height: homeScreen.heroHeight
                cornerRadius: 0
                visible: !heroBanner.visible && homeScreen.home.loading
            }

            Item {
                width: 1
                height: (heroBanner.visible || homeScreen.home.loading)
                    ? Theme.space6
                    : Theme.space7
            }

            Item {
                id: rowsArea

                width: column.width
                height: rowsColumn.implicitHeight + Theme.space7

                Column {
                    id: rowsColumn

                    x: Theme.pageMargin
                    width: parent.width - Theme.pageMargin * 2
                    spacing: Theme.space7

                    MediaRow {
                        id: continueRow

                        width: rowsColumn.width
                        title: qsTr("Continue Watching")
                        sourceModel: homeScreen.home.continueWatching
                        loading: sourceModel ? sourceModel.loading : false
                        kind: "thumb"
                        suspended: homeScreen.suspended
                        hasFocus: homeScreen.contentActive
                            && homeScreen.focusRow === homeScreen.focusableRows.indexOf(continueRow)
                        focusedIndex: hasFocus ? homeScreen.focusIndex : 0

                        onItemCountChanged: homeScreen.rebuildRows()
                        onItemClicked: (index) => { homeScreen.setFocus(continueRow, index); homeScreen.activateRow(continueRow, index) }
                    }

                    MediaRow {
                        id: nextUpRow

                        width: rowsColumn.width
                        title: qsTr("Next Up")
                        sourceModel: homeScreen.home.nextUp
                        loading: sourceModel ? sourceModel.loading : false
                        kind: "thumb"
                        suspended: homeScreen.suspended
                        hasFocus: homeScreen.contentActive
                            && homeScreen.focusRow === homeScreen.focusableRows.indexOf(nextUpRow)
                        focusedIndex: hasFocus ? homeScreen.focusIndex : 0

                        onItemCountChanged: homeScreen.rebuildRows()
                        onItemClicked: (index) => { homeScreen.setFocus(nextUpRow, index); homeScreen.activateRow(nextUpRow, index) }
                    }

                    MediaRow {
                        id: favoritesRow

                        width: rowsColumn.width
                        title: qsTr("Favorites")
                        sourceModel: homeScreen.home.favorites
                        loading: sourceModel ? sourceModel.loading : false
                        kind: "poster"
                        suspended: homeScreen.suspended
                        hasFocus: homeScreen.contentActive
                            && homeScreen.focusRow === homeScreen.focusableRows.indexOf(favoritesRow)
                        focusedIndex: hasFocus ? homeScreen.focusIndex : 0

                        onItemCountChanged: homeScreen.rebuildRows()
                        onItemClicked: (index) => { homeScreen.setFocus(favoritesRow, index); homeScreen.activateRow(favoritesRow, index) }
                    }

                    Repeater {
                        id: latestRepeater

                        model: homeScreen.home.latestRows

                        delegate: Item {
                            id: latestWrapper

                            required property int index
                            required property string libraryId
                            required property string libraryName
                            required property var itemsModel

                            readonly property bool hasContent: rowItem.itemCount > 0
                                || rowItem.loading

                            width: rowsColumn.width
                            height: hasContent ? rowItem.height : 0
                            visible: hasContent

                            property Item rowItem: mediaRow

                            MediaRow {
                                id: mediaRow

                                width: latestWrapper.width
                                visible: true
                                manageVisibility: false
                                title: qsTr("Latest in %1").arg(latestWrapper.libraryName)
                                sourceModel: latestWrapper.itemsModel
                                loading: sourceModel ? sourceModel.loading : false
                                kind: "poster"
                                libraryId: latestWrapper.libraryId
                                suspended: homeScreen.suspended
                                hasFocus: homeScreen.contentActive
                                    && homeScreen.focusRow === homeScreen.focusableRows.indexOf(mediaRow)
                                focusedIndex: hasFocus ? homeScreen.focusIndex : 0

                                onItemClicked: (index) => { homeScreen.setFocus(mediaRow, index); homeScreen.activateRow(mediaRow, index) }
                            }

                            Connections {
                                target: mediaRow

                                function onItemCountChanged() {
                                    homeScreen.rebuildRows()
                                }
                            }
                        }

                        onCountChanged: homeScreen.rebuildRows()
                    }
                }
            }
        }
    }

    Column {
        anchors.centerIn: parent
        width: Math.min(homeScreen.width - Theme.space7 * 2, Theme.formMaxWidth)
        spacing: Theme.space3
        visible: !homeScreen.home.loading
            && !heroBanner.hasHero
            && homeScreen.focusableRows.length === 0

        Text {
            width: parent.width
            text: homeScreen.home.errorMessage !== ""
                ? homeScreen.home.errorMessage
                : qsTr("Nothing here yet")
            color: Theme.textPrimary
            font.family: Theme.fontFamily
            font.pixelSize: Theme.headingSize
            font.weight: Theme.weightSemiBold
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.WordWrap
        }

        Text {
            width: parent.width
            visible: homeScreen.home.errorMessage === ""
            text: qsTr("Add media to your Jellyfin library and refresh.")
            color: Theme.textSecondary
            font.family: Theme.fontFamily
            font.pixelSize: Theme.bodySize
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.WordWrap
        }
    }

    Timer {
        id: heroTimer

        interval: 8000
        repeat: true
        running: homeScreen.visible && !homeScreen.suspended
            && Theme.homeHeroAutoRotate
            && homeScreen.home.heroItems.length > 1
            && !heroBanner.hovered
            && !(homeScreen.contentActive && homeScreen.focusRow === -1)

        onTriggered: {
            homeScreen.heroIndex = (homeScreen.heroIndex + 1)
                % homeScreen.home.heroItems.length
        }
    }

    Timer {
        id: activeRowsTimer
        interval: Theme.scrollThrottleInterval
        repeat: false
        onTriggered: homeScreen.updateActiveRows()
    }

    FocusScope {
        id: contentScope

        objectName: "homeContentScope"

        anchors.fill: parent
        focus: true

        Keys.onUpPressed: {
            if (homeScreen.focusRow === -1) {
                homeScreen.requestRailFocus()
            } else if (homeScreen.focusRow > 0) {
                homeScreen.focusRow -= 1
                homeScreen.focusIndex = Math.min(homeScreen.focusIndex,
                                                 homeScreen.focusableRows[homeScreen.focusRow].itemCount - 1)
                homeScreen.ensureVisible()
            } else {
                homeScreen.focusRow = -1
                homeScreen.ensureVisible()
            }
        }

        Keys.onDownPressed: {
            if (homeScreen.focusRow === -1) {
                if (homeScreen.focusableRows.length > 0) {
                    homeScreen.focusRow = 0
                    homeScreen.focusIndex = Math.min(homeScreen.focusIndex,
                                                     homeScreen.focusableRows[0].itemCount - 1)
                    homeScreen.ensureVisible()
                }
            } else if (homeScreen.focusRow < homeScreen.focusableRows.length - 1) {
                homeScreen.focusRow += 1
                homeScreen.focusIndex = Math.min(homeScreen.focusIndex,
                                                 homeScreen.focusableRows[homeScreen.focusRow].itemCount - 1)
                homeScreen.ensureVisible()
            }
        }

        Keys.onLeftPressed: {
            if (homeScreen.focusRow >= 0) {
                homeScreen.focusIndex = Math.max(0, homeScreen.focusIndex - 1)
            }
        }

        Keys.onRightPressed: {
            if (homeScreen.focusRow >= 0) {
                const row = homeScreen.focusableRows[homeScreen.focusRow]
                homeScreen.focusIndex = Math.min(row.itemCount - 1, homeScreen.focusIndex + 1)
            }
        }

        Keys.onReturnPressed: homeScreen.activateFocused()
        Keys.onEnterPressed: homeScreen.activateFocused()
        Keys.onPressed: (event) => {
            if (event.key === Qt.Key_R
                && (event.modifiers & (Qt.ControlModifier | Qt.AltModifier
                                       | Qt.ShiftModifier | Qt.MetaModifier)) === 0) {
                homeScreen.home.refreshQuietly()
                event.accepted = true
            }
        }
    }

    onVisibleChanged: {
        if (visible) {
            rebuildRows()
            updateActiveRows()
            Qt.callLater(function() {
                updateActiveRows()
                ensureVisible()
            })
        }
    }

    Component.onCompleted: {
        rebuildRows()
        if (visible && focusableRows.length > 0) {
            focusContent()
        }
    }

    Connections {
        target: homeScreen.home

        function onHeroChanged() {
            if (!homeScreen.home.heroItems
                || homeScreen.heroIndex >= homeScreen.home.heroItems.length) {
                homeScreen.heroIndex = 0
            }
            homeScreen.rebuildRows()
        }
    }

}
