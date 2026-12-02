import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import SourceMediaPlayer

Popup {
    id: dialog

    signal urlSubmitted(string url)

    anchors.centerIn: Overlay.overlay
    width: Math.min(480, parent ? parent.width - 40 : 480)
    modal: true
    focus: true
    padding: Theme.spaceLg
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside

    onOpened: {
        urlField.clear()
        urlField.forceActiveFocus()
    }

    function submit() {
        const trimmed = urlField.text.trim()
        if (trimmed.length === 0) {
            return
        }
        dialog.urlSubmitted(trimmed)
        dialog.close()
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

        Label {
            text: "Open Network Stream or URL"
            color: Theme.textPrimary
            font.pixelSize: 16
            font.weight: Font.DemiBold
        }

        Label {
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            text: "Supports HTTP/HTTPS, HLS/M3U8, IPTV, RTSP, and web links via yt-dlp."
            color: Theme.textSecondary
            font.pixelSize: 12
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.spaceSm

            TextField {
                id: urlField
                Layout.fillWidth: true
                placeholderText: "https://..."
                placeholderTextColor: Theme.textSecondary
                color: Theme.textPrimary
                font.pixelSize: 13
                selectByMouse: true
                leftPadding: 12
                rightPadding: 12
                topPadding: 9
                bottomPadding: 9
                onAccepted: dialog.submit()

                background: Rectangle {
                    radius: Theme.radiusControl
                    color: "#1CFFFFFF"
                    border.color: urlField.activeFocus ? Theme.accent : Theme.borderSubtle
                    border.width: 1
                }
            }

            HudButton {
                text: "Paste"
                onClicked: urlField.paste()
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.spaceSm

            Item { Layout.fillWidth: true }

            HudButton {
                text: "Cancel"
                onClicked: dialog.close()
            }

            HudButton {
                text: "Play Stream"
                accented: true
                enabled: urlField.text.trim().length > 0
                onClicked: dialog.submit()
            }
        }
    }
}
