import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Window
import SourceMediaPlayer

Item {
    id: hud

    required property MpvController mpvController
    required property PlaylistModel playlistModel
    required property HistoryStore historyStore
    required property bool playlistOpen
    required property bool studioOpen
    required property bool statsOpen
    required property bool miniMode
    required property bool isFullscreen
    required property var currentBookmarks
    property bool canResumeLast: false

    readonly property bool isLocalMedia: hud.mpvController.currentPath.length > 0
        && !hud.mpvController.currentPath.startsWith("http")
        && !hud.mpvController.currentPath.startsWith("rtsp")
        && !hud.mpvController.currentPath.startsWith("rtmp")

    readonly property bool showSecondaryIcons: !hud.miniMode && hud.width >= 860
    readonly property bool showVolumeSlider: !hud.miniMode && hud.width >= 740
    readonly property real maxPopupHeight: Math.max(
        160,
        (hud.Window.window ? hud.Window.window.height : 500) - 160)

    readonly property bool interacting: hudHoverHandler.hovered
        || seekSlider.pressed
        || volumeSlider.pressed
        || speedPopup.visible
        || audioPopup.visible
        || subPopup.visible
        || bmkPopup.visible
        || openPopup.visible

    signal openFileRequested()
    signal openFolderRequested()
    signal openDiscRequested()
    signal openUrlRequested()
    signal playOrResumeRequested()
    signal openSubtitleRequested()
    signal openOnlineSubtitlesRequested()
    signal openMediaInfoRequested()
    signal openPreferencesRequested()
    signal togglePlaylistRequested()
    signal toggleStudioRequested()
    signal toggleStatsRequested()
    signal abLoopCycleRequested()
    signal addBookmarkRequested()
    signal takeScreenshotRequested()
    signal openClipTrimmerRequested()
    signal toggleFullscreenRequested()
    signal exitMiniModeRequested()
    signal hoverActivity()

    implicitHeight: (miniMode ? 88 : 106)

    // Soft cinema bottom vignette behind the floating glass pill
    Rectangle {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        height: parent.height + 36
        gradient: Gradient {
            GradientStop { position: 0.0; color: "transparent" }
            GradientStop { position: 0.45; color: "#7006080D" }
            GradientStop { position: 1.0; color: Theme.vignetteBottom }
        }
    }

    Rectangle {
        id: glassPill
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.leftMargin: hud.miniMode ? Theme.spaceSm : Theme.spaceLg
        anchors.rightMargin: hud.miniMode ? Theme.spaceSm : Theme.spaceLg
        anchors.bottomMargin: hud.miniMode ? Theme.spaceSm : Theme.spaceMd
        height: hud.miniMode ? 76 : 86
        radius: Theme.radiusPill
        color: Theme.hudGlass
        border.color: Theme.borderGlass
        border.width: 1

        HoverHandler {
            id: hudHoverHandler
            onHoveredChanged: hud.hoverActivity()
        }

        ColumnLayout {
            anchors.fill: parent
            anchors.leftMargin: hud.miniMode ? Theme.spaceMd : Theme.spaceLg
            anchors.rightMargin: hud.miniMode ? Theme.spaceMd : Theme.spaceLg
            anchors.topMargin: 8
            anchors.bottomMargin: 8
            spacing: 4

            // Precision seekbar with A-B loop range, bookmarks, chapter ticks & FFmpeg preview
            Item {
                Layout.fillWidth: true
                Layout.preferredHeight: 22

                Slider {
                    id: seekSlider
                    anchors.fill: parent
                    focusPolicy: Qt.NoFocus
                    enabled: hud.mpvController.duration > 0.0
                    from: 0.0
                    to: Math.max(1.0, hud.mpvController.duration)

                    Binding {
                        target: seekSlider
                        property: "value"
                        value: hud.mpvController.position
                        when: !seekSlider.pressed
                    }

                    onMoved: hud.mpvController.seekAbsolute(value)

                    background: Rectangle {
                        id: seekTrack
                        x: seekSlider.leftPadding
                        y: seekSlider.topPadding + seekSlider.availableHeight / 2 - height / 2
                        width: seekSlider.availableWidth
                        height: seekHoverArea.containsMouse || seekSlider.pressed ? 6 : 3
                        radius: height / 2
                        color: Theme.trackBackground

                        Behavior on height { NumberAnimation { duration: Theme.animFast } }

                        Rectangle {
                            width: seekSlider.visualPosition * parent.width
                            height: parent.height
                            radius: parent.radius
                            color: Theme.accent
                        }

                        // Active A-B Loop segment highlight
                        Rectangle {
                            readonly property real dur: hud.mpvController.duration
                            readonly property real aRatio: dur > 0 && hud.mpvController.abLoopA >= 0
                                ? Math.max(0.0, Math.min(1.0, hud.mpvController.abLoopA / dur))
                                : 0.0
                            readonly property real bRatio: dur > 0 && hud.mpvController.abLoopB > hud.mpvController.abLoopA
                                ? Math.max(0.0, Math.min(1.0, hud.mpvController.abLoopB / dur))
                                : aRatio
                            visible: hud.mpvController.abLoopActive && dur > 0
                            x: aRatio * seekTrack.width
                            width: Math.max(2, (bRatio - aRatio) * seekTrack.width)
                            height: parent.height
                            radius: parent.radius
                            color: Theme.boostWarning
                            opacity: 0.9
                        }

                        // Point A marker
                        Rectangle {
                            readonly property real dur: hud.mpvController.duration
                            visible: dur > 0 && hud.mpvController.abLoopA >= 0
                            x: Math.max(0, Math.min(seekTrack.width - width, (hud.mpvController.abLoopA / dur) * seekTrack.width - 1))
                            y: -3
                            width: 3
                            height: seekTrack.height + 6
                            radius: 1.5
                            color: Theme.boostWarning
                        }

                        // Bookmark markers
                        Repeater {
                            model: hud.mpvController.duration > 0.0 ? hud.currentBookmarks : []

                            delegate: Rectangle {
                                required property var modelData
                                readonly property real ratio: Math.max(
                                    0.0,
                                    Math.min(1.0, modelData.position / hud.mpvController.duration))
                                x: ratio * seekTrack.width - 3
                                y: seekTrack.height / 2 - 3
                                width: 6
                                height: 6
                                radius: 3
                                color: Theme.badgeEmerald
                            }
                        }

                        // Chapter markers
                        Repeater {
                            model: hud.mpvController.duration > 0.0 ? hud.mpvController.chapters : []

                            delegate: Rectangle {
                                required property var modelData
                                readonly property real ratio: Math.max(
                                    0.0,
                                    Math.min(1.0, modelData.time / hud.mpvController.duration))
                                visible: ratio > 0.002 && ratio < 0.998
                                x: ratio * seekTrack.width - 1
                                y: -2
                                width: 2
                                height: seekTrack.height + 4
                                radius: 1
                                color: Theme.chapterTick
                            }
                        }
                    }

                    handle: Rectangle {
                        x: seekSlider.leftPadding + seekSlider.visualPosition * (seekSlider.availableWidth - width)
                        y: seekSlider.topPadding + seekSlider.availableHeight / 2 - height / 2
                        width: 12
                        height: 12
                        radius: 6
                        color: "#FFFFFF"
                        visible: seekSlider.enabled
                        scale: seekHoverArea.containsMouse || seekSlider.pressed ? 1.0 : 0.0
                        opacity: seekHoverArea.containsMouse || seekSlider.pressed ? 1.0 : 0.0

                        Behavior on scale { NumberAnimation { duration: Theme.animFast } }
                        Behavior on opacity { NumberAnimation { duration: Theme.animFast } }
                    }
                }

                MouseArea {
                    id: seekHoverArea
                    anchors.fill: parent
                    acceptedButtons: Qt.NoButton
                    hoverEnabled: true

                    property real hoverRatio: width > 0 ? Math.max(0.0, Math.min(1.0, mouseX / width)) : 0.0
                    property real hoverSeconds: hoverRatio * hud.mpvController.duration
                    property int bucketSeconds: Math.floor(hoverSeconds / 2.0) * 2
                    property string hoverChapter: hud.mpvController.chapterTitleAt(hoverSeconds)
                }

                Rectangle {
                    id: hoverPreviewCard
                    readonly property bool showThumb: hud.isLocalMedia && !hud.miniMode
                                                      && !hud.mpvController.isAudioOnly
                                                      && thumbImage.status === Image.Ready
                    visible: seekHoverArea.containsMouse && hud.mpvController.duration > 0.0
                    x: Math.max(0, Math.min(parent.width - width, seekHoverArea.mouseX - width / 2))
                    y: -height - 12
                    width: showThumb ? 218 : (hoverTimeLabel.implicitWidth + 20)
                    height: previewCol.implicitHeight + (showThumb ? 12 : 8)
                    radius: 10
                    color: Theme.popupGlass
                    border.color: Theme.borderSubtle
                    border.width: 1

                    ColumnLayout {
                        id: previewCol
                        anchors.centerIn: parent
                        width: parent.width - (hoverPreviewCard.showThumb ? 10 : 0)
                        spacing: 5

                        Image {
                            id: thumbImage
                            Layout.alignment: Qt.AlignHCenter
                            Layout.preferredWidth: 206
                            Layout.preferredHeight: status === Image.Ready ? Math.max(64, implicitHeight * (206 / Math.max(1, implicitWidth))) : 0
                            visible: hoverPreviewCard.showThumb
                            asynchronous: true
                            cache: false
                            fillMode: Image.PreserveAspectFit
                            source: (seekHoverArea.containsMouse && hud.isLocalMedia
                                     && !hud.miniMode && !hud.mpvController.isAudioOnly
                                     && hud.mpvController.duration > 0.0)
                                    ? ("image://thumbnails/" + seekHoverArea.bucketSeconds
                                       + "?path=" + encodeURIComponent(hud.mpvController.currentPath))
                                    : ""
                        }

                        Label {
                            id: hoverTimeLabel
                            Layout.alignment: Qt.AlignHCenter
                            Layout.maximumWidth: 206
                            elide: Text.ElideRight
                            text: seekHoverArea.hoverChapter.length > 0
                                  ? seekHoverArea.hoverChapter + "  •  " + hud.mpvController.formatSeconds(seekHoverArea.hoverSeconds)
                                  : hud.mpvController.formatSeconds(seekHoverArea.hoverSeconds)
                            color: Theme.textPrimary
                            font.pixelSize: 11
                            font.weight: Font.Medium
                        }
                    }
                }
            }

            // Pixel-centered 3-Zone Control Row (clamped to never overlap at narrow widths)
            Item {
                id: controlRow
                Layout.fillWidth: true
                Layout.preferredHeight: 42

                // Left Zone: Volume & Time
                RowLayout {
                    id: leftZone
                    anchors.left: parent.left
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: Theme.spaceXs

                    IconButton {
                        buttonSize: 32
                        iconSize: 17
                        iconName: {
                            if (hud.mpvController.muted || hud.mpvController.volume <= 0.5) return "volume-mute"
                            if (hud.mpvController.volume < 60.0) return "volume-low"
                            return "volume-high"
                        }
                        active: hud.mpvController.volume > 100.0 && !hud.mpvController.muted
                        activeColor: Theme.boostWarning
                        toolTipText: "Mute / Unmute (M) — " + Math.round(hud.mpvController.volume) + "%"
                        onClicked: hud.mpvController.toggleMute()
                    }

                    Slider {
                        id: volumeSlider
                        visible: hud.showVolumeSlider
                        Layout.preferredWidth: 78
                        focusPolicy: Qt.NoFocus
                        from: 0.0
                        to: 200.0
                        stepSize: 1.0

                        Binding {
                            target: volumeSlider
                            property: "value"
                            value: hud.mpvController.volume
                            when: !volumeSlider.pressed
                        }

                        onMoved: hud.mpvController.setVolume(value)

                        background: Rectangle {
                            x: volumeSlider.leftPadding
                            y: volumeSlider.topPadding + volumeSlider.availableHeight / 2 - height / 2
                            width: volumeSlider.availableWidth
                            height: 3
                            radius: 1.5
                            color: Theme.trackBackground

                            Rectangle {
                                width: volumeSlider.visualPosition * parent.width
                                height: parent.height
                                radius: 1.5
                                color: hud.mpvController.muted
                                       ? Theme.textSecondary
                                       : (hud.mpvController.volume > 100.0 ? Theme.boostWarning : Theme.accent)
                            }
                        }

                        handle: Rectangle {
                            x: volumeSlider.leftPadding + volumeSlider.visualPosition * (volumeSlider.availableWidth - width)
                            y: volumeSlider.topPadding + volumeSlider.availableHeight / 2 - height / 2
                            width: volumeSlider.hovered || volumeSlider.pressed ? 11 : 8
                            height: width
                            radius: width / 2
                            color: "#FFFFFF"
                        }
                    }

                    Label {
                        visible: hud.showVolumeSlider && (volumeSlider.hovered || volumeSlider.pressed || hud.mpvController.volume > 100.0)
                        text: hud.mpvController.muted ? "Mute" : Math.round(hud.mpvController.volume) + "%"
                        color: hud.mpvController.volume > 100.0 && !hud.mpvController.muted ? Theme.boostWarning : Theme.textSecondary
                        font.pixelSize: 11
                        font.family: "monospace"
                    }

                    Row {
                        Layout.leftMargin: Theme.spaceXs
                        spacing: 0

                        Label {
                            text: hud.mpvController.formattedPosition
                            color: Theme.textPrimary
                            font.pixelSize: 12
                            font.family: "monospace"
                        }
                        Label {
                            text: " / " + hud.mpvController.formattedDuration
                            color: Theme.textSecondary
                            font.pixelSize: 12
                            font.family: "monospace"
                        }
                    }
                }

                // Center Zone: Hero Transport Controls
                RowLayout {
                    id: centerZone
                    readonly property real minX: leftZone.implicitWidth + Theme.spaceSm
                    readonly property real maxX: Math.max(minX, controlRow.width - rightZone.implicitWidth - width - Theme.spaceSm)
                    x: Math.max(minX, Math.min(maxX, (controlRow.width - width) / 2))
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: hud.miniMode ? Theme.spaceXs : Theme.spaceSm

                    IconButton {
                        iconName: "prev"
                        buttonSize: hud.miniMode ? 30 : 34
                        iconSize: hud.miniMode ? 16 : 18
                        enabled: hud.playlistModel.count > 1
                        toolTipText: "Previous (PgUp)"
                        onClicked: hud.playlistModel.previous()
                    }

                    IconButton {
                        iconName: hud.mpvController.paused ? "play" : "pause"
                        buttonSize: hud.miniMode ? 34 : 40
                        iconSize: hud.miniMode ? 18 : 20
                        circular: true
                        accented: true
                        enabled: hud.mpvController.hasMedia || hud.canResumeLast
                        toolTipText: (!hud.mpvController.hasMedia && hud.canResumeLast)
                                     ? "Resume Last Watched (Space)"
                                     : "Play / Pause (Space)"
                        onClicked: hud.playOrResumeRequested()
                    }

                    IconButton {
                        iconName: "next"
                        buttonSize: hud.miniMode ? 30 : 34
                        iconSize: hud.miniMode ? 16 : 18
                        enabled: hud.playlistModel.count > 1
                        toolTipText: "Next (PgDn)"
                        onClicked: hud.playlistModel.next(false)
                    }
                }

                // Right Zone: Compact Pro Icon Cluster
                RowLayout {
                    id: rightZone
                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: 2

                    // Compact ghost speed pill
                    Button {
                        id: speedBtn
                        visible: !hud.miniMode
                        focusPolicy: Qt.NoFocus
                        implicitHeight: 30
                        implicitWidth: Math.max(36, speedLbl.implicitWidth + 14)

                        ToolTip.visible: hovered
                        ToolTip.delay: 420
                        ToolTip.text: "Playback Speed ([ / ] / Backspace)"
                        onClicked: speedPopup.visible ? speedPopup.close() : speedPopup.open()

                        contentItem: Label {
                            id: speedLbl
                            text: hud.mpvController.speed.toFixed(2).replace(/\.?0+$/, "") + "x"
                            color: Math.abs(hud.mpvController.speed - 1.0) > 0.01 ? Theme.accentHover : "#E2E8F0"
                            font.pixelSize: 12
                            font.weight: Font.DemiBold
                            horizontalAlignment: Text.AlignHCenter
                            verticalAlignment: Text.AlignVCenter
                        }

                        background: Rectangle {
                            radius: 9
                            color: Math.abs(hud.mpvController.speed - 1.0) > 0.01
                                   ? Theme.activePill
                                   : (speedBtn.hovered ? Theme.ghostHover : "transparent")
                            Behavior on color { ColorAnimation { duration: Theme.animFast } }
                        }

                        Popup {
                            id: speedPopup
                            x: parent.width / 2 - width / 2
                            y: -height - 12
                            width: 112
                            padding: 6
                            closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutsideParent

                            background: Rectangle {
                                radius: Theme.radiusControl
                                color: Theme.popupGlass
                                border.color: Theme.borderSubtle
                                border.width: 1
                            }

                            contentItem: ColumnLayout {
                                spacing: 2
                                Repeater {
                                    model: [0.5, 0.75, 1.0, 1.25, 1.5, 2.0, 3.0]
                                    delegate: MenuOptionItem {
                                        required property real modelData
                                        Layout.fillWidth: true
                                        text: modelData + "x"
                                        selected: Math.abs(hud.mpvController.speed - modelData) < 0.02
                                        onClicked: {
                                            hud.mpvController.setSpeed(modelData)
                                            speedPopup.close()
                                        }
                                    }
                                }
                            }
                        }
                    }

                    // Audio Tracks
                    IconButton {
                        visible: !hud.miniMode
                        iconName: "audio"
                        buttonSize: 32
                        iconSize: 17
                        enabled: hud.mpvController.hasMedia
                        toolTipText: "Audio Track (A)"
                        onClicked: audioPopup.visible ? audioPopup.close() : audioPopup.open()

                        Popup {
                            id: audioPopup
                            x: parent.width / 2 - width / 2
                            y: -height - 12
                            width: 240
                            padding: 6
                            closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutsideParent
                            onOpened: audioFlick.contentY = 0

                            background: Rectangle {
                                radius: Theme.radiusControl
                                color: Theme.popupGlass
                                border.color: Theme.borderSubtle
                                border.width: 1
                            }

                            contentItem: Flickable {
                                id: audioFlick
                                implicitWidth: audioPopup.availableWidth
                                implicitHeight: Math.min(audioTracksCol.implicitHeight, hud.maxPopupHeight)
                                contentWidth: width
                                contentHeight: audioTracksCol.implicitHeight
                                clip: true
                                boundsBehavior: Flickable.StopAtBounds
                                flickableDirection: Flickable.VerticalFlick

                                ScrollBar.vertical: ScrollBar {
                                    id: audioScrollBar
                                    policy: ScrollBar.AsNeeded
                                }

                                ColumnLayout {
                                    id: audioTracksCol
                                    width: audioFlick.width - (audioScrollBar.visible ? 10 : 0)
                                    spacing: 2
                                    Label {
                                        visible: hud.mpvController.audioTracks.length === 0
                                        Layout.fillWidth: true
                                        padding: 8
                                        text: "No audio tracks"
                                        color: Theme.textSecondary
                                        font.pixelSize: 12
                                    }
                                    Repeater {
                                        model: hud.mpvController.audioTracks
                                        delegate: MenuOptionItem {
                                            required property var modelData
                                            Layout.fillWidth: true
                                            text: modelData.title
                                            selected: hud.mpvController.activeAudioId === modelData.id
                                            onClicked: {
                                                hud.mpvController.setAudioTrack(modelData.id)
                                                audioPopup.close()
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }

                    // Subtitles
                    IconButton {
                        visible: !hud.miniMode
                        iconName: "subtitles"
                        buttonSize: 32
                        iconSize: 17
                        active: hud.mpvController.activeSubtitleId > 0
                        enabled: hud.mpvController.hasMedia
                        toolTipText: "Subtitles (S)"
                        onClicked: subPopup.visible ? subPopup.close() : subPopup.open()

                        Popup {
                            id: subPopup
                            x: parent.width / 2 - width / 2
                            y: -height - 12
                            width: 250
                            padding: 6
                            closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutsideParent
                            onOpened: subFlick.contentY = 0

                            background: Rectangle {
                                radius: Theme.radiusControl
                                color: Theme.popupGlass
                                border.color: Theme.borderSubtle
                                border.width: 1
                            }

                            contentItem: ColumnLayout {
                                spacing: 2

                                Flickable {
                                    id: subFlick
                                    Layout.fillWidth: true
                                    Layout.preferredHeight: Math.min(subTracksCol.implicitHeight, Math.max(110, hud.maxPopupHeight - 84))
                                    Layout.maximumHeight: Math.max(110, hud.maxPopupHeight - 84)
                                    contentWidth: width
                                    contentHeight: subTracksCol.implicitHeight
                                    clip: true
                                    boundsBehavior: Flickable.StopAtBounds
                                    flickableDirection: Flickable.VerticalFlick

                                    ScrollBar.vertical: ScrollBar {
                                        id: subScrollBar
                                        policy: ScrollBar.AsNeeded
                                    }

                                    ColumnLayout {
                                        id: subTracksCol
                                        width: subFlick.width - (subScrollBar.visible ? 10 : 0)
                                        spacing: 2

                                        MenuOptionItem {
                                            Layout.fillWidth: true
                                            text: "Off"
                                            selected: hud.mpvController.activeSubtitleId === 0
                                            onClicked: {
                                                hud.mpvController.setSubtitleTrack(0)
                                                subPopup.close()
                                            }
                                        }

                                        Repeater {
                                            model: hud.mpvController.subtitleTracks
                                            delegate: MenuOptionItem {
                                                required property var modelData
                                                Layout.fillWidth: true
                                                text: modelData.title
                                                selected: hud.mpvController.activeSubtitleId === modelData.id
                                                onClicked: {
                                                    hud.mpvController.setSubtitleTrack(modelData.id)
                                                    subPopup.close()
                                                }
                                            }
                                        }
                                    }
                                }

                                Rectangle {
                                    Layout.fillWidth: true
                                    Layout.topMargin: 2
                                    Layout.bottomMargin: 2
                                    height: 1
                                    color: Theme.borderSubtle
                                }

                                MenuOptionItem {
                                    Layout.fillWidth: true
                                    text: "Load External Subtitle…"
                                    onClicked: {
                                        subPopup.close()
                                        hud.openSubtitleRequested()
                                    }
                                }

                                MenuOptionItem {
                                    Layout.fillWidth: true
                                    text: "Search Online Subtitles…"
                                    onClicked: {
                                        subPopup.close()
                                        hud.openOnlineSubtitlesRequested()
                                    }
                                }
                            }
                        }
                    }

                    // A-B Loop
                    IconButton {
                        visible: hud.showSecondaryIcons
                        iconName: "loop"
                        buttonSize: 32
                        iconSize: 17
                        active: hud.mpvController.abLoopA >= 0
                        activeColor: Theme.boostWarning
                        enabled: hud.mpvController.hasMedia
                        toolTipText: hud.mpvController.abLoopActive
                                     ? "Clear A–B Loop (R)"
                                     : (hud.mpvController.abLoopA >= 0 ? "Set Loop Point B (R)" : "Set Loop Point A (R)")
                        onClicked: hud.abLoopCycleRequested()
                    }

                    // Contextual Lossless Clip Trimmer (appears when A-B loop is set on local files)
                    IconButton {
                        visible: hud.showSecondaryIcons && hud.isLocalMedia && hud.mpvController.abLoopActive
                        iconName: "scissors"
                        buttonSize: 32
                        iconSize: 17
                        active: true
                        activeColor: Theme.boostWarning
                        toolTipText: "Creator Export Studio (Ctrl+E)"
                        onClicked: hud.openClipTrimmerRequested()
                    }

                    // Bookmarks
                    IconButton {
                        visible: hud.showSecondaryIcons
                        iconName: "bookmark"
                        buttonSize: 32
                        iconSize: 17
                        badgeDot: hud.currentBookmarks.length > 0
                        enabled: hud.mpvController.hasMedia
                        toolTipText: "Bookmarks (B to add)"
                        onClicked: bmkPopup.visible ? bmkPopup.close() : bmkPopup.open()

                        Popup {
                            id: bmkPopup
                            x: parent.width / 2 - width / 2
                            y: -height - 12
                            width: 260
                            padding: 6
                            closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutsideParent

                            background: Rectangle {
                                radius: Theme.radiusControl
                                color: Theme.popupGlass
                                border.color: Theme.borderSubtle
                                border.width: 1
                            }

                            contentItem: ColumnLayout {
                                spacing: 2

                                MenuOptionItem {
                                    Layout.fillWidth: true
                                    text: "+ Add Bookmark Here (B)"
                                    onClicked: {
                                        bmkPopup.close()
                                        hud.addBookmarkRequested()
                                    }
                                }

                                Rectangle {
                                    Layout.fillWidth: true
                                    Layout.topMargin: 2
                                    Layout.bottomMargin: 2
                                    height: 1
                                    color: Theme.borderSubtle
                                    visible: hud.currentBookmarks.length > 0
                                }

                                Repeater {
                                    model: hud.currentBookmarks
                                    delegate: RowLayout {
                                        required property var modelData
                                        Layout.fillWidth: true
                                        spacing: 4

                                        MenuOptionItem {
                                            Layout.fillWidth: true
                                            text: modelData.formattedPosition + " — " + modelData.label
                                            onClicked: {
                                                hud.mpvController.seekAbsolute(modelData.position)
                                                bmkPopup.close()
                                            }
                                        }

                                        IconButton {
                                            iconName: "close"
                                            buttonSize: 24
                                            iconSize: 13
                                            dangerHover: true
                                            onClicked: hud.historyStore.removeBookmark(
                                                           modelData.id,
                                                           hud.mpvController.currentPath)
                                        }
                                    }
                                }
                            }
                        }
                    }

                    // Pro Studio (Video / Audio / Dual Subtitles)
                    IconButton {
                        visible: !hud.miniMode
                        iconName: "sliders"
                        buttonSize: 32
                        iconSize: 17
                        active: hud.studioOpen
                        toolTipText: "Pro Studio: Video / Audio / Subtitles (E)"
                        onClicked: hud.toggleStudioRequested()
                    }

                    // Live Stats HUD
                    IconButton {
                        visible: hud.showSecondaryIcons
                        iconName: "stats"
                        buttonSize: 32
                        iconSize: 17
                        active: hud.statsOpen
                        toolTipText: "Live Stats HUD (Tab)"
                        onClicked: hud.toggleStatsRequested()
                    }

                    // Playlist Drawer
                    IconButton {
                        visible: !hud.miniMode
                        iconName: "playlist"
                        buttonSize: 32
                        iconSize: 17
                        active: hud.playlistOpen
                        badgeText: hud.playlistModel.count > 0 ? String(hud.playlistModel.count) : ""
                        toolTipText: "Playlist Drawer (L)"
                        onClicked: hud.togglePlaylistRequested()
                    }

                    // Open menu
                    IconButton {
                        visible: !hud.miniMode
                        iconName: "folder-open"
                        buttonSize: 32
                        iconSize: 17
                        toolTipText: "Open File, Folder, or URL"
                        onClicked: openPopup.visible ? openPopup.close() : openPopup.open()

                        Popup {
                            id: openPopup
                            x: parent.width - width
                            y: -height - 12
                            width: 205
                            padding: 6
                            closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutsideParent
                            onOpened: openFlick.contentY = 0

                            background: Rectangle {
                                radius: Theme.radiusControl
                                color: Theme.popupGlass
                                border.color: Theme.borderSubtle
                                border.width: 1
                            }

                            contentItem: Flickable {
                                id: openFlick
                                implicitWidth: openPopup.availableWidth
                                implicitHeight: Math.min(openMenuCol.implicitHeight, hud.maxPopupHeight)
                                contentWidth: width
                                contentHeight: openMenuCol.implicitHeight
                                clip: true
                                boundsBehavior: Flickable.StopAtBounds
                                flickableDirection: Flickable.VerticalFlick

                                ScrollBar.vertical: ScrollBar {
                                    id: openScrollBar
                                    policy: ScrollBar.AsNeeded
                                }

                                ColumnLayout {
                                    id: openMenuCol
                                    width: openFlick.width - (openScrollBar.visible ? 10 : 0)
                                    spacing: 2
                                    MenuOptionItem {
                                        Layout.fillWidth: true
                                        text: "Open File… (Ctrl+O)"
                                        onClicked: {
                                            openPopup.close()
                                            hud.openFileRequested()
                                        }
                                    }
                                    MenuOptionItem {
                                        Layout.fillWidth: true
                                        text: "Open Folder… (Ctrl+Shift+O)"
                                        onClicked: {
                                            openPopup.close()
                                            hud.openFolderRequested()
                                        }
                                    }
                                    MenuOptionItem {
                                        Layout.fillWidth: true
                                        text: "Open DVD / Blu-ray Folder…"
                                        onClicked: {
                                            openPopup.close()
                                            hud.openDiscRequested()
                                        }
                                    }
                                    MenuOptionItem {
                                        Layout.fillWidth: true
                                        text: "Open URL… (Ctrl+U)"
                                        onClicked: {
                                            openPopup.close()
                                            hud.openUrlRequested()
                                        }
                                    }

                                    MenuOptionItem {
                                        Layout.fillWidth: true
                                        enabled: hud.mpvController.hasMedia
                                        text: "Media Info & Properties… (Ctrl+I)"
                                        onClicked: {
                                            openPopup.close()
                                            hud.openMediaInfoRequested()
                                        }
                                    }

                                    Rectangle {
                                        Layout.fillWidth: true
                                        Layout.topMargin: 2
                                        Layout.bottomMargin: 2
                                        height: 1
                                        color: Theme.borderSubtle
                                    }

                                    MenuOptionItem {
                                        Layout.fillWidth: true
                                        enabled: hud.mpvController.hasMedia && !hud.mpvController.isAudioOnly
                                        text: "Take Screenshot (Ctrl+S)"
                                        onClicked: {
                                            openPopup.close()
                                            hud.takeScreenshotRequested()
                                        }
                                    }

                                    MenuOptionItem {
                                        Layout.fillWidth: true
                                        enabled: hud.mpvController.hasMedia && hud.isLocalMedia
                                        text: "Creator Export Studio… (Ctrl+E)"
                                        onClicked: {
                                            openPopup.close()
                                            hud.openClipTrimmerRequested()
                                        }
                                    }

                                    MenuOptionItem {
                                        Layout.fillWidth: true
                                        enabled: hud.mpvController.hasMedia
                                        text: "Online Subtitles… (Ctrl+Shift+S)"
                                        onClicked: {
                                            openPopup.close()
                                            hud.openOnlineSubtitlesRequested()
                                        }
                                    }

                                    MenuOptionItem {
                                        Layout.fillWidth: true
                                        visible: !hud.showSecondaryIcons
                                        enabled: hud.mpvController.hasMedia
                                        text: "Cycle A–B Loop (R)"
                                        onClicked: {
                                            openPopup.close()
                                            hud.abLoopCycleRequested()
                                        }
                                    }

                                    MenuOptionItem {
                                        Layout.fillWidth: true
                                        visible: !hud.showSecondaryIcons
                                        enabled: hud.mpvController.hasMedia
                                        text: "Add Bookmark (B)"
                                        onClicked: {
                                            openPopup.close()
                                            hud.addBookmarkRequested()
                                        }
                                    }

                                    MenuOptionItem {
                                        Layout.fillWidth: true
                                        visible: !hud.showSecondaryIcons
                                        text: "Live Stats HUD (Tab)"
                                        onClicked: {
                                            openPopup.close()
                                            hud.toggleStatsRequested()
                                        }
                                    }

                                    MenuOptionItem {
                                        Layout.fillWidth: true
                                        enabled: hud.mpvController.hasMedia
                                        text: "Media Info & Properties… (Ctrl+I)"
                                        onClicked: {
                                            openPopup.close()
                                            hud.openMediaInfoRequested()
                                        }
                                    }

                                    Rectangle {
                                        Layout.fillWidth: true
                                        Layout.topMargin: 2
                                        Layout.bottomMargin: 2
                                        height: 1
                                        color: Theme.borderSubtle
                                    }

                                    MenuOptionItem {
                                        Layout.fillWidth: true
                                        text: "Preferences & Hotkeys… (Ctrl+,)"
                                        onClicked: {
                                            openPopup.close()
                                            hud.openPreferencesRequested()
                                        }
                                    }
                                }
                            }
                        }
                    }

                    // Fullscreen / Expand
                    IconButton {
                        iconName: hud.miniMode ? "maximize" : (hud.isFullscreen ? "fullscreen-exit" : "fullscreen")
                        buttonSize: hud.miniMode ? 30 : 32
                        iconSize: hud.miniMode ? 16 : 17
                        toolTipText: hud.miniMode ? "Expand (Ctrl+M)" : (hud.isFullscreen ? "Exit Fullscreen (F)" : "Fullscreen (F)")
                        onClicked: hud.miniMode ? hud.exitMiniModeRequested() : hud.toggleFullscreenRequested()
                    }
                }
            }
        }
    }

    component MenuOptionItem: Button {
        id: opt
        property bool selected: false

        focusPolicy: Qt.NoFocus
        implicitHeight: 30

        contentItem: Label {
            text: opt.text
            color: opt.selected ? Theme.accentHover : Theme.textPrimary
            font.pixelSize: 12
            font.weight: opt.selected ? Font.DemiBold : Font.Normal
            elide: Text.ElideRight
            verticalAlignment: Text.AlignVCenter
            leftPadding: 8
            rightPadding: 8
        }

        background: Rectangle {
            radius: 6
            color: opt.selected
                   ? Theme.activePill
                   : (opt.hovered ? Theme.ghostHover : "transparent")
        }
    }
}
