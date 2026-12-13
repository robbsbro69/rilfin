import QtQuick
import Rilfin

Item {
    id: control

    property string text: ""
    property bool keyboardFocus: false
    readonly property bool hovered: pointer.containsMouse
    readonly property bool down: pointer.pressed && pointer.containsMouse

    signal clicked()

    implicitWidth: label.implicitWidth + Theme.space7 * 2
    implicitHeight: Theme.controlHeight
    focusPolicy: Qt.StrongFocus
    activeFocusOnTab: focusPolicy !== Qt.NoFocus
    Accessible.role: Accessible.Button
    Accessible.name: text
    Accessible.focusable: true
    Accessible.onPressAction: clicked()

    Rectangle {
        anchors.fill: parent
        color: !control.enabled
            ? Theme.surface
            : control.down
                ? Qt.darker(Theme.accent, 1.15)
                : control.hovered
                    ? Qt.lighter(Theme.accent, 1.08)
                    : Theme.accent
        radius: Theme.radiusMedium
        border.width: (control.activeFocus || control.keyboardFocus)
            ? Theme.focusRingWidth : 0
        border.color: Theme.focusRing
    }

    Text {
        id: label

        anchors.fill: parent
        text: control.text
        color: control.enabled ? Theme.accentText : Theme.textDisabled
        font.family: Theme.fontFamily
        font.pixelSize: Theme.bodySize
        font.weight: Theme.weightSemiBold
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }

    MouseArea {
        id: pointer

        anchors.fill: parent
        hoverEnabled: true
        enabled: control.enabled
        cursorShape: Qt.PointingHandCursor
        onClicked: control.clicked()
    }

    Keys.onSpacePressed: (event) => {
        if (control.enabled) {
            control.clicked()
        }
        event.accepted = true
    }
    Keys.onReturnPressed: (event) => {
        if (control.enabled) {
            control.clicked()
        }
        event.accepted = true
    }
}
