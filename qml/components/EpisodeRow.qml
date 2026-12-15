import QtQuick
import Rilfin

Item {
    id: root

    property string title: ""
    property string subtitle: ""
    property string overview: ""
    property string imageSource: ""
    property real progress: 0
    property bool showProgress: false
    property bool watched: false
    property bool focused: false
    property bool paused: false

    signal clicked()

    readonly property bool hovered: pointer.containsMouse

    width: parent ? parent.width : 0
    height: Math.max(Theme.episodeThumbHeight, info.implicitHeight) + Theme.space3 * 2

    Rectangle {
        anchors.fill: parent
        radius: Theme.radiusMedium
        color: root.focused
            ? Theme.surface
            : root.hovered
                ? Theme.surfaceHover
                : Theme.transparent
        border.width: root.focused ? Theme.focusRingWidth : 0
        border.color: Theme.focus
    }

    Row {
        id: content

        anchors.fill: parent
        anchors.margins: Theme.space3
        spacing: Theme.space4

        Item {
            width: Theme.episodeThumbWidth
            height: Theme.episodeThumbHeight

            Rectangle {
                id: thumbFrame

                anchors.fill: parent
                radius: Theme.radiusMedium
                color: Theme.surface
                clip: true

                Image {
                    id: image

                    anchors.fill: parent
                    source: root.imageSource
                    fillMode: Image.PreserveAspectCrop
                    asynchronous: true
                    cache: false
                    smooth: true
                    visible: status === Image.Ready
                }

                Skeleton {
                    anchors.fill: parent
                    cornerRadius: thumbFrame.radius
                    animated: !root.paused
                    visible: root.imageSource !== ""
                        && image.status !== Image.Ready
                        && image.status !== Image.Error
                }

                Rectangle {
                    anchors.fill: parent
                    color: Theme.surface
                    visible: root.imageSource === "" || image.status === Image.Error

                    Icon {
                        anchors.centerIn: parent
                        name: "film"
                        size: Theme.iconSizeLarge
                        color: Theme.textTertiary
                    }
                }

                Rectangle {
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.bottom: parent.bottom
                    height: Theme.progressBarHeight
                    color: Theme.progressTrack
                    visible: root.showProgress

                    Rectangle {
                        anchors.left: parent.left
                        anchors.top: parent.top
                        anchors.bottom: parent.bottom
                        width: parent.width * Math.max(0, Math.min(1, root.progress))
                        color: Theme.progressFill
                    }
                }
            }
        }

        Column {
            id: info

            width: parent.width - Theme.episodeThumbWidth - Theme.space4
            anchors.verticalCenter: parent.verticalCenter
            spacing: Theme.space2

            Text {
                width: parent.width
                text: root.title
                color: Theme.textPrimary
                font.family: Theme.fontFamily
                font.pixelSize: Theme.subheadingSize
                font.weight: Theme.weightMedium
                elide: Text.ElideRight
                maximumLineCount: 1
            }

            Text {
                width: parent.width
                text: root.subtitle
                color: Theme.textSecondary
                font.family: Theme.fontFamily
                font.pixelSize: Theme.labelSize
                elide: Text.ElideRight
                maximumLineCount: 1
            }

            Text {
                width: parent.width
                text: root.overview
                visible: text !== ""
                color: Theme.textSecondary
                font.family: Theme.fontFamily
                font.pixelSize: Theme.captionSize
                wrapMode: Text.WordWrap
                maximumLineCount: 2
                elide: Text.ElideRight
                lineHeight: Theme.bodyLineHeight
            }

            Row {
                spacing: Theme.space2
                visible: root.watched

                Icon {
                    name: "check"
                    size: Theme.iconSizeSmall
                    color: Theme.textTertiary
                    anchors.verticalCenter: parent.verticalCenter
                }

                Text {
                    text: qsTr("Watched")
                    color: Theme.textTertiary
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.captionSize
                    anchors.verticalCenter: parent.verticalCenter
                }
            }
        }
    }

    MouseArea {
        id: pointer

        anchors.fill: parent
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        onClicked: root.clicked()
    }
}
