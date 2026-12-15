import QtQuick
import Rilfin

Item {
    id: row

    property string title: ""
    property var sourceModel: null
    property bool loading: false
    property string kind: "poster"
    property int focusedIndex: 0
    property bool hasFocus: false
    property string libraryId: ""
    property bool active: false
    property bool manageVisibility: true
    property bool suspended: false
    property bool paused: false

    readonly property int itemCount: sourceModel && sourceModel.count !== undefined
        ? sourceModel.count
        : 0
    readonly property int tileWidth: kind === "poster" ? Theme.posterWidth : Theme.episodeThumbWidth
    readonly property int tileHeight: kind === "poster" ? Theme.posterHeight : Theme.episodeThumbHeight
    readonly property int textAreaHeight: Theme.showTitlesUnderPosters
        ? (Theme.space3 + Theme.space5 + Theme.space4) : 0
    readonly property int edgePadding: Math.ceil(
        tileWidth * (Theme.posterHoverScale - 1) / 2
        + Theme.focusRingOffset + Theme.focusRingWidth)

    signal itemClicked(int index)
    signal itemActivated(int index)

    width: parent ? parent.width : 0
    height: implicitHeight
    implicitHeight: content.implicitHeight
    visible: false

    function updateVisibility() {
        if (!manageVisibility) {
            return
        }
        visible = itemCount > 0 || loading
    }

    onItemCountChanged: updateVisibility()
    onLoadingChanged: updateVisibility()
    Component.onCompleted: updateVisibility()

    Connections {
        target: row.sourceModel

        function onCountChanged() {
            row.updateVisibility()
        }

        function onLoadingChanged() {
            row.updateVisibility()
        }
    }

    onHasFocusChanged: {
        if (hasFocus) {
            list.positionViewAtIndex(list.currentIndex, ListView.Contain)
        }
    }

    Column {
        id: content

        width: parent.width
        spacing: Theme.space4

        Text {
            width: parent.width
            text: row.title
            visible: text !== ""
            color: Theme.textPrimary
            font.family: Theme.fontFamily
            font.pixelSize: Theme.subheadingSize
            font.weight: Theme.weightSemiBold
            elide: Text.ElideRight
            maximumLineCount: 1
        }

        Item {
            width: parent.width
            height: row.tileHeight + row.textAreaHeight + row.edgePadding * 2

            ListView {
                id: list

                anchors.left: parent.left
                anchors.right: parent.right
                anchors.top: parent.top
                height: row.tileHeight + row.textAreaHeight + row.edgePadding * 2
                orientation: ListView.Horizontal
                spacing: Theme.posterGap
                model: row.active ? row.sourceModel : null
                visible: row.active && row.itemCount > 0
                clip: false
                boundsBehavior: Flickable.StopAtBounds
                currentIndex: row.focusedIndex

                delegate: MediaTile {
                    objectName: "tile-" + model.itemId
                    y: row.edgePadding
                    z: row.hasFocus && index === row.focusedIndex ? 1 : 0
                    width: row.tileWidth
                    tileWidth: row.tileWidth
                    tileHeight: row.tileHeight
                    title: model.title
                    subtitle: model.subtitle
                    imageSource: !row.suspended && model.imageTag
                        ? app.images.build(model.imageItemId, model.imageType, 0, model.imageTag,
                                           row.tileWidth, row.tileHeight,
                                           row.kind === "poster" ? 80 : 75)
                        : ""
                    progress: model.progress
                    showProgress: model.showProgress
                    focused: row.hasFocus && index === row.focusedIndex
                    paused: row.paused

                    onClicked: {
                        row.focusedIndex = index
                        row.itemClicked(index)
                    }
                }

                onCurrentIndexChanged: {
                    if (row.hasFocus) {
                        positionViewAtIndex(currentIndex, ListView.Contain)
                    }
                }
            }

            Row {
                anchors.left: parent.left
                anchors.top: parent.top
                anchors.topMargin: row.edgePadding
                spacing: Theme.posterGap
                visible: (row.loading && row.itemCount === 0)
                    || (!row.active && row.itemCount > 0)

                Repeater {
                    model: 4

                    Item {
                        width: row.tileWidth
                        height: row.tileHeight + row.textAreaHeight

                        Skeleton {
                            width: row.tileWidth
                            height: row.tileHeight
                            animated: row.active && !row.paused
                        }

                        Skeleton {
                            anchors.top: parent.top
                            anchors.topMargin: row.tileHeight + Theme.space2
                            width: row.tileWidth * 0.72
                            height: Theme.space3
                            cornerRadius: Theme.radiusSmall
                            animated: row.active && !row.paused
                        }

                        Skeleton {
                            anchors.top: parent.top
                            anchors.topMargin: row.tileHeight + Theme.space2 + Theme.space5
                            width: row.tileWidth * 0.42
                            height: Theme.space2
                            cornerRadius: Theme.radiusSmall
                            animated: row.active && !row.paused
                        }
                    }
                }
            }
        }
    }
}
