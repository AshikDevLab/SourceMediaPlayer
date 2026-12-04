import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import SourceMediaPlayer

ApplicationWindow {
    id: root

    required property MpvController mpvController
    required property PlaylistModel playlistModel
    required property HistoryStore historyStore
    required property WindowController windowController
    required property ClipExporter clipExporter
    required property SettingsStore settingsStore
    required property HotkeyStore hotkeyStore
    required property StreamInspector streamInspector
    required property SubtitleSearchService subtitleSearchService
    required property LibraryStore libraryStore

    property bool hudActive: true
    property bool libraryOpen: false
    property bool playlistOpen: false
    property bool studioOpen: false
    property bool statsOpen: false
    property bool alwaysOnTop: false
    property bool miniMode: false
    property bool isFullscreen: visibility === Window.FullScreen
    property bool isMaximized: visibility === Window.Maximized

    property int savedX: 100
    property int savedY: 100
    property int savedWidth: settingsStore.windowWidth
    property int savedHeight: settingsStore.windowHeight
    property bool savedAlwaysOnTop: false

    property var currentBookmarks: []
    property var recentItems: []
    property string trackedPath: ""
    property string trackedTitle: ""
    property double trackedPos: 0.0
    property double trackedDur: 0.0

    property string toastText: ""
    property bool toastError: false
    readonly property bool modalOpen: preferencesDialog.visible
                                    || subtitleSearchDialog.visible
                                    || openUrlDialog.visible
                                    || clipExportDialog.visible
    readonly property bool textInputActive: modalOpen || (libraryOpen && libraryView.searchFocused)

    width: settingsStore.windowWidth
    height: settingsStore.windowHeight
    minimumWidth: miniMode ? 360 : 640
    minimumHeight: miniMode ? 202 : 360
    visible: true
    color: Theme.background
    flags: Qt.Window | Qt.FramelessWindowHint
    title: mpvController.hasMedia && mpvController.mediaTitle.length > 0
           ? mpvController.mediaTitle
           : "SourceMediaPlayer"

    function revealHud() {
        root.hudActive = true
        if (root.mpvController.hasMedia && !root.mpvController.paused) {
            hudHideTimer.restart()
        } else {
            hudHideTimer.stop()
        }
    }

    function showToast(message, isErr) {
        root.toastText = message
        root.toastError = !!isErr
        toastBanner.opacity = 1.0
        toastHideTimer.restart()
    }

    function setAlwaysOnTop(enabled) {
        if (root.alwaysOnTop === enabled) {
            return
        }
        if (root.windowController.setAlwaysOnTop(root, enabled)) {
            root.alwaysOnTop = enabled
            root.showToast(enabled ? "Pinned on Top" : "Unpinned", false)
        } else {
            root.alwaysOnTop = false
            root.showToast("Wayland: use Alt+Space → Always on Top", false)
        }
    }

    function toggleFullscreen() {
        if (root.miniMode) {
            root.toggleMiniMode()
        }
        if (root.isFullscreen) {
            root.showNormal()
        } else {
            root.showFullScreen()
        }
        root.revealHud()
    }

    function toggleMaximize() {
        if (root.isFullscreen || root.isMaximized) {
            root.showNormal()
        } else {
            root.showMaximized()
        }
    }

    function toggleMiniMode() {
        if (!root.miniMode) {
            if (root.isFullscreen || root.isMaximized) {
                root.showNormal()
            }
            root.savedX = root.x
            root.savedY = root.y
            root.savedWidth = root.width
            root.savedHeight = root.height
            root.savedAlwaysOnTop = root.alwaysOnTop
            root.playlistOpen = false
            root.studioOpen = false
            root.libraryOpen = false
            root.miniMode = true
            root.alwaysOnTop = root.windowController.setAlwaysOnTop(root, true)
            root.width = 480
            root.height = 270
            root.showToast("Mini-Player On", false)
        } else {
            root.miniMode = false
            if (root.windowController.setAlwaysOnTop(root, root.savedAlwaysOnTop)) {
                root.alwaysOnTop = root.savedAlwaysOnTop
            } else {
                root.alwaysOnTop = false
            }
            root.width = Math.max(640, root.savedWidth)
            root.height = Math.max(360, root.savedHeight)
            root.x = root.savedX
            root.y = root.savedY
            root.showToast("Mini-Player Off", false)
        }
        root.revealHud()
    }

    function flushTrackedProgress() {
        if (root.trackedPath.length > 0 && root.trackedDur > 0.0) {
            root.historyStore.saveProgress(
                root.trackedPath,
                root.trackedTitle,
                root.trackedPos,
                root.trackedDur)
        }
    }

    function refreshBookmarks() {
        if (root.mpvController.currentPath.length > 0) {
            root.currentBookmarks = root.historyStore.bookmarksFor(root.mpvController.currentPath)
        } else {
            root.currentBookmarks = []
        }
    }

    function refreshRecentHistory() {
        root.recentItems = root.historyStore.recentHistory(3)
    }

    Component.onCompleted: root.refreshRecentHistory()

    function addCurrentBookmark() {
        if (!root.mpvController.hasMedia || root.mpvController.currentPath.length === 0) {
            return
        }
        const ok = root.historyStore.addBookmark(
            root.mpvController.currentPath,
            root.mpvController.position)
        if (ok) {
            root.showToast("Bookmark added at " + root.mpvController.formattedPosition, false)
        }
    }

    onClosing: {
        root.flushTrackedProgress()
        if (!root.miniMode && !root.isFullscreen && !root.isMaximized) {
            root.settingsStore.saveWindowSize(root.width, root.height)
        } else {
            root.settingsStore.saveWindowSize(root.savedWidth, root.savedHeight)
        }
    }

    Connections {
        target: root.historyStore

        function onBookmarksChanged(mediaPath) {
            if (mediaPath === root.mpvController.currentPath) {
                root.refreshBookmarks()
            }
        }

        function onHistoryChanged() {
            root.refreshRecentHistory()
        }
    }

    Connections {
        target: root.mpvController

        function onPausedChanged() {
            root.revealHud()
            if (root.mpvController.paused) {
                root.flushTrackedProgress()
            }
        }

        function onHasMediaChanged() {
            root.revealHud()
            if (root.mpvController.hasMedia) {
                root.libraryOpen = false
            } else {
                root.refreshRecentHistory()
            }
        }

        function onCurrentPathChanged() {
            if (root.trackedPath.length > 0 && root.trackedPath !== root.mpvController.currentPath) {
                root.flushTrackedProgress()
            }
            root.trackedPath = root.mpvController.currentPath
            root.trackedTitle = root.mpvController.mediaTitle
            root.trackedPos = 0.0
            root.trackedDur = 0.0
            root.refreshBookmarks()
        }

        function onMediaTitleChanged() {
            if (root.mpvController.currentPath === root.trackedPath) {
                root.trackedTitle = root.mpvController.mediaTitle
            }
        }

        function onPositionChanged() {
            if (root.mpvController.hasMedia && root.mpvController.currentPath === root.trackedPath) {
                root.trackedPos = root.mpvController.position
            }
        }

        function onDurationChanged() {
            if (root.mpvController.hasMedia && root.mpvController.currentPath === root.trackedPath) {
                root.trackedDur = root.mpvController.duration
            }
        }

        function onFileLoaded() {
            root.libraryOpen = false
            root.trackedPath = root.mpvController.currentPath
            root.trackedTitle = root.mpvController.mediaTitle
            root.trackedDur = root.mpvController.duration
            root.refreshBookmarks()

            const resumeSec = root.historyStore.resumePosition(root.mpvController.currentPath)
            if (resumeSec >= 5.0 && (root.mpvController.duration <= 0.0 || resumeSec < root.mpvController.duration - 5.0)) {
                root.mpvController.seekAbsolute(resumeSec)
                root.showToast("Resumed at " + root.mpvController.formatSeconds(resumeSec), false)
            }
        }

        function onPlaybackError(message) {
            root.showToast(message, true)
        }

        function onScreenshotSaved(path) {
            const parts = path.split("/")
            const name = parts.length > 0 ? parts[parts.length - 1] : path
            root.showToast("Screenshot saved: " + name, false)
        }

        function onMediaFinished() {
            if (root.trackedPath.length > 0 && root.trackedDur > 0.0) {
                root.historyStore.saveProgress(
                    root.trackedPath,
                    root.trackedTitle,
                    root.trackedDur,
                    root.trackedDur)
            }
            root.playlistModel.next(true)
        }
    }

    Connections {
        target: root.clipExporter

        function onExportFinished(outputPath) {
            const parts = outputPath.split("/")
            const name = parts.length > 0 ? parts[parts.length - 1] : outputPath
            root.showToast("Saved clip: " + name, false)
        }

        function onExportFailed(error) {
            root.showToast(error, true)
        }
    }

    Connections {
        target: root.subtitleSearchService

        function onSubtitleDownloaded(localPath) {
            root.mpvController.addSubtitleFile(localPath)
            root.showToast("Online subtitle loaded", false)
        }

        function onSearchError(message) {
            root.showToast(message, true)
        }
    }

    Timer {
        interval: 5000
        repeat: true
        running: root.mpvController.hasMedia && !root.mpvController.paused
        onTriggered: root.flushTrackedProgress()
    }

    Timer {
        id: hudHideTimer
        interval: 2500
        onTriggered: {
            if (root.mpvController.hasMedia
                && !root.mpvController.paused
                && !root.mpvController.isAudioOnly
                && !playerHud.interacting
                && !titleBar.interacting
                && !playlistDrawer.interacting
                && !playlistDrawer.opened
                && !studioDrawer.interacting
                && !studioDrawer.opened) {
                root.hudActive = false
            }
        }
    }

    Timer {
        id: toastHideTimer
        interval: 2200
        onTriggered: toastBanner.opacity = 0.0
    }

    Timer {
        id: singleClickTimer
        interval: 210
        onTriggered: {
            if (root.mpvController.hasMedia) {
                root.mpvController.togglePlayPause()
            }
        }
    }

    FileDialog {
        id: openFileDialog
        title: "Open Media Files"
        fileMode: FileDialog.OpenFiles
        nameFilters: [
            "Media files (*.mp4 *.mkv *.avi *.webm *.mov *.ts *.m4v *.flv *.wmv *.mp3 *.flac *.wav *.ogg *.opus *.m4a *.aac)",
            "All files (*)"
        ]
        onAccepted: {
            if (selectedFiles.length === 1) {
                root.playlistModel.openFromPath(selectedFiles[0].toString())
            } else if (selectedFiles.length > 1) {
                const list = []
                for (let i = 0; i < selectedFiles.length; ++i) {
                    list.push(selectedFiles[i].toString())
                }
                root.playlistModel.openMultiple(list)
            }
        }
    }

    FileDialog {
        id: openSubtitleDialog
        title: "Load External Subtitle"
        nameFilters: [
            "Subtitle files (*.srt *.ass *.ssa *.vtt *.sub *.idx *.sup)",
            "All files (*)"
        ]
        onAccepted: root.mpvController.addSubtitleFile(selectedFile.toString())
    }

    FolderDialog {
        id: openFolderDialog
        title: "Open Media Folder"
        onAccepted: root.playlistModel.openFromPath(selectedFolder.toString())
    }

    FolderDialog {
        id: addLibraryFolderDialog
        title: "Add Folder to Cinema Library"
        onAccepted: root.libraryStore.addFolder(selectedFolder.toString())
    }

    FileDialog {
        id: openShaderDialog
        title: "Load Custom GLSL Shader"
        nameFilters: [
            "GLSL Shader files (*.glsl *.hook)",
            "All files (*)"
        ]
        onAccepted: root.mpvController.setCustomShaderPath(selectedFile.toString())
    }

    OpenUrlDialog {
        id: openUrlDialog
        streamInspector: root.streamInspector
        onUrlSubmitted: (url, formatExpr) => {
            root.mpvController.setYtdlFormat(formatExpr)
            root.playlistModel.openFromPath(url)
        }
    }

    ClipExportDialog {
        id: clipExportDialog
        mpvController: root.mpvController
        clipExporter: root.clipExporter
    }

    PreferencesDialog {
        id: preferencesDialog
        hotkeyStore: root.hotkeyStore
        settingsStore: root.settingsStore
        mpvController: root.mpvController
        onLoadCustomShaderRequested: openShaderDialog.open()
    }

    SubtitleSearchDialog {
        id: subtitleSearchDialog
        mpvController: root.mpvController
        settingsStore: root.settingsStore
        subtitleSearchService: root.subtitleSearchService
        onOpenPreferencesRequested: preferencesDialog.openOnTab(2)
    }

    // Keyboard shortcuts (bound to HotkeyStore, disabled while modal dialogs are capturing input)
    Shortcut {
        enabled: !root.modalOpen
        sequence: root.hotkeyStore.bindings.playPause || "Space"
        onActivated: {
            if (root.mpvController.hasMedia) {
                root.mpvController.togglePlayPause()
                root.showToast(root.mpvController.paused ? "Paused" : "Playing", false)
            }
        }
    }
    Shortcut {
        enabled: !root.modalOpen
        sequence: root.hotkeyStore.bindings.seekBack || "Left"
        onActivated: root.mpvController.seekRelative(-5)
    }
    Shortcut {
        enabled: !root.modalOpen
        sequence: root.hotkeyStore.bindings.seekForward || "Right"
        onActivated: root.mpvController.seekRelative(5)
    }
    Shortcut {
        enabled: !root.modalOpen
        sequence: root.hotkeyStore.bindings.seekBackLong || "Shift+Left"
        onActivated: root.mpvController.seekRelative(-30)
    }
    Shortcut {
        enabled: !root.modalOpen
        sequence: root.hotkeyStore.bindings.seekForwardLong || "Shift+Right"
        onActivated: root.mpvController.seekRelative(30)
    }
    Shortcut {
        enabled: !root.modalOpen
        sequence: root.hotkeyStore.bindings.volumeUp || "Up"
        onActivated: {
            root.mpvController.adjustVolume(5)
            root.showToast("Volume " + Math.round(root.mpvController.volume) + "%", false)
        }
    }
    Shortcut {
        enabled: !root.modalOpen
        sequence: root.hotkeyStore.bindings.volumeDown || "Down"
        onActivated: {
            root.mpvController.adjustVolume(-5)
            root.showToast("Volume " + Math.round(root.mpvController.volume) + "%", false)
        }
    }
    Shortcut {
        enabled: !root.modalOpen
        sequence: root.hotkeyStore.bindings.mute || "M"
        onActivated: {
            root.mpvController.toggleMute()
            root.showToast(root.mpvController.muted ? "Muted" : "Unmuted", false)
        }
    }
    Shortcut {
        enabled: !root.modalOpen
        sequence: root.hotkeyStore.bindings.fullscreen || "F"
        onActivated: root.toggleFullscreen()
    }
    Shortcut {
        enabled: !root.textInputActive
        sequence: "Escape"
        onActivated: {
            if (root.libraryOpen) {
                root.libraryOpen = false
            } else if (root.studioOpen) {
                root.studioOpen = false
            } else if (root.playlistOpen) {
                root.playlistOpen = false
            } else if (root.isFullscreen) {
                root.showNormal()
            }
        }
    }
    Shortcut {
        enabled: !root.textInputActive
        context: Qt.ApplicationShortcut
        sequence: root.hotkeyStore.bindings.library || "H"
        onActivated: {
            if (!root.miniMode) {
                root.libraryOpen = !root.libraryOpen
                if (root.libraryOpen) {
                    root.playlistOpen = false
                    root.studioOpen = false
                }
                root.revealHud()
            }
        }
    }
    Shortcut {
        enabled: !root.modalOpen
        sequences: (root.hotkeyStore.bindings.openFile === "O" || !root.hotkeyStore.bindings.openFile)
                   ? ["O", StandardKey.Open]
                   : [root.hotkeyStore.bindings.openFile]
        onActivated: openFileDialog.open()
    }
    Shortcut {
        enabled: !root.modalOpen
        sequence: "Ctrl+Shift+O"
        onActivated: openFolderDialog.open()
    }
    Shortcut {
        enabled: !root.modalOpen
        sequence: "Ctrl+U"
        onActivated: openUrlDialog.open()
    }
    Shortcut {
        enabled: !root.modalOpen
        sequence: root.hotkeyStore.bindings.playlist || "L"
        onActivated: {
            if (!root.miniMode) {
                root.playlistOpen = !root.playlistOpen
                if (root.playlistOpen) {
                    root.studioOpen = false
                }
                root.revealHud()
            }
        }
    }
    Shortcut {
        enabled: !root.modalOpen
        sequence: root.hotkeyStore.bindings.studio || "E"
        onActivated: {
            if (!root.miniMode) {
                root.studioOpen = !root.studioOpen
                if (root.studioOpen) {
                    root.playlistOpen = false
                }
                root.revealHud()
            }
        }
    }
    Shortcut {
        enabled: !root.modalOpen
        sequence: "PgUp"
        onActivated: root.playlistModel.previous()
    }
    Shortcut {
        enabled: !root.modalOpen
        sequence: "PgDown"
        onActivated: root.playlistModel.next(false)
    }
    Shortcut {
        enabled: !root.modalOpen
        sequence: "["
        onActivated: {
            root.mpvController.setSpeed(root.mpvController.speed - 0.1)
            root.showToast("Speed " + root.mpvController.speed.toFixed(2) + "x", false)
        }
    }
    Shortcut {
        enabled: !root.modalOpen
        sequence: "]"
        onActivated: {
            root.mpvController.setSpeed(root.mpvController.speed + 0.1)
            root.showToast("Speed " + root.mpvController.speed.toFixed(2) + "x", false)
        }
    }
    Shortcut {
        enabled: !root.modalOpen
        sequence: "Backspace"
        onActivated: {
            root.mpvController.setSpeed(1.0)
            root.showToast("Speed 1.00x", false)
        }
    }
    Shortcut {
        enabled: !root.modalOpen
        sequence: "A"
        onActivated: root.mpvController.cycleAudioTrack()
    }
    Shortcut {
        enabled: !root.modalOpen
        sequence: "S"
        onActivated: root.mpvController.cycleSubtitleTrack()
    }
    Shortcut {
        enabled: !root.modalOpen
        sequence: root.hotkeyStore.bindings.pin || "T"
        onActivated: root.setAlwaysOnTop(!root.alwaysOnTop)
    }
    Shortcut {
        enabled: !root.modalOpen
        sequence: root.hotkeyStore.bindings.miniMode || "Ctrl+M"
        onActivated: root.toggleMiniMode()
    }
    Shortcut {
        enabled: !root.modalOpen
        sequence: root.hotkeyStore.bindings.stats || "Tab"
        onActivated: {
            if (!root.miniMode) {
                root.statsOpen = !root.statsOpen
            }
        }
    }
    Shortcut {
        enabled: !root.modalOpen
        sequence: "."
        onActivated: {
            if (root.mpvController.hasMedia) {
                root.mpvController.frameStep()
                root.showToast("Frame +1", false)
            }
        }
    }
    Shortcut {
        enabled: !root.modalOpen
        sequence: ","
        onActivated: {
            if (root.mpvController.hasMedia) {
                root.mpvController.frameBackStep()
                root.showToast("Frame -1", false)
            }
        }
    }
    Shortcut {
        enabled: !root.modalOpen
        sequence: root.hotkeyStore.bindings.abLoop || "R"
        onActivated: {
            const msg = root.mpvController.cycleAbLoop()
            if (msg.length > 0) {
                root.showToast(msg, false)
            }
        }
    }
    Shortcut {
        enabled: !root.modalOpen
        sequence: "Shift+A"
        onActivated: {
            if (root.mpvController.hasMedia) {
                root.mpvController.setAbLoopA()
                root.showToast("Loop A set at " + root.mpvController.formatSeconds(root.mpvController.abLoopA), false)
            }
        }
    }
    Shortcut {
        enabled: !root.modalOpen
        sequence: "Shift+B"
        onActivated: {
            if (root.mpvController.hasMedia) {
                root.mpvController.setAbLoopB()
                if (root.mpvController.abLoopActive) {
                    root.showToast("A–B Loop active", false)
                }
            }
        }
    }
    Shortcut {
        enabled: !root.modalOpen
        sequence: "Shift+C"
        onActivated: {
            root.mpvController.clearAbLoop()
            root.showToast("A–B Loop cleared", false)
        }
    }
    Shortcut {
        enabled: !root.modalOpen
        sequence: root.hotkeyStore.bindings.bookmark || "B"
        onActivated: root.addCurrentBookmark()
    }
    Shortcut {
        enabled: !root.modalOpen
        sequence: root.hotkeyStore.bindings.screenshot || "Ctrl+S"
        onActivated: {
            if (!root.mpvController.hasMedia) {
                return
            }
            if (root.mpvController.isAudioOnly) {
                root.showToast("Screenshots require a video track", false)
            } else {
                root.mpvController.takeScreenshot()
            }
        }
    }
    Shortcut {
        enabled: !root.modalOpen
        sequence: root.hotkeyStore.bindings.clipTrim || "Ctrl+E"
        onActivated: {
            if (!root.mpvController.hasMedia) {
                return
            }
            if (playerHud.isLocalMedia) {
                clipExportDialog.openForCurrentMedia()
            } else {
                root.showToast("Clip trimming requires a local media file", false)
            }
        }
    }
    Shortcut {
        enabled: !root.modalOpen
        sequence: root.hotkeyStore.bindings.onlineSubtitles || "Ctrl+Shift+S"
        onActivated: {
            if (root.mpvController.hasMedia) {
                subtitleSearchDialog.openForCurrentMedia()
            }
        }
    }
    Shortcut {
        enabled: !root.modalOpen
        sequence: root.hotkeyStore.bindings.preferences || "Ctrl+,"
        onActivated: preferencesDialog.openOnTab(0)
    }

    // Right-click Cinema Glass context menu
    Menu {
        id: canvasContextMenu
        width: 225

        background: Rectangle {
            radius: Theme.radiusControl
            color: Theme.popupGlass
            border.color: Theme.borderSubtle
            border.width: 1
        }

        delegate: MenuItem {
            id: ctxItem
            implicitHeight: 30
            leftPadding: 12
            rightPadding: 12
            contentItem: RowLayout {
                spacing: 8
                Label {
                    Layout.fillWidth: true
                    text: ctxItem.text
                    color: ctxItem.enabled ? Theme.textPrimary : Theme.textSecondary
                    font.pixelSize: 12
                    elide: Text.ElideRight
                }
                Label {
                    visible: ctxItem.checkable && ctxItem.checked
                    text: "✓"
                    color: Theme.accentHover
                    font.pixelSize: 12
                    font.weight: Font.Bold
                }
            }
            background: Rectangle {
                radius: 6
                color: ctxItem.highlighted ? Theme.surfaceHover : "transparent"
            }
        }

        MenuItem {
            enabled: root.mpvController.hasMedia
            text: root.mpvController.paused ? "Play" : "Pause"
            onTriggered: root.mpvController.togglePlayPause()
        }
        MenuItem {
            text: "Open File…"
            onTriggered: openFileDialog.open()
        }
        MenuItem {
            text: "Open Folder…"
            onTriggered: openFolderDialog.open()
        }
        MenuItem {
            text: "Open URL…"
            onTriggered: openUrlDialog.open()
        }
        MenuItem {
            enabled: !root.miniMode
            text: "Cinema Library Hub (H)"
            onTriggered: {
                root.libraryOpen = !root.libraryOpen
                root.revealHud()
            }
        }
        MenuSeparator {
            contentItem: Rectangle { implicitHeight: 1; color: Theme.borderSubtle }
        }
        Menu {
            title: "Playback Speed"
            width: 140
            background: Rectangle {
                radius: Theme.radiusControl
                color: Theme.popupGlass
                border.color: Theme.borderSubtle
                border.width: 1
            }
            delegate: MenuItem {
                id: spdMenuItem
                implicitHeight: 28
                contentItem: Label {
                    text: spdMenuItem.text
                    color: Theme.textPrimary
                    font.pixelSize: 12
                }
                background: Rectangle {
                    radius: 6
                    color: spdMenuItem.highlighted ? Theme.surfaceHover : "transparent"
                }
            }
            Repeater {
                model: [0.5, 0.75, 1.0, 1.25, 1.5, 2.0]
                delegate: MenuItem {
                    required property real modelData
                    text: modelData + "x"
                    onTriggered: root.mpvController.setSpeed(modelData)
                }
            }
        }
        MenuItem {
            enabled: !root.miniMode
            text: "Pro Studio Drawer…"
            onTriggered: {
                root.studioOpen = !root.studioOpen
                if (root.studioOpen) root.playlistOpen = false
                root.revealHud()
            }
        }
        MenuItem {
            enabled: root.mpvController.hasMedia
            text: "Online Subtitles…"
            onTriggered: subtitleSearchDialog.openForCurrentMedia()
        }
        MenuItem {
            enabled: root.mpvController.hasMedia && !root.mpvController.isAudioOnly
            text: "Take Screenshot"
            onTriggered: root.mpvController.takeScreenshot()
        }
        MenuItem {
            enabled: root.mpvController.hasMedia && playerHud.isLocalMedia
            text: "Creator Export Studio…"
            onTriggered: clipExportDialog.openForCurrentMedia()
        }
        MenuSeparator {
            contentItem: Rectangle { implicitHeight: 1; color: Theme.borderSubtle }
        }
        MenuItem {
            checkable: true
            checked: root.alwaysOnTop
            text: "Always on Top (Pin)"
            onTriggered: root.setAlwaysOnTop(!root.alwaysOnTop)
        }
        MenuItem {
            checkable: true
            checked: root.miniMode
            text: "Mini-Player Mode"
            onTriggered: root.toggleMiniMode()
        }
        MenuItem {
            enabled: !root.miniMode
            checkable: true
            checked: root.statsOpen
            text: "Live Stats HUD"
            onTriggered: root.statsOpen = !root.statsOpen
        }
        MenuItem {
            text: "Preferences & Hotkeys…"
            onTriggered: preferencesDialog.openOnTab(0)
        }
    }

    // Main video canvas
    VideoSurface {
        id: videoSurface
        anchors.fill: parent
        controller: root.mpvController
    }

    // Mouse interaction layer on canvas
    MouseArea {
        id: canvasMouseArea
        anchors.fill: parent
        hoverEnabled: true
        acceptedButtons: Qt.LeftButton | Qt.RightButton
        cursorShape: root.hudActive || !root.mpvController.hasMedia ? Qt.ArrowCursor : Qt.BlankCursor

        onPositionChanged: root.revealHud()

        onClicked: mouse => {
            root.revealHud()
            if (mouse.button === Qt.RightButton) {
                singleClickTimer.stop()
                canvasContextMenu.popup()
                return
            }
            if (mouse.button === Qt.LeftButton && root.mpvController.hasMedia) {
                singleClickTimer.restart()
            }
        }

        onDoubleClicked: mouse => {
            if (mouse.button === Qt.LeftButton) {
                singleClickTimer.stop()
                root.toggleFullscreen()
            }
        }

        onWheel: wheel => {
            const delta = wheel.angleDelta.y > 0 ? 5 : -5
            root.mpvController.adjustVolume(delta)
            root.showToast("Volume " + Math.round(root.mpvController.volume) + "%", false)
            root.revealHud()
        }
    }

    // Audiophile Music Mode backdrop + cover art + visualizer
    MusicView {
        id: musicView
        anchors.fill: parent
        mpvController: root.mpvController
        miniMode: root.miniMode
        onOpenEqualizerRequested: {
            studioDrawer.activeTab = 1
            root.studioOpen = true
            root.playlistOpen = false
            root.revealHud()
        }
    }

    // Smart drag-and-drop overlay (media, folders, or external subtitles)
    DropArea {
        anchors.fill: parent
        onEntered: drag => {
            if (drag.hasUrls) {
                drag.acceptProposedAction()
            }
        }
        onDropped: drop => {
            if (!drop.hasUrls || drop.urls.length === 0) {
                return
            }

            if (drop.urls.length === 1) {
                const dropped = drop.urls[0].toString()
                if (root.mpvController.hasMedia && root.playlistModel.isSubtitlePath(dropped)) {
                    root.mpvController.addSubtitleFile(dropped)
                    root.showToast("Subtitle added", false)
                    return
                }
                root.playlistModel.openFromPath(dropped)
                return
            }

            const list = []
            for (let i = 0; i < drop.urls.length; ++i) {
                list.push(drop.urls[i].toString())
            }
            root.playlistModel.openMultiple(list)
        }

        Rectangle {
            anchors.fill: parent
            anchors.margins: Theme.spaceLg
            radius: Theme.radiusCard
            color: "#333B82F6"
            border.color: Theme.accent
            border.width: 2
            visible: parent.containsDrag

            Label {
                anchors.centerIn: parent
                text: "Drop media, folder, or subtitle"
                color: Theme.textPrimary
                font.pixelSize: 20
                font.weight: Font.DemiBold
            }
        }
    }

    // Empty-state welcome card
    Rectangle {
        anchors.centerIn: parent
        width: Math.min(500, root.width - Theme.spaceXl * 2)
        implicitHeight: welcomeColumn.implicitHeight + Theme.spaceXl * 2
        radius: Theme.radiusCard
        color: Theme.surfaceGlass
        border.color: Theme.borderSubtle
        border.width: 1
        visible: !root.mpvController.hasMedia && !root.libraryOpen

        ColumnLayout {
            id: welcomeColumn
            anchors.fill: parent
            anchors.margins: Theme.spaceXl
            spacing: Theme.spaceMd

            Label {
                Layout.alignment: Qt.AlignHCenter
                text: "SourceMediaPlayer"
                color: Theme.textPrimary
                font.pixelSize: 26
                font.weight: Font.Bold
            }

            Label {
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.WordWrap
                text: "Drop any video, audio, or folder anywhere—or pick an option below."
                color: Theme.textSecondary
                font.pixelSize: 13
            }

            RowLayout {
                Layout.alignment: Qt.AlignHCenter
                Layout.topMargin: Theme.spaceSm
                spacing: Theme.spaceSm

                HudButton {
                    text: "Open File…"
                    accented: true
                    onClicked: openFileDialog.open()
                }
                HudButton {
                    text: "Open Folder…"
                    onClicked: openFolderDialog.open()
                }
                HudButton {
                    text: "Open URL…"
                    onClicked: openUrlDialog.open()
                }
                HudButton {
                    text: "Cinema Library"
                    onClicked: root.libraryOpen = true
                }
            }

            // Continue Watching / Recent Media (powered by SQLite HistoryStore)
            ColumnLayout {
                visible: root.recentItems.length > 0 && !root.miniMode
                Layout.fillWidth: true
                Layout.topMargin: Theme.spaceSm
                spacing: 4

                RowLayout {
                    Layout.fillWidth: true
                    Label {
                        Layout.fillWidth: true
                        text: "Continue Watching"
                        color: Theme.textSecondary
                        font.pixelSize: 11
                        font.weight: Font.DemiBold
                    }
                    Button {
                        focusPolicy: Qt.NoFocus
                        implicitHeight: 20
                        implicitWidth: clearHistLbl.implicitWidth + 8
                        onClicked: root.historyStore.clearHistory()
                        contentItem: Label {
                            id: clearHistLbl
                            text: "Clear"
                            color: parent.hovered ? Theme.textPrimary : Theme.textSecondary
                            font.pixelSize: 10
                        }
                        background: Rectangle {
                            radius: 4
                            color: parent.hovered ? Theme.ghostHover : "transparent"
                        }
                    }
                }

                Repeater {
                    model: root.recentItems

                    delegate: Rectangle {
                        required property var modelData
                        readonly property real ratio: modelData.duration > 0.0
                            ? Math.max(0.0, Math.min(1.0, modelData.position / modelData.duration))
                            : 0.0

                        Layout.fillWidth: true
                        height: 36
                        radius: 8
                        color: itemMouse.containsMouse ? Theme.surfaceHover : "#14FFFFFF"
                        border.color: Theme.borderSubtle
                        border.width: 1

                        MouseArea {
                            id: itemMouse
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: root.playlistModel.openFromPath(modelData.mediaPath)
                        }

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 10
                            anchors.rightMargin: 6
                            spacing: 8

                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 3

                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: 6
                                    Label {
                                        Layout.fillWidth: true
                                        elide: Text.ElideRight
                                        text: modelData.title
                                        color: Theme.textPrimary
                                        font.pixelSize: 11
                                        font.weight: Font.Medium
                                    }
                                    Label {
                                        text: modelData.position >= 5.0
                                              ? (modelData.formattedPosition + " / " + modelData.formattedDuration)
                                              : modelData.formattedDuration
                                        color: Theme.textSecondary
                                        font.pixelSize: 10
                                        font.family: "monospace"
                                    }
                                }

                                Rectangle {
                                    Layout.fillWidth: true
                                    height: 2
                                    radius: 1
                                    color: Theme.trackBackground
                                    Rectangle {
                                        width: parent.width * ratio
                                        height: parent.height
                                        radius: 1
                                        color: Theme.accent
                                    }
                                }
                            }

                            IconButton {
                                iconName: "close"
                                buttonSize: 22
                                iconSize: 12
                                dangerHover: true
                                toolTipText: "Remove from history"
                                onClicked: root.historyStore.removeHistoryEntry(modelData.mediaPath)
                            }
                        }
                    }
                }
            }

            Label {
                Layout.alignment: Qt.AlignHCenter
                Layout.topMargin: Theme.spaceXs
                text: "Space: Play/Pause  •  Right-Click: Menu  •  Ctrl+,: Preferences"
                color: Theme.textSecondary
                font.pixelSize: 11
            }
        }
    }

    // Zero-Server Local Cinema Library Hub (Infuse / Plex feel)
    LibraryView {
        id: libraryView
        anchors.fill: parent
        libraryStore: root.libraryStore
        historyStore: root.historyStore
        mpvController: root.mpvController
        visible: root.libraryOpen && !root.miniMode
        onPlayMediaRequested: path => {
            root.libraryOpen = false
            root.playlistModel.openFromPath(path)
        }
        onAddFolderRequested: addLibraryFolderDialog.open()
        onOpenFileRequested: openFileDialog.open()
        onOpenUrlRequested: openUrlDialog.open()
        onCloseLibraryRequested: root.libraryOpen = false
    }

    // Auto-hiding frameless title bar
    TitleBar {
        id: titleBar
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        targetWindow: root
        windowTitle: root.title
        alwaysOnTop: root.alwaysOnTop
        miniMode: root.miniMode
        isFullscreen: root.isFullscreen
        isMaximized: root.isMaximized
        libraryOpen: root.libraryOpen
        opacity: (root.hudActive || !root.mpvController.hasMedia || root.mpvController.isAudioOnly || root.libraryOpen) ? 1.0 : 0.0
        visible: opacity > 0.01

        Behavior on opacity { NumberAnimation { duration: Theme.animNormal } }

        onToggleLibrary: {
            if (!root.miniMode) {
                root.libraryOpen = !root.libraryOpen
                if (root.libraryOpen) {
                    root.playlistOpen = false
                    root.studioOpen = false
                }
                root.revealHud()
            }
        }
        onToggleAlwaysOnTop: root.setAlwaysOnTop(!root.alwaysOnTop)
        onToggleMiniMode: root.toggleMiniMode()
        onToggleMaximize: root.toggleMaximize()
    }

    // Top-center toast notification
    Rectangle {
        id: toastBanner
        anchors.top: parent.top
        anchors.topMargin: 58
        anchors.horizontalCenter: parent.horizontalCenter
        width: Math.min(toastLabel.implicitWidth + Theme.spaceXl * 1.5, root.width - 48)
        height: 34
        radius: 17
        color: root.toastError ? "#E67F1D1D" : Theme.surfaceElevated
        border.color: root.toastError ? Theme.danger : Theme.borderSubtle
        border.width: 1
        opacity: 0.0
        visible: opacity > 0.01

        Behavior on opacity { NumberAnimation { duration: Theme.animFast } }

        Label {
            id: toastLabel
            anchors.centerIn: parent
            width: parent.width - Theme.spaceLg
            horizontalAlignment: Text.AlignHCenter
            elide: Text.ElideRight
            text: root.toastText
            color: Theme.textPrimary
            font.pixelSize: 12
            font.weight: Font.Medium
        }
    }

    // PotPlayer-style live Stats HUD (Tab)
    StatsHud {
        id: statsHud
        anchors.top: parent.top
        anchors.topMargin: 56
        anchors.left: parent.left
        anchors.leftMargin: Theme.spaceLg
        mpvController: root.mpvController
        visible: root.statsOpen && !root.miniMode
    }

    // Slide-out smart playlist drawer
    PlaylistDrawer {
        id: playlistDrawer
        anchors.top: parent.top
        anchors.topMargin: 56
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 120
        playlistModel: root.playlistModel
        opened: root.playlistOpen && !root.miniMode
        onOpenFolderRequested: openFolderDialog.open()
        onCloseRequested: root.playlistOpen = false
    }

    // Slide-out Pro Studio drawer (Video / Audio / Dual Subtitles)
    StudioDrawer {
        id: studioDrawer
        anchors.top: parent.top
        anchors.topMargin: 56
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 120
        mpvController: root.mpvController
        opened: root.studioOpen && !root.miniMode
        onOpenSubtitleRequested: openSubtitleDialog.open()
        onOpenCustomShaderRequested: openShaderDialog.open()
        onCloseRequested: root.studioOpen = false
    }

    // Floating auto-hiding bottom HUD pill
    PlayerHud {
        id: playerHud
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        mpvController: root.mpvController
        playlistModel: root.playlistModel
        historyStore: root.historyStore
        playlistOpen: root.playlistOpen
        studioOpen: root.studioOpen
        statsOpen: root.statsOpen
        miniMode: root.miniMode
        isFullscreen: root.isFullscreen
        currentBookmarks: root.currentBookmarks
        opacity: (!root.libraryOpen && (root.hudActive || !root.mpvController.hasMedia || root.mpvController.isAudioOnly || root.playlistOpen || root.studioOpen)) ? 1.0 : 0.0
        visible: opacity > 0.01

        Behavior on opacity { NumberAnimation { duration: Theme.animNormal } }

        onOpenFileRequested: openFileDialog.open()
        onOpenFolderRequested: openFolderDialog.open()
        onOpenUrlRequested: openUrlDialog.open()
        onOpenSubtitleRequested: openSubtitleDialog.open()
        onOpenOnlineSubtitlesRequested: {
            if (root.mpvController.hasMedia) {
                subtitleSearchDialog.openForCurrentMedia()
            }
        }
        onOpenPreferencesRequested: preferencesDialog.openOnTab(0)
        onTogglePlaylistRequested: {
            root.playlistOpen = !root.playlistOpen
            if (root.playlistOpen) {
                root.studioOpen = false
            }
        }
        onToggleStudioRequested: {
            root.studioOpen = !root.studioOpen
            if (root.studioOpen) {
                root.playlistOpen = false
            }
        }
        onToggleStatsRequested: root.statsOpen = !root.statsOpen
        onAbLoopCycleRequested: {
            const msg = root.mpvController.cycleAbLoop()
            if (msg.length > 0) {
                root.showToast(msg, false)
            }
        }
        onAddBookmarkRequested: root.addCurrentBookmark()
        onTakeScreenshotRequested: {
            if (root.mpvController.hasMedia && !root.mpvController.isAudioOnly) {
                root.mpvController.takeScreenshot()
            }
        }
        onOpenClipTrimmerRequested: {
            if (root.mpvController.hasMedia && playerHud.isLocalMedia) {
                clipExportDialog.openForCurrentMedia()
            }
        }
        onToggleFullscreenRequested: root.toggleFullscreen()
        onExitMiniModeRequested: root.toggleMiniMode()
        onHoverActivity: root.revealHud()
    }

    // Native system resize handles for frameless window edges and corners
    ResizeEdge { edges: Qt.LeftEdge; x: 0; y: 6; width: 6; height: root.height - 12; cursor: Qt.SizeHorCursor }
    ResizeEdge { edges: Qt.RightEdge; x: root.width - 6; y: 6; width: 6; height: root.height - 12; cursor: Qt.SizeHorCursor }
    ResizeEdge { edges: Qt.TopEdge; x: 6; y: 0; width: root.width - 12; height: 6; cursor: Qt.SizeVerCursor }
    ResizeEdge { edges: Qt.BottomEdge; x: 6; y: root.height - 6; width: root.width - 12; height: 6; cursor: Qt.SizeVerCursor }
    ResizeEdge { edges: Qt.TopEdge | Qt.LeftEdge; x: 0; y: 0; width: 8; height: 8; cursor: Qt.SizeFDiagCursor }
    ResizeEdge { edges: Qt.TopEdge | Qt.RightEdge; x: root.width - 8; y: 0; width: 8; height: 8; cursor: Qt.SizeBDiagCursor }
    ResizeEdge { edges: Qt.BottomEdge | Qt.LeftEdge; x: 0; y: root.height - 8; width: 8; height: 8; cursor: Qt.SizeBDiagCursor }
    ResizeEdge { edges: Qt.BottomEdge | Qt.RightEdge; x: root.width - 8; y: root.height - 8; width: 8; height: 8; cursor: Qt.SizeFDiagCursor }

    component ResizeEdge: MouseArea {
        required property int edges
        property int cursor: Qt.ArrowCursor

        enabled: !root.isFullscreen && !root.isMaximized
        visible: enabled
        cursorShape: cursor
        onPressed: root.startSystemResize(edges)
    }
}
