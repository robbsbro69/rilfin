import QtQuick
import QtQuick.Effects
import Rilfin

FocusScope {
    id: root

    objectName: "personScreen"

    property var controller: app.person
    property bool suspended: false
    property int focusSection: 1
    property int focusIndex: 0

    signal backRequested()
    signal itemActivated(string itemId)

    readonly property var person: controller.person
    readonly property bool hasPerson: person && person.id !== undefined
        && person.id !== ""
    readonly property string photoSource: !suspended && hasPerson && person.imageTag
        ? app.images.build(person.imageItemId, "Primary", 0, person.imageTag,
                           Theme.personPhotoSize * 2, Theme.personPhotoSize * 2, 90)
        : ""
    readonly property var details: {
        const rows = []
        if (person && person.birthDate !== undefined && person.birthDate !== "") {
            rows.push({ label: qsTr("Born"), value: person.birthDate })
        }
        if (person && person.deathDate !== undefined && person.deathDate !== "") {
            rows.push({ label: qsTr("Died"), value: person.deathDate })
        }
        if (person && person.birthPlace !== undefined && person.birthPlace !== "") {
            rows.push({ label: qsTr("From"), value: person.birthPlace })
        }
        return rows
    }

    function focusFirst() {
        forceActiveFocus()
        focusSection = 1
        Qt.callLater(function() { titleGrid.ensureVisible(focusIndex) })
    }

    function activateTitle(index) {
        if (!controller.titles || index < 0 || index >= controller.titles.count) {
            return
        }
        focusIndex = index
        const itemId = controller.titles.itemIdAt(index)
        if (itemId !== "") {
            itemActivated(itemId)
        }
    }

    Keys.onEscapePressed: root.backRequested()
    Keys.onPressed: (event) => {
        if (event.key === Qt.Key_Backspace) {
            root.backRequested()
            event.accepted = true
        } else if (event.key === Qt.Key_Up) {
            if (focusSection === 1 && focusIndex >= titleGrid.columns) {
                focusIndex -= titleGrid.columns
                titleGrid.ensureVisible(focusIndex)
            } else if (focusSection === 1) {
                focusSection = 0
            }
            event.accepted = true
        } else if (event.key === Qt.Key_Down) {
            if (focusSection === 0) {
                focusSection = 1
            } else if (focusIndex + titleGrid.columns < controller.titles.count) {
                focusIndex += titleGrid.columns
                titleGrid.ensureVisible(focusIndex)
            }
            event.accepted = true
        } else if (event.key === Qt.Key_Left) {
            if (focusSection === 1) {
                focusIndex = Math.max(0, focusIndex - 1)
                titleGrid.ensureVisible(focusIndex)
            }
            event.accepted = true
        } else if (event.key === Qt.Key_Right) {
            if (focusSection === 1) {
                focusIndex = Math.min(controller.titles.count - 1, focusIndex + 1)
                titleGrid.ensureVisible(focusIndex)
            }
            event.accepted = true
        } else if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter) {
            if (focusSection === 0) {
                root.backRequested()
            } else {
                root.activateTitle(focusIndex)
            }
            event.accepted = true
        }
    }

    onVisibleChanged: {
        if (visible) {
            focusIndex = 0
            Qt.callLater(root.focusFirst)
        }
    }

    Rectangle {
        anchors.fill: parent
        color: Theme.background
    }

    Column {
        id: layout

        anchors.fill: parent
        spacing: 0

        Item {
            id: header

            width: parent.width
            height: Math.max(Theme.personPhotoSize + Theme.space6,
                             headerColumn.implicitHeight) + Theme.space6

            Row {
                id: headerColumn

                anchors.left: parent.left
                anchors.right: parent.right
                anchors.top: parent.top
                anchors.leftMargin: Theme.space7
                anchors.rightMargin: Theme.space7
                anchors.topMargin: Theme.space6
                spacing: Theme.space6

                Item {
                    id: photoFrame

                    width: Theme.personPhotoSize
                    height: Theme.personPhotoSize

                    Rectangle {
                        anchors.fill: parent
                        radius: width / 2
                        color: Theme.surface

                        Rectangle {
                            id: photoMask

                            anchors.fill: parent
                            radius: width / 2
                            color: Theme.textPrimary
                            visible: false
                            layer.enabled: true
                        }

                        Image {
                            id: photoImage

                            anchors.fill: parent
                            source: root.photoSource
                            fillMode: Image.PreserveAspectCrop
                            asynchronous: true
                            cache: false
                            visible: photoImage.status === Image.Ready
                            layer.enabled: visible
                            layer.effect: MultiEffect {
                                maskEnabled: true
                                maskSource: photoMask
                            }
                        }

                        Text {
                            anchors.centerIn: parent
                            visible: !root.photoSource
                                || photoImage.status !== Image.Ready
                            text: {
                                const parts = (root.person && root.person.name
                                    ? root.person.name : "").split(" ")
                                let value = ""
                                for (let i = 0; i < parts.length && value.length < 2; ++i) {
                                    if (parts[i].length > 0) {
                                        value += parts[i].charAt(0)
                                    }
                                }
                                return value.toUpperCase()
                            }
                            color: Theme.textSecondary
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.displaySize
                            font.weight: Theme.weightSemiBold
                        }

                        Rectangle {
                            anchors.fill: parent
                            radius: width / 2
                            color: Theme.transparent
                            border.width: root.focusSection === 0 ? Theme.focusRingWidth : 0
                            border.color: Theme.focus
                        }
                    }
                }

                Column {
                    width: Math.min(parent.width - Theme.personPhotoSize - Theme.space6,
                                    Theme.personHeaderMaxWidth - Theme.personPhotoSize)
                    anchors.verticalCenter: photoFrame.verticalCenter
                    spacing: Theme.space3

                    Text {
                        width: parent.width
                        text: root.person && root.person.name ? root.person.name : ""
                        color: Theme.textPrimary
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.displaySize
                        font.weight: Theme.weightBold
                        font.letterSpacing: Theme.heroTitleLetterSpacing
                        wrapMode: Text.WordWrap
                        maximumLineCount: 2
                        elide: Text.ElideRight
                    }

                    Flow {
                        width: parent.width
                        spacing: Theme.space6

                        Repeater {
                            model: root.details

                            Column {
                                spacing: Theme.space1

                                Text {
                                    text: modelData.label
                                    color: Theme.textTertiary
                                    font.family: Theme.fontFamily
                                    font.pixelSize: Theme.captionSize
                                    font.weight: Theme.weightMedium
                                }

                                Text {
                                    text: modelData.value
                                    color: Theme.textPrimary
                                    font.family: Theme.fontFamily
                                    font.pixelSize: Theme.labelSize
                                    font.weight: Theme.weightMedium
                                }
                            }
                        }
                    }

                    Text {
                        width: parent.width
                        text: root.person && root.person.overview
                            ? root.person.overview : ""
                        visible: text !== ""
                        color: Theme.textSecondary
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.bodySize
                        wrapMode: Text.WordWrap
                        maximumLineCount: Theme.personBioMaxLines
                        elide: Text.ElideRight
                        lineHeight: Theme.bodyLineHeight
                    }
                }
            }

            RoundBackButton {
                objectName: "personBackButton"

                anchors.left: parent.left
                anchors.top: parent.top
                anchors.margins: Theme.space5
                focused: root.focusSection === 0
                onClicked: root.backRequested()
            }
        }

        Item {
            width: parent.width
            height: Theme.personSectionSpacing
        }

        Text {
            x: Theme.space7
            text: qsTr("Titles")
            color: Theme.textPrimary
            font.family: Theme.fontFamily
            font.pixelSize: Theme.subheadingSize
            font.weight: Theme.weightSemiBold
            font.letterSpacing: Theme.headingLetterSpacing
        }

        Item {
            width: parent.width
            height: Theme.space4
        }

        MediaGrid {
            id: titleGrid

            width: parent.width - Theme.space7 * 2
            height: layout.height - layout.spacing - header.height
                - Theme.personSectionSpacing - Theme.space4
                - Theme.subheadingSize - Theme.space5
            anchors.horizontalCenter: parent.horizontalCenter

            sourceModel: root.controller.titles
            suspended: root.suspended
            focusedIndex: root.focusIndex
            hasFocus: root.activeFocus && root.focusSection === 1
            loading: root.controller.loading
            errorMessage: root.controller.errorMessage
            emptyMessage: !root.controller.loading ? qsTr("No titles in this library") : ""
            emptyHint: qsTr("This person has no titles in the current library.")

            onItemClicked: (index) => root.activateTitle(index)
        }
    }

    Column {
        anchors.centerIn: parent
        width: Math.min(root.width - Theme.space7 * 2, Theme.formMaxWidth)
        spacing: Theme.space3
        visible: !root.hasPerson && root.controller.errorMessage !== ""

        Text {
            width: parent.width
            text: root.controller.errorMessage
            color: Theme.danger
            font.family: Theme.fontFamily
            font.pixelSize: Theme.headingSize
            font.weight: Theme.weightSemiBold
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.WordWrap
        }
    }

    component RoundBackButton: Item {
        id: control

        property bool focused: false
        signal clicked()

        width: Theme.detailRoundButtonSize
        height: Theme.detailRoundButtonSize

        Rectangle {
            anchors.fill: parent
            radius: width / 2
            color: mouse.containsMouse ? Theme.surfaceHover : Theme.surface
            border.width: control.focused ? Theme.focusRingWidth : Theme.hairlineWidth
            border.color: control.focused ? Theme.focus : Theme.line

            Icon {
                anchors.centerIn: parent
                name: "arrow-left"
                size: Theme.iconSize
                color: Theme.textPrimary
            }
        }

        MouseArea {
            id: mouse

            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: {
                root.forceActiveFocus()
                control.clicked()
            }
        }
    }
}
