import QtQuick
import Reel

FocusScope {
    id: root

    property var controller: app.library
    property bool suspended: false
    property int focusSection: 1
    property int focusIndex: 0
    property int chipFocus: 0
    property bool sortMenuOpen: false
    property int sortMenuIndex: 0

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
        } else {
            openSortMenu()
        }
    }

    function filterSelected(value) {
        return controller.filter === value
    }

    Keys.onPressed: (event) => {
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
                chipFocus = Math.min(filterOptions.length, chipFocus + 1)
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
                        && root.chipFocus === root.filterOptions.length)
                        ? Theme.focusRingWidth : Theme.hairlineWidth
                    border.color: (root.focusSection === 0
                        && root.chipFocus === root.filterOptions.length)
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
                            root.chipFocus = root.filterOptions.length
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

    Connections {
        target: root.controller

        function onLibraryChanged() {
            root.focusIndex = 0
            root.focusSection = 1
            root.sortMenuOpen = false
        }

        function onSortChanged() {
            root.focusIndex = 0
        }

        function onFilterChanged() {
            root.focusIndex = 0
        }
    }

    onVisibleChanged: {
        if (visible) {
            Qt.callLater(root.focusContent)
        } else {
            sortMenuOpen = false
        }
    }
}
