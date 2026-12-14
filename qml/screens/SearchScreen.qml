import QtQuick
import Rilfin

FocusScope {
    id: root

    property var controller: app.search
    property bool suspended: false
    property int focusIndex: 0
    property bool gridFocused: false

    signal itemActivated(string itemId)
    signal requestRailFocus()

    function focusSearch() {
        forceActiveFocus()
        gridFocused = false
        searchField.forceActiveFocus()
        searchField.cursorPosition = searchField.text.length
    }

    function restoreFocus() {
        forceActiveFocus()
        if (controller.resultCount > 0 && gridFocused) {
            searchField.focus = false
            gridFocused = true
            mediaGrid.ensureVisible(focusIndex)
        } else {
            focusSearch()
        }
    }

    function focusGrid() {
        if (controller.resultCount === 0) {
            return
        }
        gridFocused = true
        forceActiveFocus()
        focusIndex = Math.max(0, Math.min(controller.resultCount - 1, focusIndex))
        mediaGrid.ensureVisible(focusIndex)
    }

    function activateItem(index) {
        if (index < 0 || index >= controller.resultCount) {
            return
        }
        focusIndex = index
        const itemId = controller.results.itemIdAt(index)
        if (itemId !== "") {
            itemActivated(itemId)
        }
    }

    Keys.onPressed: (event) => {
        if (event.key === Qt.Key_Escape || event.key === Qt.Key_Backspace) {
            if (gridFocused) {
                gridFocused = false
                searchField.forceActiveFocus()
            } else {
                requestRailFocus()
            }
            event.accepted = true
        } else if (!gridFocused) {
            return
        } else if (event.key === Qt.Key_Up) {
            if (focusIndex >= mediaGrid.columns) {
                focusIndex -= mediaGrid.columns
                mediaGrid.ensureVisible(focusIndex)
            } else {
                gridFocused = false
                searchField.forceActiveFocus()
            }
            event.accepted = true
        } else if (event.key === Qt.Key_Down) {
            if (focusIndex + mediaGrid.columns < controller.resultCount) {
                focusIndex += mediaGrid.columns
                mediaGrid.ensureVisible(focusIndex)
            }
            event.accepted = true
        } else if (event.key === Qt.Key_Left) {
            focusIndex = Math.max(0, focusIndex - 1)
            mediaGrid.ensureVisible(focusIndex)
            event.accepted = true
        } else if (event.key === Qt.Key_Right) {
            focusIndex = Math.min(controller.resultCount - 1, focusIndex + 1)
            mediaGrid.ensureVisible(focusIndex)
            event.accepted = true
        } else if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter) {
            activateItem(focusIndex)
            event.accepted = true
        }
    }

    Rectangle {
        anchors.fill: parent
        color: Theme.background
    }

    Column {
        id: header

        z: 2
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.leftMargin: Theme.space6
        anchors.rightMargin: Theme.space6
        anchors.topMargin: Theme.space5
        spacing: Theme.space4

        Row {
            width: parent.width
            spacing: Theme.space4

            Text {
                text: qsTr("Search")
                color: Theme.textPrimary
                font.family: Theme.fontFamily
                font.pixelSize: Theme.titleSize
                font.weight: Theme.weightBold
                font.letterSpacing: Theme.titleLetterSpacing
            }

            Text {
                anchors.baseline: parent.children[0].baseline
                text: root.controller.searched
                    ? (root.controller.resultCount === 1
                        ? qsTr("1 result")
                        : qsTr("%1 results").arg(root.controller.resultCount))
                    : ""
                color: Theme.textTertiary
                font.family: Theme.fontFamily
                font.pixelSize: Theme.labelSize
                font.weight: Theme.weightMedium
            }
        }

        RilfinTextField {
            id: searchField
            objectName: "searchField"
            accessibleName: qsTr("Search")

            width: Math.min(parent.width, Theme.searchFieldMaxWidth)
            placeholderText: qsTr("Search movies, shows and episodes")
            inputMethodHints: Qt.ImhNoAutoUppercase | Qt.ImhNoPredictiveText
            onDownPressed: root.focusGrid()
            onUpPressed: root.focusGrid()
            onEscapePressed: root.requestRailFocus()
            onReturnPressed: {
                if (root.controller.resultCount > 0) {
                    root.focusGrid()
                    root.activateItem(0)
                }
            }

            onTextChanged: root.controller.setQuery(text)
            onHasActiveFocusChanged: {
                if (hasActiveFocus) {
                    root.gridFocused = false
                }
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

        sourceModel: root.controller.results
        suspended: root.suspended
        focusedIndex: root.focusIndex
        hasFocus: root.activeFocus && root.gridFocused
        loading: root.controller.loading
        errorMessage: root.controller.errorMessage
        emptyMessage: root.controller.empty ? qsTr("No results for \"%1\"").arg(root.controller.query) : ""

        onItemClicked: (index) => root.activateItem(index)
    }

    Column {
        anchors.centerIn: parent
        anchors.verticalCenterOffset: Theme.space7
        width: Math.min(root.width - Theme.space7 * 2, Theme.formMaxWidth)
        spacing: Theme.space3
        visible: root.controller.query === "" && !root.controller.loading

        Icon {
            anchors.horizontalCenter: parent.horizontalCenter
            name: "search"
            size: Theme.iconSizeLarge
            color: Theme.textTertiary
        }

        Text {
            width: parent.width
            text: qsTr("Search your library")
            color: Theme.textPrimary
            font.family: Theme.fontFamily
            font.pixelSize: Theme.headingSize
            font.weight: Theme.weightSemiBold
            horizontalAlignment: Text.AlignHCenter
        }

        Text {
            width: parent.width
            text: qsTr("Find movies, shows and episodes by title.")
            color: Theme.textSecondary
            font.family: Theme.fontFamily
            font.pixelSize: Theme.bodySize
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.WordWrap
        }
    }

    Connections {
        target: root.controller

        function onResultCountChanged() {
            root.focusIndex = Math.max(0, Math.min(root.controller.resultCount - 1, root.focusIndex))
        }

        function onQueryChanged() {
            root.focusIndex = 0
        }
    }

    onVisibleChanged: {
        if (visible) {
            Qt.callLater(root.focusSearch)
        } else {
            gridFocused = false
        }
    }

    Component.onCompleted: {
        if (visible) {
            Qt.callLater(root.focusSearch)
        }
    }
}
