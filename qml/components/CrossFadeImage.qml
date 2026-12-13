import QtQuick
import Rilfin

Item {
    id: root

    property url source
    property int fillMode: Image.PreserveAspectCrop
    property bool asynchronous: true
    property bool cache: true

    property url previousSource

    readonly property int currentStatus: activeImage.status
    readonly property bool ready: activeImage.status === Image.Ready

    onSourceChanged: {
        if (root.source.toString() === "") {
            activeImage.source = ""
            oldLoader.active = false
            previousSource = ""
            return
        }

        if (activeImage.source.toString() === root.source.toString()) {
            return
        }

        if (activeImage.source.toString() === "" || Theme.reduceMotion) {
            oldLoader.active = false
            previousSource = ""
            activeImage.source = root.source
            return
        }

        previousSource = activeImage.source
        oldLoader.active = true
        activeImage.source = root.source
        fadeTimer.restart()
    }

    Timer {
        id: fadeTimer

        interval: Theme.crossFadeCleanupDelay
        repeat: false
        onTriggered: {
            oldLoader.active = false
            previousSource = ""
        }
    }

    Loader {
        id: oldLoader

        anchors.fill: parent
        active: false

        sourceComponent: Image {
            anchors.fill: parent
            source: root.previousSource
            fillMode: root.fillMode
            asynchronous: root.asynchronous
            cache: root.cache
            smooth: true

            NumberAnimation on opacity {
                from: 1
                to: 0
                duration: Theme.motionSlow
                easing.type: Theme.easeOut
                running: true
            }
        }
    }

    Image {
        id: activeImage

        anchors.fill: parent
        fillMode: root.fillMode
        asynchronous: root.asynchronous
        cache: root.cache
        smooth: true
        opacity: status === Image.Ready ? 1 : 0

        Behavior on opacity {
            NumberAnimation {
                duration: Theme.motionSlow
                easing.type: Theme.easeOut
            }
        }
    }
}
