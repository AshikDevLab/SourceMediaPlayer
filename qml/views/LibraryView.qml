import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import SourceMediaPlayer

Rectangle {
    id: libView

    required property LibraryStore libraryStore
    required property HistoryStore historyStore
    required property MpvController mpvController

    signal playMediaRequested(string path)
    signal addFolderRequested()
    signal openFileRequested()
    signal openUrlRequested()
    signal closeLibraryRequested()

    property string category: "all"       // "all", "movies", "series", "music"
    property string selectedSeries: ""
    property int selectedSeason: -1
    property string searchQuery: ""
    readonly property bool searchFocused: searchBox.activeFocus

    property var counts: ({ all: 0, movies: 0, series: 0, episodes: 0, music: 0 })
    property var itemsModel: []
    property var seasonsModel: []
    property var recentItems: []

    color: Theme.background

    function refreshAll() {
        counts = libraryStore.countsSummary()
        recentItems = historyStore.recentHistory(8)
        seasonsModel = (category === "series" && selectedSeries.length > 0)
            ? libraryStore.seasonsForSeries(selectedSeries)
            : []
        itemsModel = libraryStore.queryItems(category, searchQuery, selectedSeries, selectedSeason)
    }

    function switchCategory(cat) {
        category = cat
        selectedSeries = ""
        selectedSeason = -1
        refreshAll()
    }

    function openSeries(seriesName) {
        category = "series"
        selectedSeries = seriesName
        selectedSeason = -1
        refreshAll()
    }

    Component.onCompleted: refreshAll()
    onVisibleChanged: {
        if (visible) {
            refreshAll()
        } else {
            searchBox.focus = false
        }
    }

    Connections {
        target: libView.libraryStore
        function onLibraryChanged() { libView.refreshAll() }
        function onFoldersChanged() { libView.refreshAll() }
    }

    Connections {
        target: libView.historyStore
        function onHistoryChanged() {
            libView.recentItems = libView.historyStore.recentHistory(8)
        }
    }

    // Subtle atmospheric ambient glow behind library
    Rectangle {
        anchors.fill: parent
        gradient: Gradient {
            GradientStop { position: 0.0; color: "#121622" }
            GradientStop { position: 0.35; color: "#0B0D14" }
            GradientStop { position: 1.0; color: "#08090D" }
        }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.topMargin: 58
        anchors.leftMargin: Theme.spaceXl
        anchors.rightMargin: Theme.spaceXl
        anchors.bottomMargin: Theme.spaceLg
        spacing: Theme.spaceMd

        // Top Header: Categories + Search + Actions
        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.spaceSm

            // Category Pills
            Rectangle {
                height: 36
                radius: 10
                color: "#16FFFFFF"
                border.color: Theme.borderSubtle
                border.width: 1
                implicitWidth: catRow.implicitWidth + 6

                RowLayout {
                    id: catRow
                    anchors.fill: parent
                    anchors.margins: 3
                    spacing: 3

                    Repeater {
                        model: [
                            { id: "all", label: "All", count: libView.counts.all || 0 },
                            { id: "movies", label: "Movies", count: libView.counts.movies || 0 },
                            { id: "series", label: "TV Series", count: libView.counts.series || 0 },
                            { id: "music", label: "Music", count: libView.counts.music || 0 }
                        ]

                        delegate: Button {
                            required property var modelData
                            readonly property bool isSelected: libView.category === modelData.id

                            Layout.fillHeight: true
                            focusPolicy: Qt.NoFocus
                            implicitWidth: catLbl.implicitWidth + 20
                            onClicked: libView.switchCategory(modelData.id)

                            contentItem: Label {
                                id: catLbl
                                text: modelData.label + " (" + modelData.count + ")"
                                color: isSelected ? "#FFFFFF" : Theme.textSecondary
                                font.pixelSize: 12
                                font.weight: isSelected ? Font.DemiBold : Font.Medium
                                horizontalAlignment: Text.AlignHCenter
                                verticalAlignment: Text.AlignVCenter
                            }

                            background: Rectangle {
                                radius: 7
                                color: isSelected
                                       ? Theme.accent
                                       : (parent.hovered ? Theme.ghostHover : "transparent")
                                Behavior on color { ColorAnimation { duration: Theme.animFast } }
                            }
                        }
                    }
                }
            }

            // Search Field
            TextField {
                id: searchBox
                Layout.fillWidth: true
                Layout.maximumWidth: 320
                placeholderText: "Search titles, series, artists…"
                placeholderTextColor: Theme.textSecondary
                color: Theme.textPrimary
                font.pixelSize: 12
                selectByMouse: true
                leftPadding: 12
                rightPadding: 12
                topPadding: 8
                bottomPadding: 8
                Keys.onEscapePressed: searchBox.focus = false
                onTextChanged: {
                    libView.searchQuery = text
                    libView.itemsModel = libView.libraryStore.queryItems(
                        libView.category,
                        libView.searchQuery,
                        libView.selectedSeries,
                        libView.selectedSeason)
                }

                background: Rectangle {
                    radius: 10
                    color: "#18FFFFFF"
                    border.color: searchBox.activeFocus ? Theme.accent : Theme.borderSubtle
                    border.width: 1
                }
            }

            Item { Layout.fillWidth: true }

            BusyIndicator {
                implicitWidth: 22
                implicitHeight: 22
                running: libView.libraryStore.scanning
                visible: libView.libraryStore.scanning
            }

            HudButton {
                text: "Rescan"
                enabled: !libView.libraryStore.scanning && libView.libraryStore.watchFolders.length > 0
                onClicked: libView.libraryStore.rescan()
            }

            HudButton {
                text: "+ Add Folder"
                accented: true
                onClicked: libView.addFolderRequested()
            }

            HudButton {
                visible: libView.mpvController.hasMedia
                active: true
                text: "Now Playing"
                onClicked: libView.closeLibraryRequested()
            }
        }

        // Watch Folders Strip
        Flow {
            visible: libView.libraryStore.watchFolders.length > 0
            Layout.fillWidth: true
            spacing: 6

            Repeater {
                model: libView.libraryStore.watchFolders

                delegate: Rectangle {
                    required property string modelData
                    readonly property string shortName: {
                        const parts = modelData.split("/")
                        const last = parts.length > 0 ? parts[parts.length - 1] : ""
                        return last.length > 0 ? last : modelData
                    }

                    height: 24
                    width: folderRow.implicitWidth + 14
                    radius: 12
                    color: "#16FFFFFF"
                    border.color: Theme.borderSubtle
                    border.width: 1

                    ToolTip.visible: folderMouse.containsMouse
                    ToolTip.delay: 450
                    ToolTip.text: modelData

                    MouseArea {
                        id: folderMouse
                        anchors.fill: parent
                        hoverEnabled: true
                        acceptedButtons: Qt.NoButton
                    }

                    RowLayout {
                        id: folderRow
                        anchors.centerIn: parent
                        spacing: 4

                        Label {
                            text: shortName
                            color: Theme.textSecondary
                            font.pixelSize: 11
                        }

                        IconButton {
                            iconName: "close"
                            buttonSize: 18
                            iconSize: 10
                            dangerHover: true
                            toolTipText: "Remove folder from library"
                            onClicked: libView.libraryStore.removeFolder(modelData)
                        }
                    }
                }
            }
        }

        // TV Series Drill-Down Breadcrumb + Season Pills
        RowLayout {
            visible: libView.category === "series" && libView.selectedSeries.length > 0
            Layout.fillWidth: true
            spacing: Theme.spaceSm

            HudButton {
                compact: true
                text: "← All Series"
                onClicked: {
                    libView.selectedSeries = ""
                    libView.selectedSeason = -1
                    libView.refreshAll()
                }
            }

            Label {
                text: libView.selectedSeries
                color: Theme.textPrimary
                font.pixelSize: 16
                font.weight: Font.Bold
            }

            HudButton {
                compact: true
                active: libView.selectedSeason === -1
                text: "All Seasons"
                onClicked: {
                    libView.selectedSeason = -1
                    libView.refreshAll()
                }
            }

            Repeater {
                model: libView.seasonsModel

                delegate: HudButton {
                    required property int modelData
                    compact: true
                    active: libView.selectedSeason === modelData
                    text: "Season " + modelData
                    onClicked: {
                        libView.selectedSeason = modelData
                        libView.refreshAll()
                    }
                }
            }

            Item { Layout.fillWidth: true }
        }

        // Continue Watching Carousel (All tab, no active search)
        ColumnLayout {
            visible: libView.category === "all"
                     && libView.searchQuery.trim().length === 0
                     && libView.recentItems.length > 0
                     && libView.libraryStore.watchFolders.length > 0
            Layout.fillWidth: true
            spacing: 6

            Label {
                text: "Continue Watching"
                color: Theme.textSecondary
                font.pixelSize: 12
                font.weight: Font.DemiBold
            }

            ListView {
                Layout.fillWidth: true
                Layout.preferredHeight: 132
                orientation: ListView.Horizontal
                spacing: Theme.spaceMd
                clip: true
                model: libView.recentItems

                delegate: Rectangle {
                    required property var modelData
                    readonly property real ratio: modelData.duration > 0.0
                        ? Math.max(0.0, Math.min(1.0, modelData.position / modelData.duration))
                        : 0.0
                    readonly property int thumbSec: Math.max(5, Math.floor(Math.max(modelData.position, modelData.duration * 0.15)))

                    width: 210
                    height: 128
                    radius: 12
                    color: "#16FFFFFF"
                    border.color: cwMouse.containsMouse ? Theme.accent : Theme.borderSubtle
                    border.width: 1
                    clip: true

                    MouseArea {
                        id: cwMouse
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: libView.playMediaRequested(modelData.mediaPath)
                    }

                    Image {
                        anchors.fill: parent
                        anchors.bottomMargin: 34
                        source: "image://thumbnails/card/" + thumbSec + "?path=" + encodeURIComponent(modelData.mediaPath)
                        asynchronous: true
                        fillMode: Image.PreserveAspectCrop
                    }

                    Rectangle {
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.bottom: parent.bottom
                        height: 36
                        color: "#E810131B"

                        Rectangle {
                            anchors.top: parent.top
                            anchors.left: parent.left
                            anchors.right: parent.right
                            height: 2
                            color: Theme.trackBackground
                            Rectangle {
                                width: parent.width * ratio
                                height: parent.height
                                color: Theme.accent
                            }
                        }

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 8
                            anchors.rightMargin: 8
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
                                text: modelData.formattedPosition
                                color: Theme.textSecondary
                                font.pixelSize: 10
                                font.family: "monospace"
                            }
                        }
                    }
                }
            }
        }

        // Empty-Library Onboarding
        Item {
            visible: libView.libraryStore.watchFolders.length === 0
            Layout.fillWidth: true
            Layout.fillHeight: true

            Rectangle {
                anchors.centerIn: parent
                width: Math.min(520, parent.width - 32)
                implicitHeight: emptyCol.implicitHeight + Theme.spaceXl * 2
                radius: Theme.radiusCard
                color: Theme.surfaceGlass
                border.color: Theme.borderSubtle
                border.width: 1

                ColumnLayout {
                    id: emptyCol
                    anchors.fill: parent
                    anchors.margins: Theme.spaceXl
                    spacing: Theme.spaceMd

                    Label {
                        Layout.alignment: Qt.AlignHCenter
                        text: "Cinema Library Hub"
                        color: Theme.textPrimary
                        font.pixelSize: 22
                        font.weight: Font.Bold
                    }

                    Label {
                        Layout.fillWidth: true
                        horizontalAlignment: Text.AlignHCenter
                        wrapMode: Text.WordWrap
                        text: "Add your Movies, TV Series, or Music folders to browse posters, auto-grouped seasons, format badges, and instant resume—100% offline with zero server setup."
                        color: Theme.textSecondary
                        font.pixelSize: 13
                    }

                    RowLayout {
                        Layout.alignment: Qt.AlignHCenter
                        Layout.topMargin: Theme.spaceXs
                        spacing: Theme.spaceSm

                        HudButton {
                            text: "+ Add Media Folder"
                            accented: true
                            onClicked: libView.addFolderRequested()
                        }
                        HudButton {
                            text: "Open File…"
                            onClicked: libView.openFileRequested()
                        }
                        HudButton {
                            text: "Open URL…"
                            onClicked: libView.openUrlRequested()
                        }
                    }
                }
            }
        }

        // Main Responsive Media Grid
        GridView {
            id: libraryGrid
            visible: libView.libraryStore.watchFolders.length > 0
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            cacheBuffer: 240
            model: libView.itemsModel

            readonly property int columns: Math.max(2, Math.floor(width / 236))
            cellWidth: Math.floor(width / columns)
            cellHeight: 196

            ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

            delegate: Item {
                required property var modelData
                width: libraryGrid.cellWidth
                height: libraryGrid.cellHeight

                readonly property bool isGroup: !!modelData.isSeriesGroup
                readonly property bool isMusic: !!modelData.isAudio
                readonly property int thumbSec: Math.max(
                    5,
                    Math.floor((modelData.duration > 0 ? modelData.duration : 120) * 0.15))
                readonly property string thumbSource: isMusic
                    ? ("image://albumart/cover?path=" + encodeURIComponent(modelData.path))
                    : ("image://thumbnails/card/" + thumbSec + "?path=" + encodeURIComponent(modelData.path))

                Rectangle {
                    anchors.fill: parent
                    anchors.margins: 6
                    radius: 14
                    color: "#15FFFFFF"
                    border.color: cardMouse.containsMouse ? Theme.accent : Theme.borderSubtle
                    border.width: 1
                    clip: true

                    Behavior on border.color { ColorAnimation { duration: Theme.animFast } }

                    MouseArea {
                        id: cardMouse
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: {
                            if (isGroup) {
                                libView.openSeries(modelData.seriesName)
                            } else {
                                libView.playMediaRequested(modelData.path)
                            }
                        }
                    }

                    ColumnLayout {
                        anchors.fill: parent
                        spacing: 0

                        // Artwork / Video Frame Thumbnail Area
                        Item {
                            Layout.fillWidth: true
                            Layout.fillHeight: true

                            Rectangle {
                                anchors.fill: parent
                                color: "#0D1017"
                            }

                            Image {
                                id: cardThumb
                                anchors.fill: parent
                                source: thumbSource
                                asynchronous: true
                                fillMode: Image.PreserveAspectCrop
                            }

                            // Music fallback glyph when no cover art embedded
                            Image {
                                visible: isMusic && cardThumb.status !== Image.Ready
                                anchors.centerIn: parent
                                width: 42
                                height: 42
                                source: Qt.resolvedUrl("icons/music.svg")
                                opacity: 0.72
                            }

                            // Subtle bottom gradient inside thumbnail
                            Rectangle {
                                anchors.left: parent.left
                                anchors.right: parent.right
                                anchors.bottom: parent.bottom
                                height: 32
                                gradient: Gradient {
                                    GradientStop { position: 0.0; color: "transparent" }
                                    GradientStop { position: 1.0; color: "#BB080A10" }
                                }
                            }

                            // Top-left Resolution / Codec Badges
                            Row {
                                anchors.top: parent.top
                                anchors.left: parent.left
                                anchors.margins: 7
                                spacing: 4

                                Rectangle {
                                    visible: modelData.resolutionTag && modelData.resolutionTag.length > 0
                                    height: 18
                                    width: resLbl.implicitWidth + 10
                                    radius: 5
                                    color: "#CC0B0E14"
                                    border.color: Theme.borderGlass
                                    border.width: 1
                                    Label {
                                        id: resLbl
                                        anchors.centerIn: parent
                                        text: modelData.resolutionTag || ""
                                        color: Theme.accentHover
                                        font.pixelSize: 9
                                        font.weight: Font.Bold
                                    }
                                }

                                Rectangle {
                                    visible: modelData.codecTag && modelData.codecTag.length > 0
                                    height: 18
                                    width: codLbl.implicitWidth + 10
                                    radius: 5
                                    color: "#CC0B0E14"
                                    border.color: Theme.borderGlass
                                    border.width: 1
                                    Label {
                                        id: codLbl
                                        anchors.centerIn: parent
                                        text: modelData.codecTag || ""
                                        color: Theme.textPrimary
                                        font.pixelSize: 9
                                        font.weight: Font.Medium
                                    }
                                }
                            }

                            // Bottom-right Duration or Episode/Season Pill
                            Rectangle {
                                anchors.bottom: parent.bottom
                                anchors.right: parent.right
                                anchors.margins: 7
                                height: 18
                                width: pillLbl.implicitWidth + 10
                                radius: 5
                                color: "#D40B0E14"
                                visible: pillLbl.text.length > 0

                                Label {
                                    id: pillLbl
                                    anchors.centerIn: parent
                                    text: {
                                        if (isGroup) {
                                            return modelData.seasonCount + "S • " + modelData.episodeCount + " Eps"
                                        }
                                        return modelData.formattedDuration || ""
                                    }
                                    color: isGroup ? Theme.badgeEmerald : Theme.textPrimary
                                    font.pixelSize: 9
                                    font.family: "monospace"
                                    font.weight: Font.DemiBold
                                }
                            }
                        }

                        // Metadata Footer
                        ColumnLayout {
                            Layout.fillWidth: true
                            Layout.preferredHeight: 48
                            Layout.leftMargin: 10
                            Layout.rightMargin: 10
                            Layout.topMargin: 6
                            Layout.bottomMargin: 6
                            spacing: 2

                            Label {
                                Layout.fillWidth: true
                                elide: Text.ElideRight
                                text: {
                                    if (modelData.mediaType === "episode" && modelData.episodeCode) {
                                        return modelData.episodeCode + " • " + modelData.title
                                    }
                                    return modelData.title
                                }
                                color: Theme.textPrimary
                                font.pixelSize: 12
                                font.weight: Font.DemiBold
                            }

                            Label {
                                Layout.fillWidth: true
                                elide: Text.ElideRight
                                text: {
                                    if (isGroup) {
                                        return "TV Series"
                                    }
                                    if (isMusic) {
                                        const art = modelData.artist || ""
                                        const alb = modelData.album || ""
                                        if (art.length > 0 && alb.length > 0) return art + " — " + alb
                                        return art.length > 0 ? art : (alb.length > 0 ? alb : "Music")
                                    }
                                    if (modelData.mediaType === "episode") {
                                        return modelData.seriesName || "TV Episode"
                                    }
                                    return modelData.year > 0 ? String(modelData.year) : "Movie"
                                }
                                color: Theme.textSecondary
                                font.pixelSize: 10
                            }
                        }
                    }
                }
            }
        }
    }
}
