import QtQuick
import Rilfin

Item {
    id: root

    property string title: ""
    property string message: ""
    property string icon: "grid"

    Rectangle {
        anchors.fill: parent
        gradient: Gradient {
            GradientStop { position: 0.0; color: Theme.backgroundElevated }
            GradientStop { position: 1.0; color: Theme.background }
        }
    }

    Column {
        anchors.centerIn: parent
        width: Math.min(root.width - Theme.space7 * 2, Theme.formMaxWidth)
        spacing: Theme.space4

        Icon {
            anchors.horizontalCenter: parent.horizontalCenter
            name: root.icon
            size: Theme.iconSizeLarge
            color: Theme.textTertiary
        }

        Text {
            width: parent.width
            text: root.title
            color: Theme.textPrimary
            font.family: Theme.fontFamily
            font.pixelSize: Theme.titleSize
            font.weight: Theme.weightSemiBold
            horizontalAlignment: Text.AlignHCenter
        }

        Text {
            width: parent.width
            text: root.message
            color: Theme.textSecondary
            font.family: Theme.fontFamily
            font.pixelSize: Theme.bodySize
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.WordWrap
        }
    }
}
