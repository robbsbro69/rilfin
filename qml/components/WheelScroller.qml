import QtQuick
import Rilfin

Item {
    id: root

    visible: false
    width: 0
    height: 0

    property Item target: null
    property real stepPixels: 0
    property bool animate: true
    property real targetY: 0
    property bool running: false

    readonly property real maxY: target
        ? Math.max(0, target.contentHeight - target.height)
        : 0

    function clampY(value) {
        return Math.max(0, Math.min(maxY, value))
    }

    function stop() {
        scrollAnimation.stop()
        running = false
        targetY = target ? target.contentY : 0
    }

    function handleWheel(event) {
        if (!target) {
            return false
        }
        const pixel = event.pixelDelta ? event.pixelDelta.y : 0
        const angle = event.angleDelta ? event.angleDelta.y : 0
        if (pixel === 0 && angle === 0) {
            return false
        }

        // A scroll phase means a touchpad/smooth gesture. For mouse wheels
        // angleDelta is authoritative even if a platform also supplies a
        // pixelDelta alongside it.
        const phased = event.phase !== undefined && Number(event.phase) !== 0
        const pixelPrecise = pixel !== 0 && (angle === 0 || phased)
        if (pixelPrecise) {
            scrollAnimation.stop()
            running = false
            const next = clampY(target.contentY
                                - pixel * Theme.wheelScrollSpeedMultiplier)
            target.contentY = next
            targetY = next
            event.accepted = true
            return true
        }

        if (angle !== 0) {
            const notches = angle / 120.0
            scrollBy(-notches * stepPixels * Theme.wheelScrollSpeedMultiplier)
            event.accepted = true
            return true
        }
        return false
    }

    function scrollBy(pixels) {
        if (!target || pixels === 0) {
            return
        }
        // Retarget from the pending destination so rapid wheel events queue up
        // instead of discarding motion that the previous animation has not
        // finished yet.
        const base = running ? targetY : target.contentY
        const desired = clampY(base + pixels)
        targetY = desired
        if (!animate || Theme.wheelScrollDuration <= 0) {
            scrollAnimation.stop()
            running = false
            target.contentY = desired
            return
        }
        const from = target.contentY
        if (Math.abs(desired - from) < 0.01) {
            scrollAnimation.stop()
            running = false
            return
        }
        scrollAnimation.stop()
        scrollAnimation.from = from
        scrollAnimation.to = desired
        scrollAnimation.restart()
        running = true
    }

    NumberAnimation {
        id: scrollAnimation

        target: root.target
        property: "contentY"
        duration: Theme.wheelScrollDuration
        easing.type: Theme.easeOut
        onFinished: {
            root.running = false
            root.targetY = root.target ? root.target.contentY : 0
        }
    }
}
