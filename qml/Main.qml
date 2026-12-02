import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import SourceMediaPlayer

ApplicationWindow {
    id: root

    required property MpvController mpvController

    property bool hudActive: true
    property bool isFullscreen: visibility === Window.FullScreen
    property string toastText: ""
    property bool toastError: false

    width: 1280
    height: 720
    minimumWidth: 640
    minimumHeight: 360
    visible: true
    color: Theme.background
    title: mpvController.hasMedia && mpvController.mediaTitle.length > 0
           ? mpvController.mediaTitle + " — SourceMediaPlayer"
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

    function toggleFullscreen() {
        if (root.isFullscreen) {
            root.showNormal()
        } else {
            root.showFullScreen()
        }
        root.revealHud()
    }

    Connections {
        target: root.mpvController

        function onPausedChanged() {
            root.revealHud()
        }

        function onHasMediaChanged() {
            root.revealHud()
        }

        function onPlaybackError(message) {
            root.showToast(message, true)
        }
    }

    Timer {
        id: hudHideTimer
        interval: 2500
        onTriggered: {
            if (root.mpvController.hasMedia
                && !root.mpvController.paused
                && !hudHoverHandler.hovered
                && !seekSlider.pressed
                && !volumeSlider.pressed) {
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
        title: "Open Media File"
        nameFilters: [
            "Media files (*.mp4 *.mkv *.avi *.webm *.mov *.ts *.m4v *.flv *.wmv *.mp3 *.flac *.wav *.ogg *.opus *.m4a *.aac)",
            "All files (*)"
        ]
        onAccepted: root.mpvController.openMedia(selectedFile.toString())
    }

    // Keyboard shortcuts
    Shortcut {
        sequence: "Space"
        onActivated: {
            if (root.mpvController.hasMedia) {
                root.mpvController.togglePlayPause()
                root.showToast(root.mpvController.paused ? "Paused" : "Playing", false)
            }
        }
    }
    Shortcut {
        sequence: "Left"
        onActivated: root.mpvController.seekRelative(-5)
    }
    Shortcut {
        sequence: "Right"
        onActivated: root.mpvController.seekRelative(5)
    }
    Shortcut {
        sequence: "Shift+Left"
        onActivated: root.mpvController.seekRelative(-30)
    }
    Shortcut {
        sequence: "Shift+Right"
        onActivated: root.mpvController.seekRelative(30)
    }
    Shortcut {
        sequence: "Up"
        onActivated: {
            root.mpvController.adjustVolume(5)
            root.showToast("Volume " + Math.round(root.mpvController.volume) + "%", false)
        }
    }
    Shortcut {
        sequence: "Down"
        onActivated: {
            root.mpvController.adjustVolume(-5)
            root.showToast("Volume " + Math.round(root.mpvController.volume) + "%", false)
        }
    }
    Shortcut {
        sequence: "M"
        onActivated: {
            root.mpvController.toggleMute()
            root.showToast(root.mpvController.muted ? "Muted" : "Unmuted", false)
        }
    }
    Shortcut {
        sequence: "F"
        onActivated: root.toggleFullscreen()
    }
    Shortcut {
        sequence: "Escape"
        onActivated: {
            if (root.isFullscreen) {
                root.showNormal()
            }
        }
    }
    Shortcut {
        sequences: ["O", StandardKey.Open]
        onActivated: openFileDialog.open()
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
        acceptedButtons: Qt.LeftButton
        cursorShape: root.hudActive || !root.mpvController.hasMedia ? Qt.ArrowCursor : Qt.BlankCursor

        onPositionChanged: root.revealHud()

        onClicked: {
            root.revealHud()
            if (root.mpvController.hasMedia) {
                singleClickTimer.restart()
            }
        }

        onDoubleClicked: {
            singleClickTimer.stop()
            root.toggleFullscreen()
        }

        onWheel: wheel => {
            const delta = wheel.angleDelta.y > 0 ? 5 : -5
            root.mpvController.adjustVolume(delta)
            root.showToast("Volume " + Math.round(root.mpvController.volume) + "%", false)
            root.revealHud()
        }
    }

    // Drag-and-drop overlay
    DropArea {
        anchors.fill: parent
        onEntered: drag => {
            if (drag.hasUrls) {
                drag.acceptProposedAction()
            }
        }
        onDropped: drop => {
            if (drop.hasUrls && drop.urls.length > 0) {
                root.mpvController.openMedia(drop.urls[0].toString())
            }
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
                text: "Drop media to play"
                color: Theme.textPrimary
                font.pixelSize: 20
                font.weight: Font.DemiBold
            }
        }
    }

    // Empty-state welcome card
    Rectangle {
        anchors.centerIn: parent
        width: Math.min(440, root.width - Theme.spaceXl * 2)
        implicitHeight: welcomeColumn.implicitHeight + Theme.spaceXl * 2
        radius: Theme.radiusCard
        color: Theme.surfaceGlass
        border.color: Theme.borderSubtle
        border.width: 1
        visible: !root.mpvController.hasMedia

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
                text: "Drop any video or audio file anywhere, or open media to begin."
                color: Theme.textSecondary
                font.pixelSize: 14
            }

            Button {
                Layout.alignment: Qt.AlignHCenter
                Layout.topMargin: Theme.spaceSm
                focusPolicy: Qt.NoFocus
                text: "Open File…"
                onClicked: openFileDialog.open()

                contentItem: Label {
                    text: parent.text
                    color: Theme.textPrimary
                    font.pixelSize: 14
                    font.weight: Font.DemiBold
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                    leftPadding: 14
                    rightPadding: 14
                    topPadding: 6
                    bottomPadding: 6
                }

                background: Rectangle {
                    implicitHeight: 40
                    radius: Theme.radiusControl
                    color: parent.hovered ? Theme.accentHover : Theme.accent
                    Behavior on color { ColorAnimation { duration: Theme.animFast } }
                }
            }

            Label {
                Layout.alignment: Qt.AlignHCenter
                Layout.topMargin: Theme.spaceXs
                text: "Space: Play/Pause  •  Arrows: Seek/Volume  •  F: Fullscreen  •  O: Open"
                color: Theme.textSecondary
                font.pixelSize: 11
            }
        }
    }

    // Top-center toast notification
    Rectangle {
        id: toastBanner
        anchors.top: parent.top
        anchors.topMargin: Theme.spaceXl
        anchors.horizontalCenter: parent.horizontalCenter
        width: Math.min(toastLabel.implicitWidth + Theme.spaceXl * 1.5, root.width - 48)
        height: 36
        radius: 18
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
            font.pixelSize: 13
            font.weight: Font.Medium
        }
    }

    // Floating auto-hiding translucent bottom HUD pill
    Rectangle {
        id: bottomHud
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.leftMargin: Theme.spaceLg
        anchors.rightMargin: Theme.spaceLg
        anchors.bottomMargin: Theme.spaceLg
        height: 92
        radius: Theme.radiusPill
        color: Theme.surfaceGlass
        border.color: Theme.borderSubtle
        border.width: 1
        opacity: root.hudActive || !root.mpvController.hasMedia ? 1.0 : 0.0
        visible: opacity > 0.01

        Behavior on opacity { NumberAnimation { duration: Theme.animNormal } }

        HoverHandler {
            id: hudHoverHandler
            onHoveredChanged: {
                if (hovered) {
                    hudHideTimer.stop()
                } else {
                    root.revealHud()
                }
            }
        }

        ColumnLayout {
            anchors.fill: parent
            anchors.leftMargin: Theme.spaceLg
            anchors.rightMargin: Theme.spaceLg
            anchors.topMargin: Theme.spaceSm
            anchors.bottomMargin: Theme.spaceSm
            spacing: 4

            // Precision seekbar row
            Item {
                Layout.fillWidth: true
                Layout.preferredHeight: 28

                Slider {
                    id: seekSlider
                    anchors.fill: parent
                    focusPolicy: Qt.NoFocus
                    enabled: root.mpvController.duration > 0.0
                    from: 0.0
                    to: Math.max(1.0, root.mpvController.duration)

                    Binding {
                        target: seekSlider
                        property: "value"
                        value: root.mpvController.position
                        when: !seekSlider.pressed
                    }

                    onMoved: root.mpvController.seekAbsolute(value)

                    background: Rectangle {
                        x: seekSlider.leftPadding
                        y: seekSlider.topPadding + seekSlider.availableHeight / 2 - height / 2
                        width: seekSlider.availableWidth
                        height: seekHoverArea.containsMouse || seekSlider.pressed ? 6 : 4
                        radius: height / 2
                        color: Theme.trackBackground

                        Behavior on height { NumberAnimation { duration: Theme.animFast } }

                        Rectangle {
                            width: seekSlider.visualPosition * parent.width
                            height: parent.height
                            radius: parent.radius
                            color: Theme.accent
                        }
                    }

                    handle: Rectangle {
                        x: seekSlider.leftPadding + seekSlider.visualPosition * (seekSlider.availableWidth - width)
                        y: seekSlider.topPadding + seekSlider.availableHeight / 2 - height / 2
                        width: seekHoverArea.containsMouse || seekSlider.pressed ? 14 : 10
                        height: width
                        radius: width / 2
                        color: Theme.textPrimary
                        visible: seekSlider.enabled

                        Behavior on width { NumberAnimation { duration: Theme.animFast } }
                    }
                }

                MouseArea {
                    id: seekHoverArea
                    anchors.fill: parent
                    acceptedButtons: Qt.NoButton
                    hoverEnabled: true

                    property real hoverRatio: width > 0 ? Math.max(0.0, Math.min(1.0, mouseX / width)) : 0.0
                    property real hoverSeconds: hoverRatio * root.mpvController.duration
                }

                // Hover timestamp tooltip
                Rectangle {
                    visible: seekHoverArea.containsMouse && root.mpvController.duration > 0.0
                    x: Math.max(0, Math.min(parent.width - width, seekHoverArea.mouseX - width / 2))
                    y: -32
                    width: hoverTimeLabel.implicitWidth + 16
                    height: 24
                    radius: 6
                    color: Theme.surfaceElevated
                    border.color: Theme.borderSubtle
                    border.width: 1

                    Label {
                        id: hoverTimeLabel
                        anchors.centerIn: parent
                        text: root.mpvController.formatSeconds(seekHoverArea.hoverSeconds)
                        color: Theme.textPrimary
                        font.pixelSize: 11
                        font.family: "monospace"
                    }
                }
            }

            // Transport & volume controls row
            RowLayout {
                Layout.fillWidth: true
                spacing: Theme.spaceSm

                // Play / Pause button
                HudButton {
                    text: root.mpvController.paused ? "Play" : "Pause"
                    accented: true
                    enabled: root.mpvController.hasMedia
                    onClicked: root.mpvController.togglePlayPause()
                }

                // Stop button
                HudButton {
                    text: "Stop"
                    enabled: root.mpvController.hasMedia
                    onClicked: root.mpvController.stop()
                }

                // Timestamp label
                Label {
                    Layout.leftMargin: Theme.spaceXs
                    text: root.mpvController.formattedPosition + " / " + root.mpvController.formattedDuration
                    color: Theme.textPrimary
                    font.pixelSize: 12
                    font.family: "monospace"
                }

                Item { Layout.fillWidth: true }

                // Open File button
                HudButton {
                    text: "Open"
                    onClicked: openFileDialog.open()
                }

                // Mute button
                HudButton {
                    text: root.mpvController.muted ? "Muted" : Math.round(root.mpvController.volume) + "%"
                    onClicked: root.mpvController.toggleMute()
                }

                // Volume slider (0 - 200%)
                Slider {
                    id: volumeSlider
                    Layout.preferredWidth: 110
                    focusPolicy: Qt.NoFocus
                    from: 0.0
                    to: 200.0
                    stepSize: 1.0

                    Binding {
                        target: volumeSlider
                        property: "value"
                        value: root.mpvController.volume
                        when: !volumeSlider.pressed
                    }

                    onMoved: root.mpvController.setVolume(value)

                    background: Rectangle {
                        x: volumeSlider.leftPadding
                        y: volumeSlider.topPadding + volumeSlider.availableHeight / 2 - height / 2
                        width: volumeSlider.availableWidth
                        height: 4
                        radius: 2
                        color: Theme.trackBackground

                        Rectangle {
                            width: volumeSlider.visualPosition * parent.width
                            height: parent.height
                            radius: 2
                            color: root.mpvController.muted
                                   ? Theme.textSecondary
                                   : (root.mpvController.volume > 100.0 ? Theme.boostWarning : Theme.accent)
                        }
                    }

                    handle: Rectangle {
                        x: volumeSlider.leftPadding + volumeSlider.visualPosition * (volumeSlider.availableWidth - width)
                        y: volumeSlider.topPadding + volumeSlider.availableHeight / 2 - height / 2
                        width: 12
                        height: 12
                        radius: 6
                        color: Theme.textPrimary
                    }
                }

                // Fullscreen toggle
                HudButton {
                    text: root.isFullscreen ? "Exit FS" : "Fullscreen"
                    onClicked: root.toggleFullscreen()
                }
            }
        }
    }

    component HudButton: Button {
        id: btn
        property bool accented: false

        focusPolicy: Qt.NoFocus
        implicitHeight: 32
        implicitWidth: Math.max(58, btnLabel.implicitWidth + 20)

        contentItem: Label {
            id: btnLabel
            text: btn.text
            color: btn.enabled ? Theme.textPrimary : Theme.textSecondary
            font.pixelSize: 12
            font.weight: Font.Medium
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
        }

        background: Rectangle {
            radius: Theme.radiusControl
            color: {
                if (!btn.enabled) return "#14FFFFFF"
                if (btn.accented) return btn.hovered ? Theme.accentHover : Theme.accent
                return btn.hovered ? Theme.surfaceHover : "#18FFFFFF"
            }
            Behavior on color { ColorAnimation { duration: Theme.animFast } }
        }
    }
}
