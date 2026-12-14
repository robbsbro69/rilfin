import QtQuick
import Rilfin

Item {
    id: root

    readonly property bool canSubmit: !app.auth.busy
        && serverField.text.trim() !== ""
        && usernameField.text.trim() !== ""
        && passwordField.text !== ""

    function submit() {
        if (!canSubmit) {
            return
        }
        app.auth.login(serverField.text, usernameField.text, passwordField.text)
    }

    Rectangle {
        anchors.fill: parent
        gradient: Gradient {
            GradientStop { position: 0.0; color: Theme.backgroundElevated }
            GradientStop { position: 1.0; color: Theme.background }
        }
    }

    Column {
        id: form

        anchors.centerIn: parent
        width: Math.min(root.width - Theme.space7 * 2, Theme.formMaxWidth)
        spacing: Theme.space5

        Image {
            width: Theme.brandLogoWidth
            height: Theme.brandLogoHeight
            source: "image://icon/rilfin-logo/"
                + Theme.accent.toString().substring(1) + "/"
                + Theme.textPrimary.toString().substring(1)
            fillMode: Image.PreserveAspectFit
            horizontalAlignment: Image.AlignLeft
            asynchronous: true
        }

        Text {
            width: parent.width
            text: qsTr("Sign in to your Jellyfin server")
            color: Theme.textSecondary
            font.family: Theme.fontFamily
            font.pixelSize: Theme.subheadingSize
            wrapMode: Text.WordWrap
        }

        Column {
            width: parent.width
            spacing: Theme.space2

            FieldLabel { text: qsTr("Server") }

            RilfinTextField {
                id: serverField
                objectName: "serverField"
                accessibleName: qsTr("Server")
                width: parent.width
                placeholderText: qsTr("http://localhost:8096")
                inputMethodHints: Qt.ImhUrlCharactersOnly | Qt.ImhNoAutoUppercase
                onAccepted: usernameField.forceActiveFocus()
            }
        }

        Column {
            width: parent.width
            spacing: Theme.space2

            FieldLabel { text: qsTr("Username") }

            RilfinTextField {
                id: usernameField
                objectName: "usernameField"
                accessibleName: qsTr("Username")
                width: parent.width
                inputMethodHints: Qt.ImhNoAutoUppercase | Qt.ImhNoPredictiveText
                onAccepted: passwordField.forceActiveFocus()
            }
        }

        Column {
            width: parent.width
            spacing: Theme.space2

            FieldLabel { text: qsTr("Password") }

            RilfinTextField {
                id: passwordField
                objectName: "passwordField"
                accessibleName: qsTr("Password")
                width: parent.width
                echoMode: TextInput.Password
                inputMethodHints: Qt.ImhHiddenText | Qt.ImhNoAutoUppercase | Qt.ImhNoPredictiveText
                onAccepted: root.submit()
            }
        }

        Text {
            width: parent.width
            visible: app.auth.errorMessage !== ""
            text: app.auth.errorMessage
            color: Theme.danger
            font.family: Theme.fontFamily
            font.pixelSize: Theme.labelSize
            wrapMode: Text.WordWrap
            Accessible.name: text
        }

        RilfinButton {
            id: connectButton
            objectName: "connectButton"
            width: parent.width
            text: app.auth.busy ? qsTr("Connecting…") : qsTr("Connect")
            enabled: root.canSubmit
            onClicked: root.submit()
        }
    }

    Connections {
        target: app.auth

        function onAuthenticatedChanged() {
            if (app.auth.authenticated) {
                passwordField.text = ""
            } else {
                passwordField.text = ""
                usernameField.text = ""
                usernameField.forceActiveFocus()
            }
        }
    }

    Component.onCompleted: {
        serverField.text = app.auth.serverUrl
        usernameField.forceActiveFocus()
    }
}
