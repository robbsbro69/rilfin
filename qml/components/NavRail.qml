import QtQuick
import Rilfin

Item {
    id: root

    property var libraries: []
    property string currentSection: "home"
    property bool expanded: false

    property var topItems: []
    property var libraryItems: []
    property var allItems: []
    property int focusIndex: 0

    signal sectionActivated(string section)

    implicitWidth: expanded ? Theme.navRailExpandedWidth : Theme.navRailCollapsedWidth
    width: implicitWidth
    clip: true

    Behavior on width {
        NumberAnimation {
            duration: Theme.motionNormal
            easing.type: Theme.easeOut
        }
    }

    function iconFor(collectionType, iconKind, name) {
        if (iconKind !== undefined && iconKind !== ""
            && iconKind !== "layers" && iconKind !== "squares-four") {
            return iconKind
        }
        if (name && name.toLowerCase().indexOf("anime") >= 0) {
            return "sparkle"
        }
        switch (collectionType) {
        case "movies":
        case "homevideos":
        case "musicvideos":
            return "film-slate"
        case "tvshows":
        case "livetv":
            return "television-simple"
        case "boxsets":
            return "stack"
        case "playlists":
            return "queue"
        case "music":
            return "music"
        case "books":
            return "book"
        case "photos":
            return "image"
        default:
            if (name && (name.toLowerCase().indexOf("series") >= 0
                         || name.toLowerCase().indexOf("shows") >= 0)) {
                return "television-simple"
            }
            return iconKind !== undefined && iconKind !== "" ? iconKind : "squares-four"
        }
    }

    function rebuildItems() {
        const top = [
            { id: "home", label: qsTr("Home"), icon: "home" },
            { id: "search", label: qsTr("Search"), icon: "search" },
            { id: "favorites", label: qsTr("Favorites"), icon: "heart" },
            { id: "playlists", label: qsTr("Playlists"), icon: "playlist" }
        ]
        const libs = []
        for (let i = 0; i < root.libraries.length; ++i) {
            const library = root.libraries[i]
            libs.push({
                id: library.id,
                label: library.name,
                icon: root.iconFor(library.collectionType, library.iconKind,
                                   library.name)
            })
        }
        root.topItems = top
        root.libraryItems = libs
        root.allItems = top.concat(libs).concat([
            { id: "settings", label: qsTr("Settings"), icon: "settings" }
        ])
        if (root.focusIndex >= root.allItems.length) {
            root.focusIndex = Math.max(0, root.allItems.length - 1)
        }
        root.syncFocusToSection()
    }

    function syncFocusToSection() {
        for (let i = 0; i < root.allItems.length; ++i) {
            if (root.allItems[i].id === root.currentSection) {
                root.focusIndex = i
                return
            }
        }
    }

    function moveFocus(delta) {
        if (root.allItems.length === 0) {
            return
        }
        root.focusIndex = Math.max(0, Math.min(root.allItems.length - 1,
                                               root.focusIndex + delta))
    }

    function activateCurrent() {
        if (root.focusIndex < 0 || root.focusIndex >= root.allItems.length) {
            return
        }
        root.sectionActivated(root.allItems[root.focusIndex].id)
    }

    function focusCurrent() {
        railScope.forceActiveFocus()
        root.syncFocusToSection()
    }

    onLibrariesChanged: rebuildItems()
    onCurrentSectionChanged: syncFocusToSection()
    Component.onCompleted: rebuildItems()

    Rectangle {
        anchors.fill: parent
        color: Theme.navRailBackground

        Rectangle {
            anchors.top: parent.top
            anchors.bottom: parent.bottom
            anchors.right: parent.right
            width: Theme.hairlineWidth
            color: Theme.line
        }
    }

    FocusScope {
        id: railScope

        anchors.fill: parent
        focus: false

        Keys.onUpPressed: root.moveFocus(-1)
        Keys.onDownPressed: root.moveFocus(1)
        Keys.onRightPressed: root.activateCurrent()
        Keys.onReturnPressed: root.activateCurrent()
        Keys.onEnterPressed: root.activateCurrent()

        Item {
            id: header

            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.topMargin: Theme.space5
            height: Theme.space7

            Row {
                anchors.left: parent.left
                anchors.leftMargin: Theme.railPadding
                anchors.verticalCenter: parent.verticalCenter
                spacing: Theme.space2
                visible: root.expanded

                Image {
                    anchors.verticalCenter: parent.verticalCenter
                    width: Theme.brandMarkSize
                    height: Theme.brandMarkSize
                    source: "image://icon/rilfin-mark/" + Theme.accent.toString().substring(1)
                    sourceSize.width: Theme.brandMarkSize
                    sourceSize.height: Theme.brandMarkSize
                    fillMode: Image.PreserveAspectFit
                    asynchronous: true
                }

                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    text: qsTr("Rilfin")
                    color: Theme.textPrimary
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.titleSize
                    font.weight: Theme.weightSemiBold
                    font.letterSpacing: -0.5
                }
            }

            Image {
                anchors.centerIn: parent
                width: Theme.brandMarkSize
                height: Theme.brandMarkSize
                source: "image://icon/rilfin-mark/" + Theme.accent.toString().substring(1)
                sourceSize.width: Theme.brandMarkSize
                sourceSize.height: Theme.brandMarkSize
                fillMode: Image.PreserveAspectFit
                visible: !root.expanded
                asynchronous: true
            }
        }

        Column {
            id: navColumn

            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: header.bottom
            anchors.topMargin: Theme.space5
            spacing: Theme.railItemSpacing

            Repeater {
                model: root.topItems

                RailItem {
                    width: navColumn.width
                    itemId: modelData.id
                    label: modelData.label
                    iconName: modelData.icon
                    itemIndex: index
                }
            }

            Item {
                width: navColumn.width
                height: root.libraryItems.length > 0 && root.expanded
                    ? Theme.space6 : Theme.space2

                Text {
                    anchors.left: parent.left
                    anchors.leftMargin: Theme.railPadding + Theme.space1
                    anchors.bottom: parent.bottom
                    text: qsTr("LIBRARIES")
                    visible: root.expanded && root.libraryItems.length > 0
                    color: Theme.textTertiary
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.captionSize
                    font.weight: Theme.weightSemiBold
                    font.letterSpacing: 1.2
                }
            }

            Repeater {
                model: root.libraryItems

                RailItem {
                    width: navColumn.width
                    itemId: modelData.id
                    label: modelData.label
                    iconName: modelData.icon
                    itemIndex: root.topItems.length + index
                }
            }
        }

        Rectangle {
            id: separator

            anchors.left: parent.left
            anchors.right: parent.right
            anchors.leftMargin: Theme.railPadding
            anchors.rightMargin: Theme.railPadding
            anchors.bottom: settingsItem.top
            anchors.bottomMargin: Theme.space3
            height: Theme.hairlineWidth
            color: Theme.line
        }

        RailItem {
            id: settingsItem

            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            anchors.bottomMargin: Theme.space4
            itemId: "settings"
            label: qsTr("Settings")
            iconName: "settings"
            itemIndex: root.allItems.length - 1
        }
    }

    component RailItem: Item {
        id: control

        property string itemId: ""
        property string label: ""
        property string iconName: "layers"
        property int itemIndex: 0

        objectName: "rail-" + itemId

        readonly property bool active: root.currentSection === control.itemId
        readonly property bool focusedItem: railScope.activeFocus
            && root.focusIndex === control.itemIndex

        height: Theme.railItemHeight

        Rectangle {
            id: background

            anchors.fill: parent
            anchors.leftMargin: Theme.space2
            anchors.rightMargin: Theme.space2
            radius: Theme.radiusMedium
            color: control.active
                ? Theme.accentSurface
                : mouse.containsMouse
                    ? Theme.surfaceHover
                    : Theme.transparent
        }

        Icon {
            x: root.expanded ? Theme.railPadding : (control.width - width) / 2
            anchors.verticalCenter: parent.verticalCenter
            name: control.iconName
            filled: control.active
            size: Theme.iconSize
            color: control.active
                ? Theme.accent
                : control.focusedItem
                    ? Theme.textPrimary : Theme.textSecondary
        }

        Text {
            x: Theme.railPadding + Theme.iconSize + Theme.space3
            anchors.verticalCenter: parent.verticalCenter
            width: control.width - x - Theme.space3
            visible: root.expanded
            text: control.label
            color: control.active
                ? Theme.accent
                : control.focusedItem
                    ? Theme.textPrimary : Theme.textSecondary
            font.family: Theme.fontFamily
            font.pixelSize: Theme.bodySize
            font.weight: control.active ? Theme.weightMedium : Theme.weightRegular
            elide: Text.ElideRight
            maximumLineCount: 1
        }

        Rectangle {
            anchors.fill: background
            radius: background.radius
            color: Theme.transparent
            border.width: control.focusedItem ? Theme.focusRingWidth : 0
            border.color: Theme.focusRing
        }

        MouseArea {
            id: mouse

            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: {
                root.focusIndex = control.itemIndex
                railScope.forceActiveFocus()
                root.sectionActivated(control.itemId)
            }
        }
    }
}
