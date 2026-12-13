import QtQuick
import Rilfin

Item {
    id: root

    property real value: 0
    property real maximum: 0
    property bool interactive: true
    property int barHeight: Theme.playerProgressHeight
    property bool showHandle: true
    property var markers: []
    property var bufferedRanges: []

    signal seekRequested(real value)

    implicitHeight: Theme.space6
    height: implicitHeight

    readonly property real fraction: root.maximum > 0
        ? Math.max(0, Math.min(1, root.value / root.maximum))
        : 0
    readonly property bool hovering: pointer.containsMouse
    readonly property bool scrubbing: pointer.pressed
    readonly property real pointerFraction: Math.max(0, Math.min(1,
        pointer.mouseX / Math.max(1, width)))
    // The accent fill and the handle only follow the real playback position.
    // They move with the pointer only while the mouse button is held down.
    readonly property real fillFraction: scrubbing ? pointerFraction : fraction
    // Hover previews use the pointer position; they never touch the fill.
    readonly property real previewFraction: (hovering || scrubbing)
        ? pointerFraction
        : fraction
    readonly property real previewSeconds: root.maximum > 0
        ? root.maximum * root.previewFraction
        : 0

    Rectangle {
        anchors.verticalCenter: parent.verticalCenter
        width: parent.width
        height: root.barHeight
        radius: Theme.radiusPill
        color: Theme.lineStrong
    }

    Repeater {
        model: root.bufferedRanges

        Rectangle {
            required property var modelData

            anchors.verticalCenter: parent.verticalCenter
            x: root.width * Math.max(0, Math.min(1, modelData.start))
            width: root.width * Math.max(0, Math.min(1,
                modelData.end - modelData.start))
            height: root.barHeight
            radius: Theme.radiusPill
            color: Theme.textTertiary
            opacity: 0.45
        }
    }

    Rectangle {
        anchors.verticalCenter: parent.verticalCenter
        width: parent.width * root.fillFraction
        height: root.barHeight
        radius: Theme.radiusPill
        color: root.interactive ? Theme.progressFill : Theme.textDisabled
    }

    Repeater {
        model: root.markers

        Rectangle {
            required property var modelData

            anchors.verticalCenter: parent.verticalCenter
            x: Math.round(root.width * Math.max(0, Math.min(1, modelData)))
            width: Math.max(1, Theme.hairlineWidth)
            height: root.barHeight + Theme.space2
            color: Theme.textTertiary
            opacity: 0.55
        }
    }

    // Thin hover marker: shows where the pointer is without changing the fill.
    Rectangle {
        anchors.verticalCenter: parent.verticalCenter
        x: Math.max(0, Math.min(root.width - width,
                                root.width * root.pointerFraction - width / 2))
        width: Theme.hairlineWidth
        height: root.barHeight + Theme.space1
        color: Theme.textPrimary
        opacity: 0.45
        visible: root.interactive && root.hovering && !root.scrubbing
    }

    Rectangle {
        anchors.verticalCenter: parent.verticalCenter
        x: Math.max(0, Math.min(root.width - width,
                                parent.width * root.fillFraction - width / 2))
        width: Theme.space3
        height: Theme.space3
        radius: Theme.radiusPill
        color: Theme.accent
        visible: root.showHandle && (root.hovering || root.scrubbing)
    }

    MouseArea {
        id: pointer

        anchors.fill: parent
        anchors.topMargin: -Theme.space2
        anchors.bottomMargin: -Theme.space2
        enabled: root.interactive
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor

        onReleased: {
            if (root.maximum > 0) {
                root.seekRequested(root.maximum * Math.max(0, Math.min(1, mouseX / Math.max(1, width))))
            }
        }
    }
}
