import QtQuick
import Rilfin

Item {
    id: root

    property string name: "squares-four"
    property color color: Theme.textSecondary
    property int size: Theme.iconSize
    property bool filled: false

    readonly property var iconNames: [
        "home", "house", "film", "film-slate", "film-strip", "tv", "television-simple",
        "layers", "grid", "squares-four", "list", "search", "magnifying-glass",
        "settings", "gear-six", "arrow-left", "arrow-right", "play", "pause",
        "skip-forward", "skip-back", "volume-2", "volume-x", "subtitles",
        "languages", "translate", "maximize", "minimize", "x", "check",
        "chevron-down", "chevron-left", "chevron-right", "chevron-up",
        "rotate-ccw", "rotate-cw", "arrow-clockwise", "arrow-counter-clockwise",
        "clock", "help-circle", "question", "info",
        "heart", "heart-filled", "dots-three", "sparkle", "stack", "playlist",
        "queue", "repeat", "repeat-once", "shuffle", "funnel", "thumbs-up",
        "thumbs-down", "film-reel", "speaker-high",
        "book", "book-open", "music", "music-notes", "image", "popcorn", "monitor-play",
        "globe-hemisphere-west", "star", "mask-happy", "ghost", "sword", "folder"
    ]
    readonly property string baseName: iconNames.indexOf(name) >= 0 ? name : "squares-four"
    readonly property string assetName: filled && !baseName.endsWith("-fill") && baseName !== "heart-filled"
        ? baseName + "-fill"
        : baseName

    width: size
    height: size

    Image {
        anchors.fill: parent
        source: "image://icon/" + root.assetName + "/" + root.color.toString().substring(1)
        sourceSize.width: root.size
        sourceSize.height: root.size
        fillMode: Image.PreserveAspectFit
        asynchronous: true
        smooth: true
    }
}
