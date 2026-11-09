import QtQuick
import QtQuick.Controls
import Reel

TextField {
    id: control

    implicitHeight: Theme.controlHeight
    color: Theme.textPrimary
    placeholderTextColor: Theme.textTertiary
    selectionColor: Theme.surfaceActive
    selectedTextColor: Theme.textPrimary
    font.family: Theme.fontFamily
    font.pixelSize: Theme.bodySize
    leftPadding: Theme.space4
    rightPadding: Theme.space4
    topPadding: Theme.space2
    bottomPadding: Theme.space2
    selectByMouse: true

    background: Rectangle {
        color: Theme.surface
        radius: Theme.radiusMedium
        border.width: control.activeFocus ? Theme.focusRingWidth : Theme.hairlineWidth
        border.color: control.activeFocus ? Theme.focus : Theme.line
    }
}
