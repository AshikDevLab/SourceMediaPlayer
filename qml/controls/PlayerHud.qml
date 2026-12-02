import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import SourceMediaPlayer

Rectangle {
    id: hud

    required property MpvController mpvController
    required property PlaylistModel playlistModel
    required property bool playlistOpen
    required property bool miniMode
    required property bool isFullscreen

    readonly property bool interacting: hudHoverHandler.hovered
        || seekSlider.pressed
        || volumeSlider.pressed
        || speedPopup.visible
        || audioPopup.visible
        || subPopup.visible
        || openPopup.visible

    signal openFileRequested()
    signal openFolderRequested()
    signal openUrlRequested()
    signal openSubtitleRequested()
    signal togglePlaylistRequested()
    signal toggleFullscreenRequested()
    signal exitMiniModeRequested()
    signal hoverActivity()

    implicitHeight: miniMode ? 76 : 92
    radius: Theme.radiusPill
    color: Theme.surfaceGlass
    border.color: Theme.borderSubtle
    border.width: 1

    HoverHandler {
        id: hudHoverHandler
        onHoveredChanged: hud.hoverActivity()
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.leftMargin: Theme.spaceLg
        anchors.rightMargin: Theme.spaceLg
        anchors.topMargin: Theme.spaceSm
        anchors.bottomMargin: Theme.spaceSm
        spacing: 4

        // Precision seekbar with chapter markers & hover tooltip
        Item {
            Layout.fillWidth: true
            Layout.preferredHeight: 26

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
                property real hoverSeconds: hoverRatio * hud.mpvController.duration
                property string hoverChapter: hud.mpvController.chapterTitleAt(hoverSeconds)
            }

            Rectangle {
                visible: seekHoverArea.containsMouse && hud.mpvController.duration > 0.0
                x: Math.max(0, Math.min(parent.width - width, seekHoverArea.mouseX - width / 2))
                y: -34
                width: hoverTimeLabel.implicitWidth + 18
                height: 26
                radius: 7
                color: Theme.popupGlass
                border.color: Theme.borderSubtle
                border.width: 1

                Label {
                    id: hoverTimeLabel
                    anchors.centerIn: parent
                    text: seekHoverArea.hoverChapter.length > 0
                          ? seekHoverArea.hoverChapter + "  •  " + hud.mpvController.formatSeconds(seekHoverArea.hoverSeconds)
                          : hud.mpvController.formatSeconds(seekHoverArea.hoverSeconds)
                    color: Theme.textPrimary
                    font.pixelSize: 11
                }
            }
        }

        // Transport & Pro Controls Row
        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.spaceXs

            HudButton {
                text: "Prev"
                compact: hud.miniMode
                enabled: hud.playlistModel.count > 1
                toolTipText: "Previous Item (PgUp)"
                onClicked: hud.playlistModel.previous()
            }

            HudButton {
                text: hud.mpvController.paused ? "Play" : "Pause"
                accented: true
                compact: hud.miniMode
                enabled: hud.mpvController.hasMedia
                toolTipText: "Play / Pause (Space)"
                onClicked: hud.mpvController.togglePlayPause()
            }

            HudButton {
                text: "Next"
                compact: hud.miniMode
                enabled: hud.playlistModel.count > 1
                toolTipText: "Next Item (PgDn)"
                onClicked: hud.playlistModel.next(false)
            }

            HudButton {
                visible: !hud.miniMode
                text: "Stop"
                enabled: hud.mpvController.hasMedia
                toolTipText: "Stop"
                onClicked: hud.mpvController.stop()
            }

            Label {
                Layout.leftMargin: Theme.spaceXs
                text: hud.mpvController.formattedPosition + " / " + hud.mpvController.formattedDuration
                color: Theme.textPrimary
                font.pixelSize: 12
                font.family: "monospace"
            }

            Item { Layout.fillWidth: true }

            // Speed menu
            HudButton {
                id: speedBtn
                visible: !hud.miniMode
                text: hud.mpvController.speed.toFixed(2).replace(/\.?0+$/, "") + "x"
                active: Math.abs(hud.mpvController.speed - 1.0) > 0.01
                toolTipText: "Playback Speed ([ / ] / Backspace)"
                onClicked: speedPopup.visible ? speedPopup.close() : speedPopup.open()

                Popup {
                    id: speedPopup
                    x: parent.width / 2 - width / 2
                    y: -height - 10
                    width: 120
                    padding: 6
                    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutsideParent

                    background: Rectangle {
                        radius: Theme.radiusControl
                        color: Theme.popupGlass
                        border.color: Theme.borderSubtle
                        border.width: 1
                    }

                    contentItem: ColumnLayout {
                        spacing: 3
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

            // Audio tracks menu
            HudButton {
                id: audioBtn
                visible: !hud.miniMode
                text: "Audio"
                enabled: hud.mpvController.hasMedia
                toolTipText: "Audio Track (A)"
                onClicked: audioPopup.visible ? audioPopup.close() : audioPopup.open()

                Popup {
                    id: audioPopup
                    x: parent.width / 2 - width / 2
                    y: -height - 10
                    width: 240
                    padding: 6
                    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutsideParent

                    background: Rectangle {
                        radius: Theme.radiusControl
                        color: Theme.popupGlass
                        border.color: Theme.borderSubtle
                        border.width: 1
                    }

                    contentItem: ColumnLayout {
                        spacing: 3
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

            // Subtitle tracks menu
            HudButton {
                id: subBtn
                visible: !hud.miniMode
                text: "Sub"
                active: hud.mpvController.activeSubtitleId > 0
                enabled: hud.mpvController.hasMedia
                toolTipText: "Subtitles (S)"
                onClicked: subPopup.visible ? subPopup.close() : subPopup.open()

                Popup {
                    id: subPopup
                    x: parent.width / 2 - width / 2
                    y: -height - 10
                    width: 250
                    padding: 6
                    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutsideParent

                    background: Rectangle {
                        radius: Theme.radiusControl
                        color: Theme.popupGlass
                        border.color: Theme.borderSubtle
                        border.width: 1
                    }

                    contentItem: ColumnLayout {
                        spacing: 3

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
                            selected: false
                            onClicked: {
                                subPopup.close()
                                hud.openSubtitleRequested()
                            }
                        }
                    }
                }
            }

            // Open menu (File / Folder / URL)
            HudButton {
                id: openBtn
                visible: !hud.miniMode
                text: "Open"
                toolTipText: "Open File, Folder, or URL"
                onClicked: openPopup.visible ? openPopup.close() : openPopup.open()

                Popup {
                    id: openPopup
                    x: parent.width / 2 - width / 2
                    y: -height - 10
                    width: 190
                    padding: 6
                    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutsideParent

                    background: Rectangle {
                        radius: Theme.radiusControl
                        color: Theme.popupGlass
                        border.color: Theme.borderSubtle
                        border.width: 1
                    }

                    contentItem: ColumnLayout {
                        spacing: 3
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
                            text: "Open URL… (Ctrl+U)"
                            onClicked: {
                                openPopup.close()
                                hud.openUrlRequested()
                            }
                        }
                    }
                }
            }

            // Mute + Volume
            HudButton {
                text: hud.mpvController.muted ? "Muted" : Math.round(hud.mpvController.volume) + "%"
                compact: hud.miniMode
                toolTipText: "Toggle Mute (M)"
                onClicked: hud.mpvController.toggleMute()
            }

            Slider {
                id: volumeSlider
                visible: !hud.miniMode
                Layout.preferredWidth: 96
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
                    height: 4
                    radius: 2
                    color: Theme.trackBackground

                    Rectangle {
                        width: volumeSlider.visualPosition * parent.width
                        height: parent.height
                        radius: 2
                        color: hud.mpvController.muted
                               ? Theme.textSecondary
                               : (hud.mpvController.volume > 100.0 ? Theme.boostWarning : Theme.accent)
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

            HudButton {
                visible: !hud.miniMode
                text: "List (" + hud.playlistModel.count + ")"
                active: hud.playlistOpen
                toolTipText: "Toggle Playlist Drawer (L)"
                onClicked: hud.togglePlaylistRequested()
            }

            HudButton {
                text: hud.miniMode ? "Expand" : (hud.isFullscreen ? "Exit FS" : "FS")
                compact: hud.miniMode
                toolTipText: hud.miniMode ? "Exit Mini-Player (Ctrl+M)" : "Fullscreen (F)"
                onClicked: hud.miniMode ? hud.exitMiniModeRequested() : hud.toggleFullscreenRequested()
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
                   : (opt.hovered ? Theme.surfaceHover : "transparent")
        }
    }
}
