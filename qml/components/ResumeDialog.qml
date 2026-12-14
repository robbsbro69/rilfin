import QtQuick
import Rilfin

FocusScope {
    id: root

    property bool opened: false
    property string titleText: qsTr("Resume playback")
    property string message: ""
    property string resumeText: qsTr("Resume")
    property string startOverText: qsTr("Start over")

    property int buttonIndex: 0

    signal resumeClicked()
    signal startOverClicked()
    signal cancelled()

    visible: opened
    enabled: opened

    onOpenedChanged: {
        if (opened) {
            buttonIndex = 0
            forceActiveFocus()
        }
    }

    Keys.onEscapePressed: root.cancelled()
    Keys.onLeftPressed: root.buttonIndex = Math.max(0, root.buttonIndex - 1)
    Keys.onRightPressed: root.buttonIndex = Math.min(1, root.buttonIndex + 1)
    Keys.onReturnPressed: root.triggerCurrent()
    Keys.onEnterPressed: root.triggerCurrent()

    function triggerCurrent() {
        if (buttonIndex === 0) {
            resumeClicked()
        } else {
            startOverClicked()
        }
    }

    Rectangle {
        anchors.fill: parent
        color: Theme.scrim
        opacity: Theme.opacityMuted
    }

    MouseArea {
        anchors.fill: parent
        onClicked: root.cancelled()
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
                text: root.titleText
                color: Theme.textPrimary
                font.family: Theme.fontFamily
                font.pixelSize: Theme.titleSize
                font.weight: Theme.weightSemiBold
                wrapMode: Text.WordWrap
            }

            Text {
                width: parent.width
                text: root.message
                color: Theme.textSecondary
                font.family: Theme.fontFamily
                font.pixelSize: Theme.bodySize
                wrapMode: Text.WordWrap
            }

            Row {
                width: parent.width
                spacing: Theme.space3

                RilfinButton {
                    objectName: "resumeButton"
                    width: (parent.width - Theme.space3) / 2
                    text: root.resumeText
                    keyboardFocus: root.buttonIndex === 0
                    focusPolicy: Qt.NoFocus
                    onClicked: root.resumeClicked()
                }

                RilfinButton {
                    objectName: "startOverButton"
                    width: (parent.width - Theme.space3) / 2
                    text: root.startOverText
                    keyboardFocus: root.buttonIndex === 1
                    focusPolicy: Qt.NoFocus
                    onClicked: root.startOverClicked()
                }
            }
        }
    }
}
