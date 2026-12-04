import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import SourceMediaPlayer

Popup {
    id: dialog

    required property MpvController mpvController
    property var infoData: ({})
    property bool copied: false

    anchors.centerIn: Overlay.overlay
    width: Math.min(540, parent ? parent.width - 36 : 540)
    height: Math.min(520, parent ? parent.height - 48 : 520)
    modal: true
    focus: true
    padding: Theme.spaceLg
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside

    function openForCurrentMedia() {
        if (!mpvController.hasMedia) {
            return
        }
        infoData = mpvController.queryMediaInfo()
        copied = false
        open()
    }

    background: Rectangle {
        radius: Theme.radiusCard
        color: Theme.popupGlass
        border.color: Theme.borderSubtle
        border.width: 1
    }

    Overlay.modal: Rectangle {
        color: "#80000000"
    }

    contentItem: ColumnLayout {
        spacing: Theme.spaceMd

        RowLayout {
            Layout.fillWidth: true

            Label {
                Layout.fillWidth: true
                text: "Media Info & Properties"
                color: Theme.textPrimary
                font.pixelSize: 16
                font.weight: Font.DemiBold
            }

            IconButton {
                iconName: "close"
                buttonSize: 28
                iconSize: 14
                toolTipText: "Close"
                onClicked: dialog.close()
            }
        }

        Flickable {
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            contentWidth: width
            contentHeight: infoCol.implicitHeight + 4
            boundsBehavior: Flickable.StopAtBounds

            ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

            ColumnLayout {
                id: infoCol
                width: parent.width - 8
                spacing: Theme.spaceSm

                InfoSection {
                    title: "General"
                    rowsModel: [
                        { label: "Title", value: dialog.infoData.title || "—" },
                        { label: "Container", value: dialog.infoData.fileFormat || "—" },
                        { label: "File Size", value: dialog.infoData.fileSize || "—" },
                        { label: "Duration", value: dialog.infoData.duration || "00:00" },
                        { label: "Chapters", value: String(dialog.infoData.chaptersCount || 0) },
                        { label: "Location", value: dialog.infoData.path || "—" }
                    ]
                }

                InfoSection {
                    visible: !dialog.infoData.isAudioOnly
                    title: "Video Stream"
                    rowsModel: [
                        { label: "Codec", value: dialog.infoData.videoCodec || "—" },
                        { label: "Resolution", value: dialog.infoData.resolution || "—" },
                        { label: "Frame Rate", value: dialog.infoData.fps || "—" },
                        { label: "Pixel Format", value: dialog.infoData.pixelFormat || "—" },
                        { label: "Color Space", value: dialog.infoData.colorSpace || "—" },
                        { label: "Bitrate", value: dialog.infoData.videoBitrate || "—" },
                        { label: "Decoder", value: dialog.infoData.hwdec || "Software" }
                    ]
                }

                InfoSection {
                    title: "Audio Stream (" + (dialog.infoData.audioTrackCount || 0) + " track(s))"
                    rowsModel: [
                        { label: "Codec", value: dialog.infoData.audioCodec || "—" },
                        { label: "Channels", value: dialog.infoData.audioChannels || "—" },
                        { label: "Sample Rate", value: dialog.infoData.audioSampleRate || "—" },
                        { label: "Bitrate", value: dialog.infoData.audioBitrate || "—" }
                    ]
                }

                InfoSection {
                    title: "Subtitles"
                    rowsModel: [
                        { label: "Tracks", value: dialog.infoData.subtitleSummary || "None" }
                    ]
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.spaceSm

            Label {
                visible: dialog.copied
                text: "Copied media properties to clipboard."
                color: Theme.badgeEmerald
                font.pixelSize: 11
            }

            Item { Layout.fillWidth: true }

            HudButton {
                text: "Copy Info"
                enabled: !!dialog.infoData.summaryText
                onClicked: {
                    dialog.mpvController.copyToClipboard(dialog.infoData.summaryText)
                    dialog.copied = true
                }
            }

            HudButton {
                text: "Close"
                accented: true
                onClicked: dialog.close()
            }
        }
    }

    component InfoSection: Rectangle {
        id: sec
        property string title: ""
        property var rowsModel: []

        Layout.fillWidth: true
        implicitHeight: secCol.implicitHeight + Theme.spaceMd * 2
        radius: Theme.radiusControl
        color: "#12FFFFFF"
        border.color: Theme.borderSubtle
        border.width: 1

        ColumnLayout {
            id: secCol
            anchors.fill: parent
            anchors.margins: Theme.spaceMd
            spacing: 5

            Label {
                text: sec.title
                color: Theme.accentHover
                font.pixelSize: 12
                font.weight: Font.DemiBold
            }

            Repeater {
                model: sec.rowsModel

                delegate: RowLayout {
                    required property var modelData
                    Layout.fillWidth: true
                    spacing: Theme.spaceSm

                    Label {
                        Layout.preferredWidth: 96
                        text: modelData.label
                        color: Theme.textSecondary
                        font.pixelSize: 11
                    }

                    Label {
                        Layout.fillWidth: true
                        text: modelData.value
                        color: Theme.textPrimary
                        font.pixelSize: 11
                        font.family: modelData.label === "Location" ? "monospace" : ""
                        wrapMode: Text.WrapAnywhere
                    }
                }
            }
        }
    }
}
