import QtQuick
import Rilfin

Item {
    id: root

    property int tileWidth: Theme.posterWidth
    property int tileHeight: Theme.posterHeight
    property string title: ""
    property string subtitle: ""
    property string imageSource: ""
    property real progress: 0
    property bool showProgress: false
    property bool focused: false
    property bool paused: false
    property string placeholderIcon: "film"

    signal clicked()

    readonly property bool hovered: pointer.containsMouse
    readonly property bool scaled: hovered || focused
    readonly property int imageStatus: image.status
    readonly property real scaleExpansion: tileWidth * (Theme.posterHoverScale - 1) / 2
    readonly property int ringExtent: Math.ceil(scaleExpansion + Theme.focusRingOffset
                                                + Theme.focusRingWidth)
    readonly property int textTopMargin: Theme.space3
    readonly property int textAreaHeight: Theme.showTitlesUnderPosters
        ? (textTopMargin + Theme.space5 + Theme.space4)
        : 0

    width: tileWidth
    height: tileHeight + textAreaHeight

    Item {
        id: artArea

        width: root.tileWidth
        height: root.tileHeight

        Rectangle {
            x: -(Theme.space3)
            y: -(Theme.space3) + Theme.shadowOffsetY
            width: artArea.width + Theme.space3 * 2
            height: artArea.height + Theme.space3 * 2
            radius: Theme.posterRadius + Theme.space3
            color: Theme.scrim
            opacity: root.scaled ? Theme.shadowOpacity * 0.3 : 0
            visible: opacity > 0

            Behavior on opacity {
                NumberAnimation {
                    duration: Theme.motionFast
                    easing.type: Theme.easeOut
                }
            }
        }

        Rectangle {
            x: -(Theme.space2)
            y: -(Theme.space2) + Theme.shadowOffsetY
            width: artArea.width + Theme.space2 * 2
            height: artArea.height + Theme.space2 * 2
            radius: Theme.posterRadius + Theme.space2
            color: Theme.scrim
            opacity: root.scaled ? Theme.shadowOpacity * 0.6 : 0
            visible: opacity > 0

            Behavior on opacity {
                NumberAnimation {
                    duration: Theme.motionFast
                    easing.type: Theme.easeOut
                }
            }
        }

        Item {
            id: frame

            anchors.fill: parent
            transformOrigin: Item.Center
            scale: root.scaled ? Theme.posterHoverScale : 1.0

            Behavior on scale {
                NumberAnimation {
                    duration: Theme.motionFast
                    easing.type: Theme.easeOut
                }
            }

            Rectangle {
                id: frameRect

                anchors.fill: parent
                radius: Theme.posterRadius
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
                    cornerRadius: frameRect.radius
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
                        name: root.placeholderIcon
                        size: Theme.iconSizeLarge
                        color: Theme.textTertiary
                    }
                }

                Rectangle {
                    anchors.fill: parent
                    radius: frameRect.radius
                    color: Theme.transparent
                    border.width: Theme.hairlineWidth
                    border.color: Theme.posterHairline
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

        Rectangle {
            anchors.fill: artArea
            anchors.margins: -root.ringExtent
            radius: Theme.posterRadius + root.ringExtent
            color: Theme.transparent
            border.width: root.focused ? Theme.focusRingWidth : 0
            border.color: Theme.focusRing
            visible: root.focused
        }
    }

    Text {
        id: titleText

        anchors.top: artArea.bottom
        anchors.topMargin: root.textTopMargin
        width: root.width
        height: Theme.space5
        visible: Theme.showTitlesUnderPosters
        text: root.title
        color: Theme.textPrimary
        font.family: Theme.fontFamily
        font.pixelSize: Theme.labelSize
        font.weight: Theme.weightMedium
        elide: Text.ElideRight
        maximumLineCount: 1
        wrapMode: Text.NoWrap
    }

    Text {
        anchors.top: titleText.bottom
        width: root.width
        height: Theme.space4
        visible: Theme.showTitlesUnderPosters
        text: root.subtitle
        color: Theme.textSecondary
        font.family: Theme.fontFamily
        font.pixelSize: Theme.captionSize
        elide: Text.ElideRight
        maximumLineCount: 1
        wrapMode: Text.NoWrap
    }

    MouseArea {
        id: pointer

        anchors.fill: parent
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        onClicked: root.clicked()
    }
}
