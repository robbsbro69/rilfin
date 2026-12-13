import QtQuick
import Rilfin

FocusScope {
    id: root

    objectName: "libraryScreen"

    property var controller: app.library
    property bool suspended: false
    property int focusSection: 1
    property int focusIndex: 0
    property int chipFocus: 0
    property bool sortMenuOpen: false
    property int sortMenuIndex: 0
    property bool filterPanelOpen: false
    property var pendingGenres: []
    property var pendingTags: []
    property var pendingYears: []
    property var pendingRatings: []
    property real pendingMinRating: 0
    property string refreshAnchorId: ""

    signal itemActivated(string itemId)
    signal requestRailFocus()

    readonly property var filterOptions: [
        { value: "all", label: qsTr("All") },
        { value: "unwatched", label: qsTr("Unwatched") },
        { value: "watched", label: qsTr("Watched") }
    ]
    readonly property var sortOptions: [
        { value: "title", label: qsTr("Title") },
        { value: "dateAdded", label: qsTr("Date added") },
        { value: "year", label: qsTr("Year") },
        { value: "rating", label: qsTr("Rating") }
    ]
    readonly property var minRatingOptions: [
        { value: 0, label: qsTr("Any") },
        { value: 6, label: "6+" },
        { value: 7, label: "7+" },
        { value: 8, label: "8+" },
        { value: 9, label: "9+" }
    ]

    function load(libraryId, libraryName, collectionType) {
        if (controller.libraryId !== libraryId) {
            focusIndex = 0
            controller.load(libraryId, libraryName, collectionType)
        }
    }

    function focusContent() {
        forceActiveFocus()
        focusSection = 1
        Qt.callLater(function() { mediaGrid.ensureVisible(focusIndex) })
    }

    function restoreFocus() {
        forceActiveFocus()
        focusSection = 1
        Qt.callLater(function() { mediaGrid.ensureVisible(focusIndex) })
    }

    function activateItem(index) {
        if (index < 0 || index >= controller.items.count) {
            return
        }
        focusIndex = index
        const itemId = controller.items.itemIdAt(index)
        if (itemId !== "") {
            itemActivated(itemId)
        }
    }

    function applyFilter(value) {
        controller.filter = value
        focusIndex = 0
    }

    function applySort(value) {
        controller.sort = value
        focusIndex = 0
    }

    function sortLabel() {
        for (let i = 0; i < sortOptions.length; ++i) {
            if (sortOptions[i].value === controller.sort) {
                return sortOptions[i].label
            }
        }
        return sortOptions[0].label
    }

    function sortIndex() {
        for (let i = 0; i < sortOptions.length; ++i) {
            if (sortOptions[i].value === controller.sort) {
                return i
            }
        }
        return 0
    }

    function openSortMenu() {
        sortMenuIndex = sortIndex()
        sortMenuOpen = true
    }

    function activateSortMenu(index) {
        if (index < sortOptions.length) {
            applySort(sortOptions[index].value)
        } else if (index === sortOptions.length) {
            controller.sortDescending = false
        } else {
            controller.sortDescending = true
        }
        sortMenuOpen = false
    }

    function activateChip(index) {
        if (index < filterOptions.length) {
            applyFilter(filterOptions[index].value)
        } else if (index === filterOptions.length) {
            openFilters()
        } else if (index === filterOptions.length + 1) {
            refreshContent()
        } else {
            openSortMenu()
        }
    }

    function togglePending(list, value) {
        const next = list.slice()
        const index = next.indexOf(value)
        if (index >= 0) {
            next.splice(index, 1)
        } else {
            next.push(value)
        }
        return next
    }

    function openFilters() {
        pendingGenres = controller.selectedGenres.slice()
        pendingTags = controller.selectedTags.slice()
        pendingYears = controller.selectedYears.slice()
        pendingRatings = controller.selectedOfficialRatings.slice()
        pendingMinRating = controller.minCommunityRating
        filterPanelOpen = true
        sortMenuOpen = false
        Qt.callLater(function() { filterFocus.forceActiveFocus() })
    }

    function closeFilters() {
        filterPanelOpen = false
        focusContent()
    }

    function applyPendingFilters() {
        controller.applyFilters(pendingGenres, pendingTags, pendingYears,
                                pendingRatings, pendingMinRating)
        filterPanelOpen = false
        focusIndex = 0
        focusContent()
    }

    function clearPendingFilters() {
        pendingGenres = []
        pendingTags = []
        pendingYears = []
        pendingRatings = []
        pendingMinRating = 0
        controller.clearFilters()
        filterPanelOpen = false
        focusIndex = 0
        focusContent()
    }

    function refreshContent() {
        if (controller.loading) {
            return
        }
        refreshAnchorId = controller.items.itemIdAt(focusIndex)
        controller.refreshQuietly()
    }

    function restoreRefreshFocus() {
        if (refreshAnchorId === "") {
            return
        }
        const index = controller.items.indexOfItemId(refreshAnchorId)
        if (index >= 0) {
            focusIndex = index
        } else {
            focusIndex = Math.max(0, Math.min(controller.items.count - 1, focusIndex))
        }
        refreshAnchorId = ""
        Qt.callLater(function() {
            mediaGrid.ensureVisible(focusIndex)
        })
    }

    function filterSelected(value) {
        return controller.filter === value
    }

    Keys.onPressed: (event) => {
        if (filterPanelOpen) {
            if (event.key === Qt.Key_Escape || event.key === Qt.Key_Backspace) {
                closeFilters()
                event.accepted = true
                return
            }
            if (event.key === Qt.Key_Tab || event.key === Qt.Key_Backtab) {
                return
            }
            event.accepted = true
            return
        }
        if (event.key === Qt.Key_R && !sortMenuOpen
            && (event.modifiers & (Qt.ControlModifier | Qt.AltModifier
                                   | Qt.ShiftModifier | Qt.MetaModifier)) === 0) {
            refreshContent()
            event.accepted = true
            return
        }
        if (sortMenuOpen) {
            if (event.key === Qt.Key_Escape || event.key === Qt.Key_Backspace) {
                sortMenuOpen = false
            } else if (event.key === Qt.Key_Up) {
                sortMenuIndex = Math.max(0, sortMenuIndex - 1)
            } else if (event.key === Qt.Key_Down) {
                sortMenuIndex = Math.min(sortOptions.length + 1, sortMenuIndex + 1)
            } else if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter) {
                activateSortMenu(sortMenuIndex)
            }
            event.accepted = true
            return
        }
        if (event.key === Qt.Key_Escape || event.key === Qt.Key_Backspace) {
            requestRailFocus()
            event.accepted = true
        } else if (event.key === Qt.Key_Up) {
            if (focusSection === 1) {
                if (focusIndex >= mediaGrid.columns) {
                    focusIndex -= mediaGrid.columns
                } else {
                    focusSection = 0
                }
            } else {
                focusSection = 0
            }
            if (focusSection === 1) {
                mediaGrid.ensureVisible(focusIndex)
            }
            event.accepted = true
        } else if (event.key === Qt.Key_Down) {
            if (focusSection === 0) {
                focusSection = 1
            } else if (focusIndex + mediaGrid.columns < controller.items.count) {
                focusIndex += mediaGrid.columns
            }
            if (focusSection === 1) {
                mediaGrid.ensureVisible(focusIndex)
            }
            event.accepted = true
        } else if (event.key === Qt.Key_Left) {
            if (focusSection === 0) {
                chipFocus = Math.max(0, chipFocus - 1)
            } else {
                focusIndex = Math.max(0, focusIndex - 1)
                mediaGrid.ensureVisible(focusIndex)
            }
            event.accepted = true
        } else if (event.key === Qt.Key_Right) {
            if (focusSection === 0) {
                chipFocus = Math.min(filterOptions.length + 2, chipFocus + 1)
            } else {
                focusIndex = Math.min(controller.items.count - 1, focusIndex + 1)
                mediaGrid.ensureVisible(focusIndex)
            }
            event.accepted = true
        } else if (event.key === Qt.Key_PageDown) {
            focusSection = 1
            focusIndex = Math.min(controller.items.count - 1,
                                 focusIndex + mediaGrid.columns * 2)
            mediaGrid.ensureVisible(focusIndex)
            event.accepted = true
        } else if (event.key === Qt.Key_PageUp) {
            focusSection = 1
            focusIndex = Math.max(0, focusIndex - mediaGrid.columns * 2)
            mediaGrid.ensureVisible(focusIndex)
            event.accepted = true
        } else if (event.key === Qt.Key_Home) {
            focusSection = 1
            focusIndex = 0
            mediaGrid.ensureVisible(focusIndex)
            event.accepted = true
        } else if (event.key === Qt.Key_End) {
            focusSection = 1
            focusIndex = Math.max(0, controller.items.count - 1)
            mediaGrid.ensureVisible(focusIndex)
            event.accepted = true
        } else if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter) {
            if (focusSection === 0) {
                activateChip(chipFocus)
            } else {
                activateItem(focusIndex)
            }
            event.accepted = true
        }
    }

    Rectangle {
        anchors.fill: parent
        color: Theme.background
    }

    Item {
        id: header

        z: 2
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.leftMargin: Theme.space6
        anchors.rightMargin: Theme.space6
        anchors.topMargin: Theme.space5
        height: headerColumn.implicitHeight

        Column {
            id: headerColumn

            width: parent.width
            spacing: Theme.space4

            Row {
                width: parent.width
                spacing: Theme.space3

                Text {
                    id: titleText

                    text: root.controller.libraryName
                    color: Theme.textPrimary
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.displaySize
                    font.weight: Theme.weightBold
                    font.letterSpacing: Theme.heroTitleLetterSpacing
                    elide: Text.ElideRight
                    maximumLineCount: 1
                }

                Text {
                    anchors.baseline: titleText.baseline
                    text: root.controller.totalCount > 0
                        ? (root.controller.totalCount === 1
                            ? qsTr("1 title")
                            : qsTr("%1 titles").arg(root.controller.totalCount))
                        : ""
                    color: Theme.textTertiary
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.labelSize
                    font.weight: Theme.weightMedium
                }
            }

            Item {
                width: parent.width
                height: Theme.controlHeight

                Rectangle {
                    id: filterSegment

                    anchors.left: parent.left
                    anchors.verticalCenter: parent.verticalCenter
                    width: filterRow.implicitWidth + Theme.space1 * 2
                    height: Theme.controlHeight
                    radius: Theme.radiusPill
                    color: Theme.surface
                    border.width: Theme.hairlineWidth
                    border.color: Theme.line

                    Row {
                        id: filterRow

                        anchors.centerIn: parent
                        spacing: Theme.space1

                        Repeater {
                            model: root.filterOptions

                            Rectangle {
                                id: filterOption

                                required property int index
                                required property var modelData

                                readonly property bool selected: root.filterSelected(modelData.value)
                                readonly property bool focused: root.focusSection === 0
                                    && root.chipFocus === index

                                objectName: "chip-" + modelData.value
                                width: filterLabel.implicitWidth + Theme.space5 * 2
                                height: Theme.controlHeight - Theme.space2
                                radius: Theme.radiusPill
                                color: selected ? Theme.accent
                                    : focusMouse.containsMouse ? Theme.surfaceHover
                                    : Theme.transparent
                                border.width: focused ? Theme.focusRingWidth : 0
                                border.color: Theme.focusRing

                                Text {
                                    id: filterLabel

                                    anchors.centerIn: parent
                                    text: modelData.label
                                    color: filterOption.selected
                                        ? Theme.accentText : Theme.textSecondary
                                    font.family: Theme.fontFamily
                                    font.pixelSize: Theme.labelSize
                                    font.weight: filterOption.selected
                                        ? Theme.weightSemiBold : Theme.weightMedium
                                }

                                MouseArea {
                                    id: focusMouse

                                    anchors.fill: parent
                                    hoverEnabled: true
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: {
                                        root.focusSection = 0
                                        root.chipFocus = filterOption.index
                                        root.forceActiveFocus()
                                        root.applyFilter(filterOption.modelData.value)
                                    }
                                }
                            }
                        }
                    }
                }

                Rectangle {
                    id: filtersButton

                    objectName: "filtersButton"

                    anchors.right: refreshButton.left
                    anchors.rightMargin: Theme.space2
                    anchors.verticalCenter: parent.verticalCenter
                    height: Theme.controlHeight
                    width: filtersRow.implicitWidth + Theme.space4 * 2
                    radius: Theme.radiusPill
                    color: root.filterPanelOpen || filtersMouse.containsMouse
                        ? Theme.surfaceHover : Theme.surface
                    border.width: (root.focusSection === 0
                        && root.chipFocus === root.filterOptions.length)
                        ? Theme.focusRingWidth : Theme.hairlineWidth
                    border.color: (root.focusSection === 0
                        && root.chipFocus === root.filterOptions.length)
                        ? Theme.focus : Theme.line

                    Row {
                        id: filtersRow

                        anchors.centerIn: parent
                        spacing: Theme.space2

                        Icon {
                            anchors.verticalCenter: parent.verticalCenter
                            name: "funnel"
                            size: Theme.iconSizeSmall
                            color: root.controller.filtersActive
                                ? Theme.accent : Theme.textSecondary
                        }

                        Text {
                            anchors.verticalCenter: parent.verticalCenter
                            text: root.controller.activeFilterCount > 0
                                ? qsTr("Filters · %1").arg(root.controller.activeFilterCount)
                                : qsTr("Filters")
                            color: Theme.textPrimary
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.labelSize
                            font.weight: Theme.weightMedium
                        }
                    }

                    MouseArea {
                        id: filtersMouse

                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: {
                            root.focusSection = 0
                            root.chipFocus = root.filterOptions.length
                            root.forceActiveFocus()
                            root.openFilters()
                        }
                    }
                }

                Rectangle {
                    id: refreshButton

                    objectName: "libraryRefreshButton"

                    anchors.right: sortButton.left
                    anchors.rightMargin: Theme.space2
                    anchors.verticalCenter: parent.verticalCenter
                    width: Theme.controlHeight
                    height: Theme.controlHeight
                    radius: Theme.radiusPill
                    color: root.controller.loading || refreshMouse.containsMouse
                        ? Theme.surfaceHover : Theme.surface
                    border.width: (root.focusSection === 0
                        && root.chipFocus === root.filterOptions.length + 1)
                        ? Theme.focusRingWidth : Theme.hairlineWidth
                    border.color: (root.focusSection === 0
                        && root.chipFocus === root.filterOptions.length + 1)
                        ? Theme.focus : Theme.line
                    opacity: root.controller.loading ? 0.6 : 1.0

                    Icon {
                        id: refreshIcon

                        anchors.centerIn: parent
                        name: "arrow-clockwise"
                        size: Theme.iconSize
                        color: Theme.textPrimary
                    }

                    RotationAnimator {
                        target: refreshIcon
                        from: 0
                        to: 360
                        duration: 900
                        loops: Animation.Infinite
                        running: root.controller.loading
                    }

                    MouseArea {
                        id: refreshMouse

                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: {
                            root.focusSection = 0
                            root.chipFocus = root.filterOptions.length + 1
                            root.forceActiveFocus()
                            root.refreshContent()
                        }
                    }
                }

                Rectangle {
                    id: sortButton

                    objectName: "sortButton"

                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    width: sortRow.implicitWidth + Theme.space4 * 2
                    height: Theme.controlHeight
                    radius: Theme.radiusPill
                    color: root.sortMenuOpen || sortMouse.containsMouse
                        ? Theme.surfaceHover : Theme.surface
                    border.width: (root.focusSection === 0
                        && root.chipFocus === root.filterOptions.length + 2)
                        ? Theme.focusRingWidth : Theme.hairlineWidth
                    border.color: (root.focusSection === 0
                        && root.chipFocus === root.filterOptions.length + 2)
                        ? Theme.focus : Theme.line

                    Row {
                        id: sortRow

                        anchors.centerIn: parent
                        spacing: Theme.space2

                        Text {
                            anchors.verticalCenter: parent.verticalCenter
                            text: qsTr("Sort: %1").arg(root.sortLabel())
                            color: Theme.textPrimary
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.labelSize
                            font.weight: Theme.weightMedium
                        }

                        Icon {
                            anchors.verticalCenter: parent.verticalCenter
                            name: "chevron-down"
                            size: Theme.iconSizeSmall
                            color: Theme.textSecondary
                        }
                    }

                    MouseArea {
                        id: sortMouse

                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: {
                            root.focusSection = 0
                            root.chipFocus = root.filterOptions.length + 2
                            root.forceActiveFocus()
                            root.sortMenuOpen = !root.sortMenuOpen
                            if (root.sortMenuOpen) {
                                root.sortMenuIndex = root.sortIndex()
                            }
                        }
                    }
                }
            }
        }
    }

    Rectangle {
        id: sortMenu

        objectName: "sortMenu"

        visible: root.sortMenuOpen
        z: 4
        width: Theme.space7 * 6
        height: sortMenuColumn.implicitHeight + Theme.space3 * 2
        x: Math.max(Theme.space6, header.x + header.width - width)
        y: header.y + header.height + Theme.space2
        radius: Theme.radiusLarge
        color: Theme.surfaceRaised
        border.width: Theme.hairlineWidth
        border.color: Theme.line

        Column {
            id: sortMenuColumn

            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.margins: Theme.space3
            spacing: Theme.space1

            Repeater {
                model: root.sortOptions

                Rectangle {
                    id: sortRowItem

                    required property int index
                    required property var modelData

                    readonly property bool selected: root.controller.sort === modelData.value
                    readonly property bool focused: root.sortMenuIndex === index

                    objectName: "sort-" + modelData.value
                    width: sortMenuColumn.width
                    height: Theme.controlHeight
                    radius: Theme.radiusMedium
                    color: focused ? Theme.surfaceHover
                        : sortMouseArea.containsMouse ? Theme.surface : Theme.transparent
                    border.width: focused ? Theme.focusRingWidth : 0
                    border.color: Theme.focus

                    Text {
                        anchors.left: parent.left
                        anchors.leftMargin: Theme.space3
                        anchors.verticalCenter: parent.verticalCenter
                        text: modelData.label
                        color: sortRowItem.selected ? Theme.textPrimary : Theme.textSecondary
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.labelSize
                        font.weight: sortRowItem.selected
                            ? Theme.weightSemiBold : Theme.weightRegular
                    }

                    Icon {
                        anchors.right: parent.right
                        anchors.rightMargin: Theme.space3
                        anchors.verticalCenter: parent.verticalCenter
                        name: "check"
                        size: Theme.iconSizeSmall
                        color: Theme.textPrimary
                        visible: sortRowItem.selected
                    }

                    MouseArea {
                        id: sortMouseArea

                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: root.activateSortMenu(sortRowItem.index)
                    }
                }
            }

            Rectangle {
                width: parent.width
                height: Theme.hairlineWidth
                color: Theme.line
            }

            Row {
                width: parent.width
                spacing: Theme.space1

                Repeater {
                    model: [
                        { value: "ascending", label: qsTr("Ascending") },
                        { value: "descending", label: qsTr("Descending") }
                    ]

                    Rectangle {
                        id: directionOption

                        required property int index
                        required property var modelData

                        readonly property bool selected: modelData.value === "ascending"
                            ? !root.controller.sortDescending
                            : root.controller.sortDescending
                        readonly property bool focused:
                            root.sortMenuIndex === root.sortOptions.length + index

                        objectName: "sort-" + modelData.value
                        width: (sortMenuColumn.width - Theme.space1) / 2
                        height: Theme.controlHeight - Theme.space1
                        radius: Theme.radiusPill
                        color: selected ? Theme.textPrimary
                            : directionMouse.containsMouse ? Theme.surface
                            : Theme.transparent
                        border.width: focused ? Theme.focusRingWidth : 0
                        border.color: Theme.focus

                        Text {
                            anchors.centerIn: parent
                            text: modelData.label
                            color: directionOption.selected
                                ? Theme.background : Theme.textSecondary
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.captionSize
                            font.weight: directionOption.selected
                                ? Theme.weightSemiBold : Theme.weightRegular
                        }

                        MouseArea {
                            id: directionMouse

                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: root.activateSortMenu(
                                           root.sortOptions.length + directionOption.index)
                        }
                    }
                }
            }
        }
    }

    Rectangle {
        id: filterPanel

        objectName: "filterPanel"

        visible: root.filterPanelOpen
        z: 5
        width: Math.min(Theme.space7 * 12, root.width - Theme.space6 * 2)
        height: Math.min(Theme.space7 * 12,
                         root.height - (header.y + header.height + Theme.space2)
                         - Theme.space5)
        x: Math.max(Theme.space6, header.x + header.width - width)
        y: header.y + header.height + Theme.space2
        radius: Theme.radiusLarge
        color: Theme.surfaceRaised
        border.width: Theme.hairlineWidth
        border.color: Theme.line

        FocusScope {
            id: filterFocus

            anchors.fill: parent
            focus: true

            Keys.onEscapePressed: root.closeFilters()
        }

        Column {
            id: filterPanelColumn

            anchors.fill: parent
            anchors.margins: Theme.space4
            spacing: Theme.space3

            Text {
                id: filterHeading

                text: qsTr("Filters")
                color: Theme.textPrimary
                font.family: Theme.fontFamily
                font.pixelSize: Theme.subheadingSize
                font.weight: Theme.weightSemiBold
            }

            Flickable {
                id: filterScroll

                width: parent.width
                height: Math.max(Theme.space6,
                                 parent.height - filterHeading.height
                                 - filterButtons.height - Theme.space3 * 2)
                contentWidth: width
                contentHeight: filterSections.implicitHeight
                clip: true
                boundsBehavior: Flickable.StopAtBounds
                flickableDirection: Flickable.VerticalFlick

                Column {
                    id: filterSections

                    width: filterScroll.width
                    spacing: Theme.space4
                    Column {
                        width: parent.width
                        spacing: Theme.space2

                        Text {
                            text: qsTr("Minimum rating")
                            color: Theme.textSecondary
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.captionSize
                            font.weight: Theme.weightSemiBold
                        }

                        Flow {
                            width: parent.width
                            spacing: Theme.space2

                            Repeater {
                                model: root.filterPanelOpen ? root.minRatingOptions : []

                                FilterPill {
                                    required property var modelData
                                    label: modelData.label
                                    selected: Math.abs(root.pendingMinRating - modelData.value) < 0.01
                                    objectName: "filterMinRating-" + modelData.value
                                    onToggled: root.pendingMinRating = modelData.value
                                }
                            }
                        }
                    }

                    Column {
                        width: parent.width
                        spacing: Theme.space2
                        visible: (root.controller.availableGenres || []).length > 0

                        Text {
                            text: qsTr("Genres")
                            color: Theme.textSecondary
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.captionSize
                            font.weight: Theme.weightSemiBold
                        }

                        Flow {
                            width: parent.width
                            spacing: Theme.space2

                            Repeater {
                                model: root.filterPanelOpen ? root.controller.availableGenres : []

                                FilterPill {
                                    required property string modelData
                                    label: modelData
                                    selected: root.pendingGenres.indexOf(modelData) >= 0
                                    objectName: "filterGenre-" + modelData
                                    onToggled: root.pendingGenres =
                                        root.togglePending(root.pendingGenres, modelData)
                                }
                            }
                        }
                    }

                    Column {
                        width: parent.width
                        spacing: Theme.space2
                        visible: (root.controller.availableYears || []).length > 0

                        Text {
                            text: qsTr("Years")
                            color: Theme.textSecondary
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.captionSize
                            font.weight: Theme.weightSemiBold
                        }

                        Flow {
                            width: parent.width
                            spacing: Theme.space2

                            Repeater {
                                model: root.filterPanelOpen ? root.controller.availableYears : []

                                FilterPill {
                                    required property string modelData
                                    label: modelData
                                    selected: root.pendingYears.indexOf(modelData) >= 0
                                    objectName: "filterYear-" + modelData
                                    onToggled: root.pendingYears =
                                        root.togglePending(root.pendingYears, modelData)
                                }
                            }
                        }
                    }

                    Column {
                        width: parent.width
                        spacing: Theme.space2
                        visible: (root.controller.availableOfficialRatings || []).length > 0

                        Text {
                            text: qsTr("Official rating")
                            color: Theme.textSecondary
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.captionSize
                            font.weight: Theme.weightSemiBold
                        }

                        Flow {
                            width: parent.width
                            spacing: Theme.space2

                            Repeater {
                                model: root.filterPanelOpen
                                    ? root.controller.availableOfficialRatings : []

                                FilterPill {
                                    required property string modelData
                                    label: modelData
                                    selected: root.pendingRatings.indexOf(modelData) >= 0
                                    objectName: "filterRating-" + modelData
                                    onToggled: root.pendingRatings =
                                        root.togglePending(root.pendingRatings, modelData)
                                }
                            }
                        }
                    }

                    Column {
                        width: parent.width
                        spacing: Theme.space2
                        visible: (root.controller.availableTags || []).length > 0

                        Text {
                            text: qsTr("Tags")
                            color: Theme.textSecondary
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.captionSize
                            font.weight: Theme.weightSemiBold
                        }

                        Flow {
                            width: parent.width
                            spacing: Theme.space2

                            Repeater {
                                model: root.filterPanelOpen ? root.controller.availableTags : []

                                FilterPill {
                                    required property string modelData
                                    label: modelData
                                    selected: root.pendingTags.indexOf(modelData) >= 0
                                    objectName: "filterTag-" + modelData
                                    onToggled: root.pendingTags =
                                        root.togglePending(root.pendingTags, modelData)
                                }
                            }
                        }
                    }

                }
            }

            Row {
                id: filterButtons

                width: parent.width
                spacing: Theme.space2

                Item {
                    width: parent.width - filterClear.width - filterApply.width
                        - Theme.space2 * 2
                    height: 1
                }

                RilfinButton {
                    id: filterClear

                    objectName: "filterClearButton"
                    text: qsTr("Clear all")
                    onClicked: root.clearPendingFilters()
                }

                RilfinButton {
                    id: filterApply

                    objectName: "filterApplyButton"
                    text: qsTr("Apply")
                    onClicked: root.applyPendingFilters()
                }
            }
        }
    }

    MediaGrid {
        id: mediaGrid

        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: header.bottom
        anchors.bottom: parent.bottom
        anchors.leftMargin: Theme.space6
        anchors.rightMargin: Theme.space6
        anchors.topMargin: Theme.space4
        anchors.bottomMargin: Theme.space5

        sourceModel: root.controller.items
        suspended: root.suspended
        focusedIndex: root.focusIndex
        hasFocus: root.activeFocus && root.focusSection === 1
        loading: root.controller.loading
        loadingMore: root.controller.loadingMore
        errorMessage: root.controller.errorMessage
        emptyMessage: root.controller.empty && !root.controller.loading
            ? qsTr("No titles here")
            : ""

        onItemClicked: (index) => root.activateItem(index)
        onNearEnd: root.controller.loadMore()
    }


    component FilterPill: Rectangle {
        id: filterPill

        property string label: ""
        property bool selected: false
        signal toggled()

        width: pillText.implicitWidth + Theme.space4 * 2
        height: Theme.space6
        radius: Theme.radiusPill
        color: selected ? Theme.accent
            : pillMouse.containsMouse ? Theme.surfaceHover : Theme.surface
        border.width: activeFocus ? Theme.focusRingWidth : Theme.hairlineWidth
        border.color: activeFocus ? Theme.focus : Theme.line
        activeFocusOnTab: true

        Text {
            id: pillText

            anchors.centerIn: parent
            text: filterPill.label
            color: filterPill.selected ? Theme.accentText : Theme.textSecondary
            font.family: Theme.fontFamily
            font.pixelSize: Theme.captionSize
            font.weight: filterPill.selected ? Theme.weightSemiBold : Theme.weightRegular
        }

        MouseArea {
            id: pillMouse

            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: filterPill.toggled()
        }

        Keys.onReturnPressed: filterPill.toggled()
        Keys.onEnterPressed: filterPill.toggled()
        Keys.onSpacePressed: filterPill.toggled()
    }

    Connections {
        target: root.controller

        function onLibraryChanged() {
            root.focusIndex = 0
            root.focusSection = 1
            root.sortMenuOpen = false
            root.filterPanelOpen = false
        }

        function onSortChanged() {
            root.focusIndex = 0
        }

        function onFilterChanged() {
            root.focusIndex = 0
        }

        function onLoaded() {
            root.restoreRefreshFocus()
        }
    }

    onVisibleChanged: {
        if (visible) {
            Qt.callLater(root.focusContent)
        } else {
            sortMenuOpen = false
            filterPanelOpen = false
        }
    }
}
