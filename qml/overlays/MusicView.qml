import QtQuick
import QtQuick.Controls
import QtQuick.Effects
import QtQuick.Layouts
import SourceMediaPlayer

Item {
    id: musicView

    required property MpvController mpvController
    required property bool miniMode

    signal openEqualizerRequested()

    readonly property bool isLocalMedia: mpvController.currentPath.length > 0
        && !mpvController.currentPath.startsWith("http")
        && !mpvController.currentPath.startsWith("rtsp")
        && !mpvController.currentPath.startsWith("rtmp")

    readonly property string albumArtUrl: (mpvController.isAudioOnly && isLocalMedia)
        ? ("image://albumart/cover?path=" + encodeURIComponent(mpvController.currentPath))
        : ""

    readonly property bool hasArt: coverArt.status === Image.Ready

    property int animTick: 0

    opacity: (mpvController.hasMedia && mpvController.isAudioOnly) ? 1.0 : 0.0
    visible: opacity > 0.01

    Behavior on opacity { NumberAnimation { duration: Theme.animNormal } }

    Timer {
        interval: 110
        repeat: true
        running: musicView.visible && !musicView.mpvController.paused
        onTriggered: musicView.animTick = (musicView.animTick + 1) % 3600
    }

    // Rich dark audiophile backdrop
    Rectangle {
        anchors.fill: parent
        gradient: Gradient {
            GradientStop { position: 0.0; color: "#0D111A" }
            GradientStop { position: 0.5; color: "#0A0C12" }
            GradientStop { position: 1.0; color: "#07080C" }
        }
    }

    // Blurred album-art ambient backdrop
    Image {
        id: backdropSource
        anchors.fill: parent
        source: musicView.albumArtUrl
        asynchronous: true
        fillMode: Image.PreserveAspectCrop
        visible: false
    }

    MultiEffect {
        anchors.fill: parent
        source: backdropSource
        visible: musicView.hasArt
        opacity: 0.42
        blurEnabled: true
        blur: 1.0
        blurMax: 64
        brightness: -0.35
        saturation: 0.25
        autoPaddingEnabled: false
    }

    // Readability scrim over blurred cover
    Rectangle {
        anchors.fill: parent
        gradient: Gradient {
            GradientStop { position: 0.0; color: "#8006080D" }
            GradientStop { position: 0.5; color: "#6606080D" }
            GradientStop { position: 1.0; color: "#B806080D" }
        }
    }

    // Centered Audiophile Layout (leaves room for top TitleBar & bottom PlayerHud)
    ColumnLayout {
        anchors.centerIn: parent
        anchors.verticalCenterOffset: musicView.miniMode ? -14 : -26
        width: Math.min(540, Math.max(240, musicView.width - Theme.spaceXl * 2))
        spacing: musicView.miniMode ? Theme.spaceSm : Theme.spaceMd

        // Album Art Card
        Rectangle {
            id: coverFrame
            Layout.alignment: Qt.AlignHCenter
            Layout.preferredWidth: musicView.miniMode ? 96 : Math.min(210, Math.max(120, musicView.height * 0.29))
            Layout.preferredHeight: Layout.preferredWidth
            radius: Theme.radiusCard
            color: Theme.surfaceElevated
            border.color: Theme.borderGlass
            border.width: 1
            clip: true

            Image {
                id: coverArt
                anchors.fill: parent
                source: musicView.albumArtUrl
                asynchronous: true
                fillMode: Image.PreserveAspectCrop
                visible: false
            }

            Rectangle {
                id: coverMask
                anchors.fill: parent
                radius: Theme.radiusCard
                visible: false
                layer.enabled: true
            }

            MultiEffect {
                anchors.fill: parent
                source: coverArt
                maskEnabled: true
                maskSource: coverMask
                visible: musicView.hasArt
            }

            // Sleek vinyl / music glyph fallback
            Rectangle {
                anchors.centerIn: parent
                width: parent.width * 0.62
                height: width
                radius: width / 2
                color: "#16FFFFFF"
                border.color: "#28FFFFFF"
                border.width: 1
                visible: !musicView.hasArt

                Image {
                    anchors.centerIn: parent
                    width: parent.width * 0.46
                    height: width
                    source: Qt.resolvedUrl("icons/music.svg")
                    opacity: 0.85
                }
            }
        }

        // Track Title
        Label {
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignHCenter
            elide: Text.ElideRight
            text: musicView.mpvController.mediaTitle.length > 0
                  ? musicView.mpvController.mediaTitle
                  : "Audio Track"
            color: Theme.textPrimary
            font.pixelSize: musicView.miniMode ? 14 : 21
            font.weight: Font.Bold
        }

        // Artist / Album Subtitle
        Label {
            readonly property string artistText: musicView.mpvController.artist
            readonly property string albumText: musicView.mpvController.album
            visible: !musicView.miniMode && (artistText.length > 0 || albumText.length > 0)
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignHCenter
            elide: Text.ElideRight
            text: artistText.length > 0 && albumText.length > 0
                  ? artistText + "  •  " + albumText
                  : (artistText.length > 0 ? artistText : albumText)
            color: Theme.textSecondary
            font.pixelSize: 13
            font.weight: Font.Medium
        }

        // Audiophile Format Spec Badge
        Rectangle {
            visible: !musicView.miniMode && musicView.mpvController.audioSpecSummary.length > 0
            Layout.alignment: Qt.AlignHCenter
            implicitWidth: Math.min(musicView.width - 64, specRow.implicitWidth + 24)
            implicitHeight: 26
            radius: 13
            color: "#22FFFFFF"
            border.color: Theme.borderGlass
            border.width: 1

            RowLayout {
                id: specRow
                anchors.centerIn: parent
                spacing: 6

                Rectangle {
                    width: 6
                    height: 6
                    radius: 3
                    color: Theme.badgeEmerald
                }

                Label {
                    Layout.maximumWidth: Math.max(120, musicView.width - 110)
                    elide: Text.ElideRight
                    text: musicView.mpvController.audioSpecSummary
                    color: Theme.textPrimary
                    font.pixelSize: 11
                    font.family: "monospace"
                }
            }
        }

        // Subtle 20-bar ambient visualizer (idle when paused)
        Row {
            Layout.alignment: Qt.AlignHCenter
            Layout.topMargin: musicView.miniMode ? 2 : 4
            height: musicView.miniMode ? 18 : 30
            spacing: 4

            Repeater {
                model: 20

                delegate: Rectangle {
                    required property int index
                    readonly property bool playing: musicView.visible && !musicView.mpvController.paused
                    readonly property real wave: playing
                        ? (0.28 + 0.72 * Math.abs(Math.sin(musicView.animTick * 0.42 + index * 0.61)
                                                   * Math.cos(musicView.animTick * 0.19 - index * 0.37)))
                        : 0.14

                    anchors.bottom: parent.bottom
                    width: musicView.miniMode ? 3 : 4
                    height: Math.max(4, parent.height * wave)
                    radius: width / 2
                    color: (index % 5 === 0) ? Theme.badgeEmerald : Theme.accentHover
                    opacity: playing ? 0.85 : 0.35

                    Behavior on height { NumberAnimation { duration: 120; easing.type: Easing.OutQuad } }
                    Behavior on opacity { NumberAnimation { duration: Theme.animNormal } }
                }
            }
        }

        // Quick Audiophile Controls (EQ Drawer & ReplayGain Mode)
        RowLayout {
            visible: !musicView.miniMode
            Layout.alignment: Qt.AlignHCenter
            Layout.topMargin: Theme.spaceXs
            spacing: Theme.spaceSm

            HudButton {
                compact: true
                text: "Equalizer (E)"
                toolTipText: "Open 10-Band Audio Equalizer & Studio"
                onClicked: musicView.openEqualizerRequested()
            }

            HudButton {
                compact: true
                active: musicView.mpvController.replayGainMode !== "no"
                text: {
                    const m = musicView.mpvController.replayGainMode
                    if (m === "track") return "ReplayGain: Track"
                    if (m === "album") return "ReplayGain: Album"
                    return "ReplayGain: Off"
                }
                toolTipText: "Cycle ReplayGain Normalization (Off → Track → Album)"
                onClicked: {
                    const m = musicView.mpvController.replayGainMode
                    if (m === "no") {
                        musicView.mpvController.setReplayGainMode("track")
                    } else if (m === "track") {
                        musicView.mpvController.setReplayGainMode("album")
                    } else {
                        musicView.mpvController.setReplayGainMode("no")
                    }
                }
            }
        }
    }
}
