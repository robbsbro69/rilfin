import QtQuick
import Rilfin

Item {
    id: control

    property alias text: input.text
    property alias cursorPosition: input.cursorPosition
    property alias selectionStart: input.selectionStart
    property alias selectionEnd: input.selectionEnd
    property alias echoMode: input.echoMode
    property alias inputMethodHints: input.inputMethodHints
    property alias selectByMouse: input.selectByMouse
    property alias font: input.font
    property alias color: input.color
    property alias selectionColor: input.selectionColor
    property alias selectedTextColor: input.selectedTextColor
    property string placeholderText: ""
    property string accessibleName: ""
    readonly property bool hasActiveFocus: input.activeFocus

    signal accepted()
    signal downPressed()
    signal upPressed()
    signal escapePressed()
    signal returnPressed()

    implicitWidth: implicitHeight * 4
    implicitHeight: Theme.controlHeight

    function forceActiveFocus() {
        input.forceActiveFocus()
    }

    Rectangle {
        id: background

        anchors.fill: parent
        color: Theme.surface
        radius: Theme.radiusMedium
        border.width: input.activeFocus ? Theme.focusRingWidth : Theme.hairlineWidth
        border.color: input.activeFocus ? Theme.focus : Theme.line
    }

    Text {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.verticalCenter: parent.verticalCenter
        anchors.leftMargin: input.leftPadding
        anchors.rightMargin: input.rightPadding
        text: control.placeholderText
        visible: input.text.length === 0
        color: Theme.textTertiary
        font: input.font
        elide: Text.ElideRight
        maximumLineCount: 1
    }

    TextInput {
        id: input

        objectName: control.objectName + "Input"
        Accessible.role: Accessible.EditableText
        Accessible.name: control.accessibleName !== ""
            ? control.accessibleName : control.placeholderText
        Accessible.passwordEdit: control.echoMode === TextInput.Password
        Accessible.focusable: true
        Accessible.description: control.echoMode === TextInput.Password
            ? control.accessibleName : ""
        anchors.fill: parent
        leftPadding: Theme.space4
        rightPadding: Theme.space4
        topPadding: Theme.space2
        bottomPadding: Theme.space2
        color: Theme.textPrimary
        selectionColor: Theme.surfaceActive
        selectedTextColor: Theme.textPrimary
        font.family: Theme.fontFamily
        font.pixelSize: Theme.bodySize
        selectByMouse: true
        activeFocusOnTab: true
        clip: true

        onAccepted: {
            control.accepted()
            control.returnPressed()
        }

        Keys.onDownPressed: (event) => {
            control.downPressed()
            event.accepted = true
        }
        Keys.onUpPressed: (event) => {
            control.upPressed()
            event.accepted = true
        }
        Keys.onEscapePressed: (event) => {
            control.escapePressed()
            event.accepted = true
        }
    }
}
