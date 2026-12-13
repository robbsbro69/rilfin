import QtQuick
import Rilfin

FocusScope {
    id: root

    objectName: "playlistScreen"

    property var controller: app.playlists
    property bool suspended: false
    property int focusSection: 1
    property int headerIndex: 0
    property int focusIndex: 0
    property bool deleteOpen: false

    signal backRequested()
    signal itemActivated(string itemId)
    signal requestRailFocus()

    readonly property int headerActionCount: 6
    readonly property bool hasEntries: controller.entries.count > 0

    function focusContent() {
        forceActiveFocus()
        focusSection = 1
        if (hasEntries) {
            mediaGrid.ensureVisible(focusIndex)
        }
    }

    function restoreFocus() {
        focusContent()
    }

    function resetFocus() {
        focusIndex = 0
        headerIndex = 0
        focusSection = 1
    }

    function activateItem(index) {
        if (index < 0 || index >= controller.entries.count) {
            return
        }
        focusIndex = index
        const itemId = controller.entries.itemIdAt(index)
        if (itemId !== "") {
            itemActivated(itemId)
        }
    }

    function activateHeader(index) {
        if (index === 0) {
            backRequested()
        } else if (index === 1) {
            playAll()
        } else if (index === 2) {
            deleteOpen = true
        } else if (index === 3) {
            moveUp()
        } else if (index === 4) {
            moveDown()
        } else if (index === 5) {
            removeCurrent()
        }
    }

    function playAll() {
        const ids = controller.entryItemIds()
        if (ids.length > 0) {
            app.player.playQueue(ids, 0)
        }
    }

    function moveUp() {
        if (focusIndex > 0) {
            controller.moveEntry(focusIndex, focusIndex - 1)
            focusIndex = Math.max(0, focusIndex - 1)
            Qt.callLater(function() { mediaGrid.ensureVisible(focusIndex) })
        }
    }

    function moveDown() {
        if (focusIndex + 1 < controller.entries.count) {
            controller.moveEntry(focusIndex, focusIndex + 1)
            focusIndex = Math.min(controller.entries.count - 1, focusIndex + 1)
            Qt.callLater(function() { mediaGrid.ensureVisible(focusIndex) })
        }
    }

    function removeCurrent() {
        if (focusIndex >= 0 && focusIndex < controller.entries.count) {
            controller.removeEntry(focusIndex)
        }
    }

    function closeDelete() {
        deleteOpen = false
        focusContent()
    }

    Keys.onPressed: (event) => {
        if (deleteOpen) {
            event.accepted = true
            return
        }
        if (event.key === Qt.Key_Escape || event.key === Qt.Key_Backspace) {
            if (focusSection === 0) {
                focusSection = 1
                mediaGrid.ensureVisible(focusIndex)
            } else {
                backRequested()
            }
            event.accepted = true
        } else if (event.key === Qt.Key_Up) {
            if (focusSection === 1) {
                if (focusIndex >= mediaGrid.columns) {
                    focusIndex -= mediaGrid.columns
                    mediaGrid.ensureVisible(focusIndex)
                } else {
                    focusSection = 0
                    headerIndex = 1
                }
            }
            event.accepted = true
        } else if (event.key === Qt.Key_Down) {
            if (focusSection === 0) {
                focusSection = 1
                mediaGrid.ensureVisible(focusIndex)
            } else if (focusIndex + mediaGrid.columns < controller.entries.count) {
                focusIndex += mediaGrid.columns
                mediaGrid.ensureVisible(focusIndex)
            }
            event.accepted = true
        } else if (event.key === Qt.Key_Left) {
            if (focusSection === 0) {
                headerIndex = Math.max(0, headerIndex - 1)
            } else {
                focusIndex = Math.max(0, focusIndex - 1)
                mediaGrid.ensureVisible(focusIndex)
            }
            event.accepted = true
        } else if (event.key === Qt.Key_Right) {
            if (focusSection === 0) {
                headerIndex = Math.min(headerActionCount - 1, headerIndex + 1)
            } else {
                focusIndex = Math.min(controller.entries.count - 1, focusIndex + 1)
                mediaGrid.ensureVisible(focusIndex)
            }
            event.accepted = true
        } else if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter) {
            if (focusSection === 0) {
                activateHeader(headerIndex)
            } else {
                activateItem(focusIndex)
            }
            event.accepted = true
        } else if (event.key === Qt.Key_R
                   && (event.modifiers & (Qt.ControlModifier | Qt.AltModifier
                                          | Qt.ShiftModifier | Qt.MetaModifier)) === 0) {
            controller.reloadEntries()
            event.accepted = true
        } else if (event.key === Qt.Key_Delete) {
            focusSection = 1
            removeCurrent()
            event.accepted = true
        } else if ((event.modifiers & Qt.ControlModifier)
                   && event.key === Qt.Key_Up) {
            focusSection = 1
            moveUp()
            event.accepted = true
        } else if ((event.modifiers & Qt.ControlModifier)
                   && event.key === Qt.Key_Down) {
            focusSection = 1
            moveDown()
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
        spacing: Theme.space3

        Row {
            width: parent.width
            spacing: Theme.space3

            Item {
                id: backButton

                objectName: "playlistBackButton"
                width: Theme.detailRoundButtonSize
                height: Theme.detailRoundButtonSize
                anchors.verticalCenter: parent.verticalCenter

                Rectangle {
                    anchors.fill: parent
                    radius: width / 2
                    color: backMouse.containsMouse ? Theme.surfaceHover : Theme.surface
                    border.width: root.focusSection === 0 && root.headerIndex === 0
                        ? Theme.focusRingWidth : Theme.hairlineWidth
                    border.color: root.focusSection === 0 && root.headerIndex === 0
                        ? Theme.focus : Theme.line
                }

                Icon {
                    anchors.centerIn: parent
                    name: "arrow-left"
                    size: Theme.iconSize
                    color: Theme.textPrimary
                }

                MouseArea {
                    id: backMouse

                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: root.backRequested()
                }
            }

            Text {
                anchors.verticalCenter: parent.verticalCenter
                width: Math.min(implicitWidth, parent.width * 0.5)
                text: root.controller.playlistName
                color: Theme.textPrimary
                font.family: Theme.fontFamily
                font.pixelSize: Theme.titleSize
                font.weight: Theme.weightBold
                font.letterSpacing: Theme.titleLetterSpacing
                elide: Text.ElideRight
                maximumLineCount: 1
            }

            Text {
                anchors.verticalCenter: parent.verticalCenter
                text: root.controller.entries.count === 1
                    ? qsTr("1 item")
                    : qsTr("%1 items").arg(root.controller.entries.count)
                color: Theme.textTertiary
                font.family: Theme.fontFamily
                font.pixelSize: Theme.labelSize
                font.weight: Theme.weightMedium
            }

            Item {
                width: Math.max(0, parent.width - x - playAllButton.width
                                - Theme.space3 - deleteButton.width)
                height: 1
            }

            RilfinButton {
                id: playAllButton

                objectName: "playlistPlayAllButton"
                anchors.verticalCenter: parent.verticalCenter
                width: Math.min(implicitWidth, Theme.space7 * 4)
                text: qsTr("Play all")
                enabled: root.hasEntries
                keyboardFocus: root.focusSection === 0 && root.headerIndex === 1
                focusPolicy: Qt.NoFocus
                onClicked: root.playAll()
            }

            RilfinButton {
                id: deleteButton

                objectName: "playlistDeleteButton"
                anchors.verticalCenter: parent.verticalCenter
                width: Math.min(implicitWidth, Theme.space7 * 4)
                text: qsTr("Delete")
                keyboardFocus: root.focusSection === 0 && root.headerIndex === 2
                focusPolicy: Qt.NoFocus
                onClicked: root.deleteOpen = true
            }
        }

        Row {
            width: parent.width
            spacing: Theme.space2
            visible: root.hasEntries

            RilfinButton {
                objectName: "playlistMoveUpButton"
                width: Math.min(implicitWidth, Theme.space7 * 3)
                text: qsTr("Move up")
                enabled: root.focusIndex > 0
                keyboardFocus: root.focusSection === 0 && root.headerIndex === 3
                focusPolicy: Qt.NoFocus
                onClicked: root.moveUp()
            }

            RilfinButton {
                objectName: "playlistMoveDownButton"
                width: Math.min(implicitWidth, Theme.space7 * 3)
                text: qsTr("Move down")
                enabled: root.focusIndex + 1 < root.controller.entries.count
                keyboardFocus: root.focusSection === 0 && root.headerIndex === 4
                focusPolicy: Qt.NoFocus
                onClicked: root.moveDown()
            }

            RilfinButton {
                objectName: "playlistRemoveButton"
                width: Math.min(implicitWidth, Theme.space7 * 3)
                text: qsTr("Remove")
                enabled: root.hasEntries
                keyboardFocus: root.focusSection === 0 && root.headerIndex === 5
                focusPolicy: Qt.NoFocus
                onClicked: root.removeCurrent()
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

        sourceModel: root.controller.entries
        suspended: root.suspended
        focusedIndex: root.focusIndex
        hasFocus: root.activeFocus && root.focusSection === 1
        loading: root.controller.entriesLoading
        errorMessage: root.controller.errorMessage
        emptyMessage: !root.controller.entriesLoading ? qsTr("This playlist is empty") : ""
        emptyHint: qsTr("Add titles from any detail page.")

        onItemClicked: (index) => root.activateItem(index)
    }

    Loader {
        id: deleteDialog

        anchors.fill: parent
        active: root.deleteOpen
        sourceComponent: FocusScope {
            id: dialog

            function trigger() {
                app.playlists.deletePlaylist(root.controller.playlistId)
                root.closeDelete()
            }

            Keys.onEscapePressed: root.closeDelete()
            Keys.onReturnPressed: trigger()
            Keys.onEnterPressed: trigger()
            Component.onCompleted: forceActiveFocus()

            Rectangle {
                anchors.fill: parent
                color: Theme.scrim
                opacity: Theme.opacityMuted
            }

            MouseArea {
                anchors.fill: parent
                onClicked: root.closeDelete()
            }

            Rectangle {
                anchors.centerIn: parent
                width: Math.min(parent.width - Theme.space7 * 2, Theme.formMaxWidth)
                height: content.implicitHeight + Theme.space6 * 2
                radius: Theme.radiusLarge
                color: Theme.surfaceRaised
                border.width: Theme.hairlineWidth
                border.color: Theme.line

                Column {
                    id: content

                    anchors.centerIn: parent
                    width: parent.width - Theme.space6 * 2
                    spacing: Theme.space4

                    Text {
                        width: parent.width
                        text: qsTr("Delete playlist?")
                        color: Theme.textPrimary
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.headingSize
                        font.weight: Theme.weightSemiBold
                        wrapMode: Text.WordWrap
                    }

                    Text {
                        width: parent.width
                        text: qsTr("\"%1\" will be removed. The titles stay in your library.")
                            .arg(root.controller.playlistName)
                        color: Theme.textSecondary
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.bodySize
                        wrapMode: Text.WordWrap
                    }

                    Row {
                        width: parent.width
                        spacing: Theme.space3

                        RilfinButton {
                            objectName: "confirmDeletePlaylistButton"
                            width: (parent.width - Theme.space3) / 2
                            text: qsTr("Delete")
                            onClicked: dialog.trigger()
                        }

                        RilfinButton {
                            objectName: "cancelDeletePlaylistButton"
                            width: (parent.width - Theme.space3) / 2
                            text: qsTr("Cancel")
                            onClicked: root.closeDelete()
                        }
                    }
                }
            }
        }
    }

    Connections {
        target: root.controller.entries

        function onCountChanged() {
            if (root.controller.entries.count === 0) {
                root.focusIndex = 0
                return
            }
            root.focusIndex = Math.max(0, Math.min(root.controller.entries.count - 1,
                                                   root.focusIndex))
        }
    }

    onVisibleChanged: {
        if (visible) {
            controller.reloadEntries()
            Qt.callLater(root.focusContent)
        } else {
            deleteOpen = false
        }
    }
}
