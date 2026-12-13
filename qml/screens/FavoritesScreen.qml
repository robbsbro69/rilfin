import QtQuick
import Rilfin

FocusScope {
    id: root

    objectName: "favoritesScreen"

    property var controller: app.home
    property bool suspended: false
    property int focusIndex: 0

    signal itemActivated(string itemId)
    signal requestRailFocus()

    function focusContent() {
        forceActiveFocus()
        if (controller.favorites.count > 0) {
            mediaGrid.ensureVisible(focusIndex)
        }
    }

    function restoreFocus() {
        forceActiveFocus()
        mediaGrid.ensureVisible(focusIndex)
    }

    function activateItem(index) {
        if (index < 0 || index >= controller.favorites.count) {
            return
        }
        focusIndex = index
        const itemId = controller.favorites.itemIdAt(index)
        if (itemId !== "") {
            itemActivated(itemId)
        }
    }

    Keys.onPressed: (event) => {
        if (event.key === Qt.Key_Escape || event.key === Qt.Key_Backspace) {
            requestRailFocus()
            event.accepted = true
        } else if (event.key === Qt.Key_Up) {
            if (focusIndex >= mediaGrid.columns) {
                focusIndex -= mediaGrid.columns
            } else {
                requestRailFocus()
            }
            mediaGrid.ensureVisible(focusIndex)
            event.accepted = true
        } else if (event.key === Qt.Key_Down) {
            if (focusIndex + mediaGrid.columns < controller.favorites.count) {
                focusIndex += mediaGrid.columns
                mediaGrid.ensureVisible(focusIndex)
            }
            event.accepted = true
        } else if (event.key === Qt.Key_Left) {
            focusIndex = Math.max(0, focusIndex - 1)
            mediaGrid.ensureVisible(focusIndex)
            event.accepted = true
        } else if (event.key === Qt.Key_Right) {
            focusIndex = Math.min(controller.favorites.count - 1, focusIndex + 1)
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
        spacing: Theme.space2

        Text {
            text: qsTr("Favorites")
            color: Theme.textPrimary
            font.family: Theme.fontFamily
            font.pixelSize: Theme.titleSize
            font.weight: Theme.weightBold
            font.letterSpacing: Theme.titleLetterSpacing
        }

        Text {
            text: controller.favorites.count === 1
                ? qsTr("1 title")
                : qsTr("%1 titles").arg(controller.favorites.count)
            color: Theme.textTertiary
            font.family: Theme.fontFamily
            font.pixelSize: Theme.labelSize
            font.weight: Theme.weightMedium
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

        sourceModel: root.controller.favorites
        suspended: root.suspended
        focusedIndex: root.focusIndex
        hasFocus: root.activeFocus
        loading: root.controller.favorites.loading
        emptyMessage: qsTr("No favorites yet")
        emptyHint: qsTr("Use the heart on any title to add it here.")

        onItemClicked: (index) => root.activateItem(index)
    }

    Connections {
        target: root.controller.favorites

        function onCountChanged() {
            root.focusIndex = Math.max(0, Math.min(root.controller.favorites.count - 1,
                                                   root.focusIndex))
        }
    }

    onVisibleChanged: {
        if (visible) {
            Qt.callLater(root.focusContent)
        }
    }
}
