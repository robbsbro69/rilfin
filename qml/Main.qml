import QtQuick
import QtQuick.Window
import Rilfin

Window {
    id: root

    property int windowWidth: Theme.windowDefaultWidth
    property int windowHeight: Theme.windowDefaultHeight
    width: windowWidth
    height: windowHeight
    minimumWidth: miniPlayer ? Theme.miniPlayerMinWidth : Theme.windowMinimumWidth
    minimumHeight: miniPlayer ? Theme.miniPlayerMinHeight : Theme.windowMinimumHeight
    visible: true
    color: Theme.background
    title: qsTr("Rilfin")

    Binding {
        target: Theme
        property: "palette"
        value: app.settings.palette
    }

    Binding {
        target: Theme
        property: "interfaceScalePercent"
        value: app.settings.interfaceScale
    }

    Binding {
        target: Theme
        property: "posterSizeMode"
        value: app.settings.posterSize
    }

    Binding {
        target: Theme
        property: "cornerStyleMode"
        value: app.settings.cornerStyle
    }

    Binding {
        target: Theme
        property: "showTitlesUnderPosters"
        value: app.settings.showTitlesUnderPosters
    }

    Binding {
        target: Theme
        property: "homeHeroAutoRotate"
        value: app.settings.homeHeroAutoRotate
    }

    Binding {
        target: Theme
        property: "backdropDimmingMode"
        value: app.settings.backdropDimming
    }

    Binding {
        target: Theme
        property: "reduceMotion"
        value: app.settings.reduceMotion
    }

    Binding {
        target: Theme
        property: "wheelScrollSpeedMultiplier"
        value: app.settings.scrollSpeedMultiplier
    }

    property string activeSection: "home"
    property bool miniPlayer: false
    property int restoreWindowX: 0
    property int restoreWindowY: 0
    property int restoreWindowWidth: Theme.windowDefaultWidth
    property int restoreWindowHeight: Theme.windowDefaultHeight
    property bool detailVisible: false
    property string detailItemId: ""
    property string detailReturnSection: "home"
    property bool personVisible: false
    property string personId: ""
    property bool playlistVisible: false
    property string playlistId: ""
    property string playlistName: ""

    property string pendingLibraryId: ""
    property string pendingLibraryName: ""
    property string pendingLibraryCollectionType: ""
    property double lastAutoRefreshMs: 0

    function refreshIfStale(force) {
        if (!app.auth.authenticated || app.player.active) {
            return
        }
        const now = Date.now()
        if (!force && now - lastAutoRefreshMs < 30000) {
            return
        }
        lastAutoRefreshMs = now
        if (root.detailVisible) {
            if (now - app.detail.loadedAtMs > 30000) {
                app.detail.refresh()
            }
        } else if (root.playlistVisible) {
            if (now - app.playlists.loadedAtMs > 30000) {
                app.playlists.reloadEntries()
            }
        } else if (root.playlistsVisible) {
            if (now - app.playlists.loadedAtMs > 30000) {
                app.playlists.refresh()
            }
        } else if (root.isLibrarySection(root.activeSection)) {
            if (now - app.library.loadedAtMs > 30000) {
                app.library.refreshQuietly()
            }
        } else if (root.homeVisible || root.favoritesVisible) {
            if (now - app.home.loadedAtMs > 30000) {
                app.home.refreshQuietly()
            }
        }
    }

    function toggleMiniPlayer() {
        if (root.visibility === Window.FullScreen) {
            root.visibility = Window.Windowed
            return
        }
        if (root.miniPlayer) {
            root.exitMiniPlayer()
        } else {
            root.enterMiniPlayer()
        }
    }

    function enterMiniPlayer() {
        root.restoreWindowX = root.x
        root.restoreWindowY = root.y
        root.restoreWindowWidth = root.width
        root.restoreWindowHeight = root.height
        root.miniPlayer = true
        root.windowWidth = Theme.miniPlayerWidth
        root.windowHeight = Theme.miniPlayerHeight
    }

    function exitMiniPlayer() {
        root.miniPlayer = false
        root.windowWidth = root.restoreWindowWidth
        root.windowHeight = root.restoreWindowHeight
        root.x = root.restoreWindowX
        root.y = root.restoreWindowY
    }

    readonly property bool homeVisible: activeSection === "home"
    readonly property bool favoritesVisible: activeSection === "favorites"
    readonly property bool playlistsVisible: activeSection === "playlists"

    function isLibrarySection(section) {
        const libraries = app.home.libraries
        for (let i = 0; i < libraries.length; ++i) {
            if (libraries[i].id === section) {
                return true
            }
        }
        return false
    }

    function isHomeSection(section) {
        return section === "home" || isLibrarySection(section)
    }

    function libraryById(section) {
        const libraries = app.home.libraries
        for (let i = 0; i < libraries.length; ++i) {
            if (libraries[i].id === section) {
                return libraries[i]
            }
        }
        return null
    }

    function openLibrary(item, focus) {
        if (!item) {
            return
        }
        item.load(root.pendingLibraryId, root.pendingLibraryName,
                  root.pendingLibraryCollectionType)
        if (focus) {
            item.focusContent()
        }
    }

    function activateSection(section) {
        if (root.personVisible) {
            root.personVisible = false
            app.person.clear()
        }
        if (root.detailVisible) {
            root.detailVisible = false
            app.detail.clear()
        }
        if (root.playlistVisible) {
            root.playlistVisible = false
        }
        root.activeSection = section
        if (section === "playlists") {
            Qt.callLater(function() {
                if (playlistsLoader.item) {
                    playlistsLoader.item.focusContent()
                }
            })
            return
        }
        if (section === "search") {
            Qt.callLater(function() {
                if (searchLoader.item) {
                    searchLoader.item.focusSearch()
                }
            })
            return
        }
        if (section === "settings") {
            Qt.callLater(function() {
                if (settingsLoader.item) {
                    settingsLoader.item.focusFirst()
                }
            })
            return
        }
        if (section === "favorites") {
            Qt.callLater(function() {
                if (favoritesLoader.item) {
                    favoritesLoader.item.focusContent()
                }
            })
            return
        }
        if (section === "home") {
            homeScreen.rebuildRows()
            homeScreen.updateActiveRows()
            Qt.callLater(homeScreen.focusContent)
        } else {
            const library = libraryById(section)
            if (library) {
                root.pendingLibraryId = library.id
                root.pendingLibraryName = library.name
                root.pendingLibraryCollectionType = library.collectionType
                Qt.callLater(function() {
                    root.openLibrary(libraryLoader.item, true)
                })
            }
        }
    }

    function openPlaylist(playlistId, playlistName) {
        if (!playlistId) {
            return
        }
        root.playlistId = playlistId
        root.playlistName = playlistName
        app.playlists.loadPlaylist(playlistId, playlistName)
        root.playlistVisible = true
        Qt.callLater(function() {
            if (playlistLoader.item) {
                playlistLoader.item.forceActiveFocus()
            }
        })
    }

    function closePlaylist() {
        if (!root.playlistVisible) {
            return
        }
        root.playlistVisible = false
        root.playlistId = ""
        root.playlistName = ""
        Qt.callLater(function() {
            if (playlistsLoader.item) {
                playlistsLoader.item.restoreFocus()
            }
        })
    }

    function openDetail(itemId) {
        if (!itemId) {
            return
        }
        if (root.personVisible) {
            root.personVisible = false
            app.person.clear()
        }
        root.detailReturnSection = root.activeSection
        root.detailItemId = itemId
        app.detail.load(itemId)
        if (detailLoader.item) {
            detailLoader.item.resetView()
        }
        root.detailVisible = true
    }

    function openPerson(personId) {
        if (!personId) {
            return
        }
        root.personId = personId
        app.person.load(personId)
        root.personVisible = true
    }

    function closePerson() {
        if (!root.personVisible) {
            return
        }
        root.personVisible = false
        app.person.clear()
        if (root.detailVisible) {
            Qt.callLater(function() {
                if (detailLoader.item) {
                    detailLoader.item.restoreCastFocus()
                }
            })
        }
    }

    function closeDetail() {
        if (root.personVisible) {
            root.personVisible = false
            app.person.clear()
        }
        if (!root.detailVisible) {
            return
        }
        root.detailVisible = false
        app.detail.clear()
        if (root.playlistVisible) {
            Qt.callLater(function() {
                if (playlistLoader.item) {
                    playlistLoader.item.restoreFocus()
                }
            })
        } else if (root.activeSection === "playlists") {
            Qt.callLater(function() {
                if (playlistsLoader.item) {
                    playlistsLoader.item.restoreFocus()
                }
            })
        } else if (root.activeSection === "search") {
            Qt.callLater(function() {
                if (searchLoader.item) {
                    searchLoader.item.restoreFocus()
                }
            })
        } else if (root.activeSection === "settings") {
            Qt.callLater(function() {
                if (settingsLoader.item) {
                    settingsLoader.item.focusFirst()
                }
            })
        } else if (root.isLibrarySection(root.activeSection)) {
            Qt.callLater(function() {
                if (libraryLoader.item) {
                    libraryLoader.item.restoreFocus()
                }
            })
        } else if (root.activeSection === "favorites") {
            Qt.callLater(function() {
                if (favoritesLoader.item) {
                    favoritesLoader.item.restoreFocus()
                }
            })
        } else {
            homeScreen.rebuildRows()
            homeScreen.updateActiveRows()
            Qt.callLater(function() {
                homeScreen.updateActiveRows()
                homeScreen.focusContent()
            })
        }
    }

    function startPlayback(itemId, startTicks) {
        app.player.play(itemId, startTicks)
    }

    function ensureCurrentFocus() {
        if (!app.auth.authenticated || app.player.active || activeFocusItem !== null) {
            return
        }
        Qt.callLater(function() {
            if (!app.auth.authenticated || app.player.active || activeFocusItem !== null) {
                return
            }
            if (detailVisible) {
                if (detailLoader.item) {
                    detailLoader.item.forceActiveFocus()
                }
            } else if (personVisible) {
                if (personLoader.item) {
                    personLoader.item.forceActiveFocus()
                }
            } else if (homeVisible) {
                homeScreen.focusContent()
            } else if (favoritesVisible) {
                if (favoritesLoader.item) {
                    favoritesLoader.item.restoreFocus()
                }
            } else if (playlistVisible) {
                if (playlistLoader.item) {
                    playlistLoader.item.restoreFocus()
                }
            } else if (playlistsVisible) {
                if (playlistsLoader.item) {
                    playlistsLoader.item.restoreFocus()
                }
            } else if (activeSection === "search") {
                if (searchLoader.item) {
                    searchLoader.item.restoreFocus()
                }
            } else if (activeSection === "settings") {
                if (settingsLoader.item) {
                    settingsLoader.item.focusFirst()
                }
            } else if (isLibrarySection(activeSection)) {
                if (libraryLoader.item) {
                    libraryLoader.item.restoreFocus()
                }
            }
        })
    }

    onActiveChanged: {
        if (active) {
            ensureCurrentFocus()
            refreshIfStale(false)
        }
    }

    onActiveFocusItemChanged: ensureCurrentFocus()

    Loader {
        id: loginLoader

        anchors.fill: parent
        active: !app.auth.authenticated
        sourceComponent: LoginScreen {
            anchors.fill: parent
        }
    }

    Item {
        id: shell

        anchors.fill: parent
        visible: app.auth.authenticated && !app.player.active
        enabled: visible

        NavRail {
            id: navRail

            anchors.left: parent.left
            anchors.top: parent.top
            anchors.bottom: parent.bottom
            expanded: shell.width >= Theme.navRailExpandAt
            libraries: app.home.libraries
            currentSection: root.activeSection
            onSectionActivated: (section) => root.activateSection(section)
        }

        Item {
            id: contentArea

            anchors.left: navRail.right
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.bottom: parent.bottom
            clip: true

            HomeScreen {
                id: homeScreen

                anchors.fill: parent
                visible: root.homeVisible && !root.detailVisible
                enabled: visible
                suspended: app.player.active
                onRequestRailFocus: navRail.focusCurrent()
                onItemActivated: (itemId) => root.openDetail(itemId)
            }

            Loader {
                id: libraryLoader

                anchors.fill: parent
                active: root.isLibrarySection(root.activeSection) && !root.detailVisible
                onLoaded: {
                    if (item) {
                        root.openLibrary(item, true)
                    }
                }
                sourceComponent: LibraryScreen {
                    suspended: app.player.active
                    onRequestRailFocus: navRail.focusCurrent()
                    onItemActivated: (itemId) => root.openDetail(itemId)
                }
            }

            Loader {
                id: searchLoader

                anchors.fill: parent
                active: root.activeSection === "search" && !root.detailVisible
                onLoaded: {
                    if (item) {
                        item.focusSearch()
                    }
                }
                sourceComponent: SearchScreen {
                    suspended: app.player.active
                    onRequestRailFocus: navRail.focusCurrent()
                    onItemActivated: (itemId) => root.openDetail(itemId)
                }
            }

            Loader {
                id: favoritesLoader

                anchors.fill: parent
                active: root.favoritesVisible && !root.detailVisible
                onLoaded: {
                    if (item) {
                        item.focusContent()
                    }
                }
                sourceComponent: FavoritesScreen {
                    suspended: app.player.active
                    onRequestRailFocus: navRail.focusCurrent()
                    onItemActivated: (itemId) => root.openDetail(itemId)
                }
            }

            Loader {
                id: playlistsLoader

                anchors.fill: parent
                active: root.playlistsVisible && !root.detailVisible && !root.playlistVisible
                onLoaded: {
                    if (item) {
                        item.focusContent()
                    }
                }
                sourceComponent: PlaylistsScreen {
                    suspended: app.player.active
                    onRequestRailFocus: navRail.focusCurrent()
                    onPlaylistActivated: (playlistId, playlistName) =>
                        root.openPlaylist(playlistId, playlistName)
                }
            }

            Loader {
                id: playlistLoader

                anchors.fill: parent
                active: app.auth.authenticated && root.playlistVisible && !root.detailVisible
                onLoaded: {
                    if (item) {
                        item.forceActiveFocus()
                    }
                }
                sourceComponent: PlaylistScreen {
                    controller: app.playlists
                    suspended: app.player.active
                    onBackRequested: root.closePlaylist()
                    onItemActivated: (itemId) => root.openDetail(itemId)
                }
            }

            Loader {
                id: settingsLoader

                anchors.fill: parent
                active: root.activeSection === "settings" && !root.detailVisible
                onLoaded: {
                    if (item) {
                        item.focusFirst()
                    }
                }
                sourceComponent: SettingsScreen {
                    onRequestRailFocus: navRail.focusCurrent()
                }
            }

            Loader {
                id: detailLoader

                anchors.fill: parent
                active: app.auth.authenticated && root.detailVisible
                onLoaded: {
                    if (item) {
                        item.forceActiveFocus()
                    }
                }
                sourceComponent: DetailScreen {
                    suspended: app.player.active
                    onBackRequested: root.closeDetail()
                    onPlayRequested: (itemId, startTicks) => root.startPlayback(itemId, startTicks)
                    onItemActivated: (itemId) => root.openDetail(itemId)
                    onPersonActivated: (personId) => root.openPerson(personId)
                    onTrailerRequested: (url, title) => app.player.playExternal(url, title,
                                                                              qsTr("Trailer"))
                }
            }

            Loader {
                id: personLoader

                anchors.fill: parent
                active: app.auth.authenticated && root.personVisible
                onLoaded: {
                    if (item) {
                        item.forceActiveFocus()
                    }
                }
                sourceComponent: PersonScreen {
                    suspended: app.player.active
                    onBackRequested: root.closePerson()
                    onItemActivated: (itemId) => root.openDetail(itemId)
                }
            }
        }
    }

    Loader {
        id: playerLoader

        anchors.fill: parent
        active: app.player.active
        onLoaded: item.forceActiveFocus()

        sourceComponent: PlayerOverlay {
            anchors.fill: parent
        }
    }

    Connections {
        target: app.auth

        function onAuthenticatedChanged() {
            if (app.auth.authenticated) {
                root.playlistVisible = false
                root.activeSection = "home"
                Qt.callLater(homeScreen.focusContent)
            } else {
                root.playlistVisible = false
                root.playlistId = ""
                root.playlistName = ""
            }
        }
    }

    Connections {
        target: app.player

        function onActiveChanged() {
            if (app.player.active) {
                return
            }
            if (root.miniPlayer) {
                root.exitMiniPlayer()
            }
            app.home.refresh()
            if (root.detailVisible) {
                app.detail.refresh()
            }
            Qt.callLater(function() {
                if (root.detailVisible) {
                    if (detailLoader.item) {
                        detailLoader.item.forceActiveFocus()
                    }
                } else if (root.activeSection === "search") {
                    if (searchLoader.item) {
                        searchLoader.item.restoreFocus()
                    }
                } else if (root.activeSection === "settings") {
                    if (settingsLoader.item) {
                        settingsLoader.item.focusFirst()
                    }
                } else if (root.playlistVisible) {
                    if (playlistLoader.item) {
                        playlistLoader.item.restoreFocus()
                    }
                } else if (root.playlistsVisible) {
                    if (playlistsLoader.item) {
                        playlistsLoader.item.restoreFocus()
                    }
                } else if (root.isLibrarySection(root.activeSection)) {
                    if (libraryLoader.item) {
                        libraryLoader.item.restoreFocus()
                    }
                } else {
                    homeScreen.focusContent()
                }
            })
        }
    }

    Connections {
        target: app.home

        function onLibrariesChanged() {
            if (!root.isHomeSection(root.activeSection)
                && root.activeSection !== "search"
                && root.activeSection !== "settings"
                && root.activeSection !== "favorites") {
                root.activeSection = "home"
            }
        }
    }

    Component.onCompleted: {
        if (app.auth.authenticated) {
            Qt.callLater(homeScreen.focusContent)
        }
    }

    Connections {
        target: app.playlists

        function onPlaylistChanged() {
            if (root.playlistVisible && app.playlists.playlistId === "") {
                root.closePlaylist()
            }
        }
    }

    Timer {
        interval: 30000
        repeat: true
        running: root.active && app.auth.authenticated && !app.player.active
        onTriggered: {
            if (!app.liveUpdates.connected) {
                root.refreshIfStale(true)
            }
        }
    }
}
