import QtQuick
import QtQuick.Controls
import Reel

Button {
    id: control

    property bool keyboardFocus: false

    implicitHeight: Theme.controlHeight
    font.family: Theme.fontFamily
    font.pixelSize: Theme.bodySize
    font.weight: Theme.weightSemiBold

    background: Rectangle {
        color: !control.enabled
            ? Theme.surface
            : control.down
                ? Qt.darker(Theme.accent, 1.15)
                : control.hovered
                    ? Qt.lighter(Theme.accent, 1.08)
                    : Theme.accent
        radius: Theme.radiusMedium
        border.width: (control.activeFocus || control.keyboardFocus) ? Theme.focusRingWidth : 0
        border.color: Theme.focusRing
    }

    contentItem: Text {
        text: control.text
        color: control.enabled ? Theme.accentText : Theme.textDisabled
        font: control.font
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }
}
