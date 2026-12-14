import QtQuick
import QtQuick.Window
import Rilfin

Item {
    id: root

    property var hero: ({})
    property bool focused: false
    property bool suspended: false
    property int heroCount: 1
    property int heroIndex: 0

    readonly property bool hovered: heroHover.hovered
        && (root.Window.window ? root.Window.window.active : false)

    signal actionClicked()
    signal heroSelected(int index)

    readonly property bool hasHero: heroTitle !== ""
    readonly property string heroTitle: hero && hero.title !== undefined ? hero.title : ""
    readonly property string heroEpisodeTitle: hero && hero.episodeTitle !== undefined
        ? hero.episodeTitle : ""
    readonly property string heroMeta: hero && hero.meta !== undefined ? hero.meta : ""
    readonly property string heroOverview: hero && hero.overview !== undefined ? hero.overview : ""
    readonly property bool heroResume: hero && hero.resume !== undefined ? hero.resume : false
    readonly property string heroEyebrow: hero && hero.eyebrow !== undefined ? hero.eyebrow
        : (hero && hero.episodeTitle !== undefined ? hero.episodeTitle : "")
    readonly property string logoSource: !suspended && hero && hero.logoTag
        ? app.images.build(hero.logoItemId, "Logo", 0, hero.logoTag,
                           Theme.heroLogoMaxWidth, Theme.heroLogoMaxHeight, 90)
        : ""
    readonly property int backdropWidth: Math.min(
        Math.ceil(width / Theme.heroImageSizeStep) * Theme.heroImageSizeStep,
        Theme.heroImageMaxWidth)
    readonly property int backdropHeight: Math.min(
        Math.ceil(height / Theme.heroImageSizeStep) * Theme.heroImageSizeStep,
        Theme.heroImageMaxHeight)

    readonly property string backdropSource: !suspended && hero && hero.backdropTag
        && backdropWidth > 0
        ? app.images.build(hero.backdropItemId,
                           hero.backdropIsPrimary ? "Primary" : "Backdrop",
                           0, hero.backdropTag, backdropWidth, backdropHeight, 90)
        : ""
    clip: true

    onHeroChanged: {
        heroContent.opacity = 0
        heroFade.restart()
    }

    NumberAnimation {
        id: heroFade
        target: heroContent
        property: "opacity"
        from: 0
        to: 1
        duration: Theme.motionSlow
        easing.type: Theme.easeOut
    }

    HoverHandler {
        id: heroHover
    }

    Rectangle {
        anchors.fill: parent
        gradient: Gradient {
            GradientStop { position: 0.0; color: Theme.backgroundElevated }
            GradientStop { position: 1.0; color: Theme.background }
        }
    }

    CrossFadeImage {
        id: backdrop

        anchors.fill: parent
        source: root.backdropSource
        fillMode: Image.PreserveAspectCrop
        cache: false
        visible: root.backdropSource !== ""
    }

    Skeleton {
        anchors.fill: parent
        cornerRadius: 0
        visible: root.backdropSource !== ""
            && !backdrop.ready
            && backdrop.currentStatus !== Image.Error
    }

    Rectangle {
        anchors.fill: parent
        gradient: Gradient {
            orientation: Gradient.Horizontal
            GradientStop { position: 0.0; color: Theme.scrimMedium }
            GradientStop { position: 0.5; color: Theme.scrimSoft }
            GradientStop { position: 0.82; color: Theme.transparent }
            GradientStop { position: 1.0; color: Theme.transparent }
        }
    }

    Rectangle {
        anchors.fill: parent
        gradient: Gradient {
            GradientStop { position: 0.0; color: Theme.scrimTransparent }
            GradientStop { position: 0.45; color: Theme.scrimTransparent }
            GradientStop { position: 0.82; color: Theme.scrimSoft }
            GradientStop { position: 1.0; color: Theme.background }
        }
    }

    Column {
        id: heroContent

        anchors.left: parent.left
        anchors.bottom: parent.bottom
        anchors.margins: Theme.space7
        width: Math.min(root.width - Theme.space7 * 2, Theme.heroContentMaxWidth)
        spacing: Theme.space3

        Text {
            width: parent.width
            visible: root.heroEyebrow !== "" && root.heroEyebrow !== root.heroTitle
            text: root.heroEyebrow
            color: Theme.heroTextSecondary
            font.family: Theme.fontFamily
            font.pixelSize: Theme.labelSize
            font.weight: Theme.weightMedium
            elide: Text.ElideRight
            maximumLineCount: 1
        }

        Image {
            id: heroLogo

            width: Math.min(parent.width, Theme.heroLogoMaxWidth)
            height: Theme.heroLogoMaxHeight
            source: root.logoSource
            fillMode: Image.PreserveAspectFit
            horizontalAlignment: Image.AlignLeft
            verticalAlignment: Image.AlignVCenter
            asynchronous: true
            cache: false
            visible: root.logoSource !== "" && status === Image.Ready
        }

        Text {
            width: parent.width
            visible: !heroLogo.visible
            text: root.heroTitle
            color: Theme.heroTextPrimary
            font.family: Theme.fontFamily
            font.pixelSize: Theme.displaySize
            font.weight: Theme.weightBold
            font.letterSpacing: Theme.heroTitleLetterSpacing
            wrapMode: Text.WordWrap
            maximumLineCount: 2
            elide: Text.ElideRight
        }

        Text {
            width: parent.width
            visible: text !== ""
            text: root.heroMeta
            color: Theme.heroTextSecondary
            font.family: Theme.fontFamily
            font.pixelSize: Theme.labelSize
            font.weight: Theme.weightMedium
            elide: Text.ElideRight
        }

        Text {
            width: parent.width
            visible: text !== ""
            text: root.heroOverview
            color: Theme.heroTextSecondary
            font.family: Theme.fontFamily
            font.pixelSize: Theme.bodySize
            wrapMode: Text.WordWrap
            maximumLineCount: 3
            elide: Text.ElideRight
            lineHeight: Theme.bodyLineHeight
        }

        Item {
            width: parent.width
            height: Theme.space2
        }

        RilfinButton {
            objectName: "heroPlayButton"
            width: Theme.heroButtonWidth
            text: root.heroResume ? qsTr("Resume") : qsTr("Play")
            keyboardFocus: root.focused
            onClicked: root.actionClicked()
        }

        Row {
            visible: root.heroCount > 1
            spacing: Theme.heroDotSpacing

            Repeater {
                model: root.heroCount

                Rectangle {
                    readonly property bool selected: index === root.heroIndex

                    width: selected ? Theme.heroDotActiveWidth : Theme.heroDotSize
                    height: Theme.heroDotSize
                    radius: Theme.radiusPill
                    color: selected ? Theme.accent : Theme.heroTextTertiary

                    Behavior on width {
                        NumberAnimation {
                            duration: Theme.motionFast
                            easing.type: Theme.easeOut
                        }
                    }

                    MouseArea {
                        anchors.fill: parent
                        cursorShape: Qt.PointingHandCursor
                        onClicked: root.heroSelected(index)
                    }
                }
            }
        }
    }
}
