import QtQuick
import Rilfin

Rectangle {
    id: root

    property int cornerRadius: Theme.radiusMedium
    property bool animated: true

    color: Theme.skeleton
    radius: root.cornerRadius
    clip: true

    Rectangle {
        id: shimmer

        width: Math.max(Theme.space6, root.width * 0.35)
        height: root.height
        color: Theme.skeletonHighlight
        opacity: Theme.opacitySubtle
        x: -width

        NumberAnimation on x {
            from: -shimmer.width
            to: root.width
            duration: Theme.shimmerDuration
            loops: Animation.Infinite
            running: root.animated && !Theme.reduceMotion && root.visible && root.width > 0
        }
    }
}
