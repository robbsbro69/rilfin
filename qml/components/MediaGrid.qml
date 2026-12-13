import QtQuick
import Rilfin

Item {
    id: root

    property var sourceModel: null
    property bool suspended: false
    property int focusedIndex: 0
    property bool hasFocus: false
    property bool loading: false
    property bool loadingMore: false
    property string emptyMessage: ""
    property string emptyHint: qsTr("Try another filter, or check that this library has media.")
    property string errorMessage: ""
    property string placeholderIcon: "film"

    readonly property int itemCount: sourceModel && sourceModel.count !== undefined
        ? sourceModel.count
        : 0
    readonly property int columns: Math.max(
        2, Math.floor((width + Theme.posterGridGap)
                      / (Theme.posterWidth + Theme.posterGridGap)))
    readonly property real cellWidth: width > 0
        ? width / columns
        : Theme.posterWidth + Theme.posterGridGap
    readonly property int tileWidth: width > 0
        ? Math.floor((width - (columns - 1) * Theme.posterGridGap) / columns)
        : Theme.posterWidth
    readonly property int tileHeight: Math.round(
        tileWidth * Theme.posterHeight / Theme.posterWidth)
    readonly property int edgePadding: Math.ceil(
        tileWidth * (Theme.posterHoverScale - 1) / 2
        + Theme.focusRingOffset + Theme.focusRingWidth)
    readonly property int textAreaHeight: Theme.showTitlesUnderPosters
        ? (Theme.space3 + Theme.space5 + Theme.space4) : 0
    readonly property int cellHeight: tileHeight + textAreaHeight
        + edgePadding * 2 + Theme.space4

    signal itemClicked(int index)
    signal nearEnd()

    function ensureVisible(index) {
        if (index >= 0) {
            wheelAnimation.stop()
            grid.positionViewAtIndex(index, GridView.Contain)
        }
    }

    function scrollByPixels(pixels) {
        const maxY = Math.max(0, grid.contentHeight - grid.height)
        const target = Math.max(0, Math.min(maxY, grid.contentY + pixels))
        wheelAnimation.stop()
        wheelAnimation.from = grid.contentY
        wheelAnimation.to = target
        wheelAnimation.start()
    }

    function handleWheel(event) {
        const pixelDelta = event.pixelDelta ? event.pixelDelta.y : 0
        if (pixelDelta !== 0) {
            wheelAnimation.stop()
            const maxY = Math.max(0, grid.contentHeight - grid.height)
            grid.contentY = Math.max(0, Math.min(maxY, grid.contentY - pixelDelta))
            event.accepted = true
            return
        }
        const angleDelta = event.angleDelta ? event.angleDelta.y : 0
        if (angleDelta !== 0) {
            const notches = angleDelta / 120.0
            const step = grid.cellHeight * Theme.wheelScrollRowsGrid
                * Theme.wheelScrollSpeedMultiplier
            scrollByPixels(-notches * step)
            event.accepted = true
        }
    }

    function focusIndex(index) {
        if (itemCount > 0) {
            focusedIndex = Math.max(0, Math.min(itemCount - 1, index))
            ensureVisible(focusedIndex)
        }
    }

    GridView {
        id: grid

        objectName: "mediaGridView"

        anchors.fill: parent
        visible: root.itemCount > 0
        cellWidth: root.cellWidth
        cellHeight: root.cellHeight
        model: root.sourceModel
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        cacheBuffer: root.cellHeight * 5
        currentIndex: root.focusedIndex
        focus: false

        onMovementStarted: wheelAnimation.stop()

        WheelHandler {
            acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
            blocking: true
            onWheel: (event) => root.handleWheel(event)
        }

        NumberAnimation {
            id: wheelAnimation
            target: grid
            property: "contentY"
            duration: Theme.wheelScrollDuration
            easing.type: Theme.easeOut
        }

        onContentYChanged: {
            if (contentHeight > height && contentY + height >= contentHeight - cellHeight * 2) {
                root.nearEnd()
            }
        }

        delegate: Item {
            width: grid.cellWidth
            height: grid.cellHeight
            z: root.hasFocus && index === root.focusedIndex ? 1 : 0

            MediaTile {
                objectName: "tile-" + model.itemId
                y: root.edgePadding
                anchors.horizontalCenter: parent.horizontalCenter
                width: root.tileWidth
                tileWidth: root.tileWidth
                tileHeight: root.tileHeight
                title: model.title
                subtitle: model.subtitle
                imageSource: !root.suspended && model.imageTag
                    ? app.images.build(model.imageItemId, model.imageType, 0, model.imageTag,
                                       root.tileWidth, root.tileHeight, 80)
                    : ""
                progress: model.progress
                showProgress: model.showProgress
                focused: root.hasFocus && index === root.focusedIndex
                placeholderIcon: root.placeholderIcon

                onClicked: {
                    root.focusedIndex = index
                    root.itemClicked(index)
                }
            }
        }
    }

    Grid {
        id: skeletonGrid

        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        columns: root.columns
        spacing: Theme.posterGridGap
        visible: root.loading && root.itemCount === 0

        Repeater {
            model: root.columns * 3

            Item {
                width: root.tileWidth
                height: root.tileHeight + Theme.space6 + Theme.space4

                Skeleton {
                    width: parent.width
                    height: root.tileHeight
                    animated: true
                }

                Skeleton {
                    anchors.top: parent.top
                    anchors.topMargin: root.tileHeight + Theme.space2
                    width: parent.width * 0.72
                    height: Theme.space3
                    cornerRadius: Theme.radiusSmall
                    animated: true
                }

                Skeleton {
                    anchors.top: parent.top
                    anchors.topMargin: root.tileHeight + Theme.space2 + Theme.space5
                    width: parent.width * 0.42
                    height: Theme.space2
                    cornerRadius: Theme.radiusSmall
                    animated: true
                }
            }
        }
    }

    Column {
        anchors.centerIn: parent
        width: Math.min(root.width - Theme.space7 * 2, Theme.formMaxWidth)
        spacing: Theme.space3
        visible: !root.loading && root.itemCount === 0
            && (root.errorMessage !== "" || root.emptyMessage !== "")

        Text {
            width: parent.width
            text: root.errorMessage !== "" ? root.errorMessage : root.emptyMessage
            color: root.errorMessage !== "" ? Theme.danger : Theme.textSecondary
            font.family: Theme.fontFamily
            font.pixelSize: Theme.headingSize
            font.weight: Theme.weightSemiBold
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.WordWrap
        }

        Text {
            width: parent.width
            visible: root.errorMessage === "" && root.emptyMessage !== ""
                && root.emptyHint !== ""
            text: root.emptyHint
            color: Theme.textTertiary
            font.family: Theme.fontFamily
            font.pixelSize: Theme.bodySize
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.WordWrap
        }
    }

    Text {
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.margins: Theme.space4
        text: qsTr("Loading more…")
        visible: root.loadingMore
        color: Theme.textTertiary
        font.family: Theme.fontFamily
        font.pixelSize: Theme.captionSize
    }
}
