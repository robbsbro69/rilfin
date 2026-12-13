import QtQuick
import Rilfin

FocusScope {
    id: root

    objectName: "playlistsScreen"

    property var controller: app.playlists
    property bool suspended: false
    property int focusSection: 1
    property int focusIndex: 0
    property bool createOpen: false

    signal playlistActivated(string playlistId, string playlistName)
    signal requestRailFocus()

    function focusContent() {
        forceActiveFocus()
        focusSection = 1
        if (controller.playlists.count > 0) {
            mediaGrid.ensureVisible(focusIndex)
        }
    }

    function restoreFocus() {
        focusContent()
    }

    function focusCreate() {
        forceActiveFocus()
        focusSection = 0
    }

    function activateItem(index) {
        if (index < 0 || index >= controller.playlists.count) {
            return
        }
        focusIndex = index
        playlistActivated(controller.playlistIdAt(index),
                          controller.playlistNameAt(index))
    }

    function openCreate() {
        createOpen = true
        Qt.callLater(function() {
            if (createDialog.item) {
                createDialog.item.focusName()
            }
        })
    }

    function closeCreate() {
        createOpen = false
        forceActiveFocus()
    }

    Keys.onPressed: (event) => {
        if (createOpen) {
            event.accepted = true
            return
        }
        if (event.key === Qt.Key_R
            && (event.modifiers & (Qt.ControlModifier | Qt.AltModifier
                                   | Qt.ShiftModifier | Qt.MetaModifier)) === 0) {
            controller.refresh()
            event.accepted = true
        } else if (event.key === Qt.Key_Escape || event.key === Qt.Key_Backspace) {
            requestRailFocus()
            event.accepted = true
        } else if (event.key === Qt.Key_Up) {
            if (focusSection === 1) {
                if (focusIndex >= mediaGrid.columns) {
                    focusIndex -= mediaGrid.columns
                    mediaGrid.ensureVisible(focusIndex)
                } else {
                    focusSection = 0
                }
            }
            event.accepted = true
        } else if (event.key === Qt.Key_Down) {
            if (focusSection === 0) {
                focusSection = 1
                mediaGrid.ensureVisible(focusIndex)
            } else if (focusIndex + mediaGrid.columns < controller.playlists.count) {
                focusIndex += mediaGrid.columns
                mediaGrid.ensureVisible(focusIndex)
            }
            event.accepted = true
        } else if (event.key === Qt.Key_Left) {
            if (focusSection === 1) {
                focusIndex = Math.max(0, focusIndex - 1)
                mediaGrid.ensureVisible(focusIndex)
            }
            event.accepted = true
        } else if (event.key === Qt.Key_Right) {
            if (focusSection === 1) {
                focusIndex = Math.min(controller.playlists.count - 1, focusIndex + 1)
                mediaGrid.ensureVisible(focusIndex)
            }
            event.accepted = true
        } else if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter) {
            if (focusSection === 0) {
                openCreate()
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

    Row {
        id: header

        z: 2
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.leftMargin: Theme.space6
        anchors.rightMargin: Theme.space6
        anchors.topMargin: Theme.space5
        spacing: Theme.space3

        Text {
            anchors.verticalCenter: parent.verticalCenter
            text: qsTr("Playlists")
            color: Theme.textPrimary
            font.family: Theme.fontFamily
            font.pixelSize: Theme.titleSize
            font.weight: Theme.weightBold
            font.letterSpacing: Theme.titleLetterSpacing
        }

        Text {
            anchors.verticalCenter: parent.verticalCenter
            text: controller.playlists.count === 1
                ? qsTr("1 playlist")
                : qsTr("%1 playlists").arg(controller.playlists.count)
            color: Theme.textTertiary
            font.family: Theme.fontFamily
            font.pixelSize: Theme.labelSize
            font.weight: Theme.weightMedium
        }

        Item {
            width: Math.max(0, parent.width - x - newButton.width)
            height: 1
        }

        RilfinButton {
            id: newButton

            objectName: "newPlaylistButton"
            anchors.verticalCenter: parent.verticalCenter
            width: Math.min(implicitWidth, Theme.space7 * 5)
            text: qsTr("New playlist")
            keyboardFocus: root.focusSection === 0 && root.activeFocus
            focusPolicy: Qt.NoFocus
            onClicked: root.openCreate()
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

        sourceModel: root.controller.playlists
        suspended: root.suspended
        focusedIndex: root.focusIndex
        hasFocus: root.activeFocus && root.focusSection === 1
        loading: root.controller.loading
        errorMessage: root.controller.errorMessage
        placeholderIcon: "playlist"
        emptyMessage: !root.controller.loading ? qsTr("No playlists yet") : ""
        emptyHint: qsTr("Create a playlist, then add titles from any detail page.")

        onItemClicked: (index) => root.activateItem(index)
    }

    Loader {
        id: createDialog

        anchors.fill: parent
        active: root.createOpen
        sourceComponent: FocusScope {
            id: dialog

            objectName: "playlistCreateDialog"

            function focusName() {
                nameField.forceActiveFocus()
            }

            function submit() {
                const name = nameField.text.trim()
                if (name.length === 0) {
                    return
                }
                app.playlists.createPlaylist(name)
                root.closeCreate()
            }

            Keys.onEscapePressed: root.closeCreate()
            Keys.onReturnPressed: submit()
            Keys.onEnterPressed: submit()

            Rectangle {
                anchors.fill: parent
                color: Theme.scrim
                opacity: Theme.opacityMuted
            }

            MouseArea {
                anchors.fill: parent
                onClicked: root.closeCreate()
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
                        text: qsTr("New playlist")
                        color: Theme.textPrimary
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.headingSize
                        font.weight: Theme.weightSemiBold
                    }

                    RilfinTextField {
                        id: nameField

                        objectName: "playlistNameField"
                        width: parent.width
                        placeholderText: qsTr("Playlist name")
                        accessibleName: qsTr("Playlist name")
                        onAccepted: dialog.submit()
                        onEscapePressed: root.closeCreate()
                    }

                    Row {
                        width: parent.width
                        spacing: Theme.space3

                        RilfinButton {
                            objectName: "createPlaylistButton"
                            width: (parent.width - Theme.space3) / 2
                            text: qsTr("Create")
                            onClicked: dialog.submit()
                        }

                        RilfinButton {
                            objectName: "cancelPlaylistButton"
                            width: (parent.width - Theme.space3) / 2
                            text: qsTr("Cancel")
                            onClicked: root.closeCreate()
                        }
                    }
                }
            }
        }
    }

    Connections {
        target: root.controller.playlists

        function onCountChanged() {
            root.focusIndex = Math.max(0, Math.min(root.controller.playlists.count - 1,
                                                   root.focusIndex))
        }
    }

    onVisibleChanged: {
        if (visible) {
            controller.refresh()
            Qt.callLater(root.focusContent)
        } else {
            createOpen = false
        }
    }
}
