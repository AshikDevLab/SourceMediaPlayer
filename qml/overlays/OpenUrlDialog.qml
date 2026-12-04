import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import SourceMediaPlayer

Popup {
    id: dialog

    required property StreamInspector streamInspector
    property string selectedFormat: "bestvideo+bestaudio/best"

    signal urlSubmitted(string url, string formatExpr)

    anchors.centerIn: Overlay.overlay
    width: Math.min(540, parent ? parent.width - 36 : 540)
    modal: true
    focus: true
    padding: Theme.spaceLg
    closePolicy: (streamInspector.updatingYtDlp || streamInspector.busy)
        ? Popup.NoAutoClose
        : (Popup.CloseOnEscape | Popup.CloseOnPressOutside)

    onOpened: {
        urlField.clear()
        dialog.selectedFormat = "bestvideo+bestaudio/best"
        dialog.streamInspector.clear()
        urlField.forceActiveFocus()
    }

    onClosed: dialog.streamInspector.cancel()

    function submitWithFormat(fmt) {
        const trimmed = urlField.text.trim()
        if (trimmed.length === 0) {
            return
        }
        const chosen = (fmt && fmt.length > 0) ? fmt : dialog.selectedFormat
        dialog.streamInspector.ensureYtDlpAndPlay(trimmed, chosen)
    }

    Connections {
        target: dialog.streamInspector

        function onReadyToPlayUrl(url, formatExpr) {
            if (dialog.visible) {
                dialog.urlSubmitted(url, formatExpr)
                dialog.close()
            }
        }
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

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 2

                Label {
                    text: "Open Network Stream or URL"
                    color: Theme.textPrimary
                    font.pixelSize: 16
                    font.weight: Font.DemiBold
                }

                Label {
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    text: "Supports YouTube/web URLs via yt-dlp (auto-installed on first use), HLS/M3U8, IPTV, and RTSP."
                    color: Theme.textSecondary
                    font.pixelSize: 12
                }
            }

            IconButton {
                iconName: "close"
                buttonSize: 28
                iconSize: 14
                toolTipText: "Close"
                onClicked: dialog.close()
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.spaceXs

            TextField {
                id: urlField
                Layout.fillWidth: true
                enabled: !dialog.streamInspector.updatingYtDlp
                placeholderText: "https://..."
                placeholderTextColor: Theme.textSecondary
                color: Theme.textPrimary
                font.pixelSize: 13
                selectByMouse: true
                leftPadding: 12
                rightPadding: 12
                topPadding: 9
                bottomPadding: 9
                onAccepted: dialog.submitWithFormat(dialog.selectedFormat)

                background: Rectangle {
                    radius: Theme.radiusControl
                    color: "#1CFFFFFF"
                    border.color: urlField.activeFocus ? Theme.accent : Theme.borderSubtle
                    border.width: 1
                }
            }

            HudButton {
                text: "Paste"
                enabled: !dialog.streamInspector.updatingYtDlp
                onClicked: urlField.paste()
            }

            HudButton {
                text: dialog.streamInspector.busy ? "Stop" : "Fetch Qualities"
                enabled: !dialog.streamInspector.updatingYtDlp
                         && (dialog.streamInspector.busy || urlField.text.trim().length > 0)
                onClicked: {
                    if (dialog.streamInspector.busy) {
                        dialog.streamInspector.cancel()
                    } else {
                        dialog.selectedFormat = "bestvideo+bestaudio/best"
                        dialog.streamInspector.inspectUrl(urlField.text)
                    }
                }
            }
        }

        // Inspection / yt-dlp download status & detected title
        ColumnLayout {
            Layout.fillWidth: true
            visible: dialog.streamInspector.busy
                     || dialog.streamInspector.updatingYtDlp
                     || dialog.streamInspector.statusMessage.length > 0
                     || dialog.streamInspector.streamTitle.length > 0
            spacing: 6

            RowLayout {
                Layout.fillWidth: true
                spacing: Theme.spaceSm

                BusyIndicator {
                    implicitWidth: 16
                    implicitHeight: 16
                    running: dialog.streamInspector.busy || dialog.streamInspector.updatingYtDlp
                    visible: dialog.streamInspector.busy || dialog.streamInspector.updatingYtDlp
                }

                Label {
                    Layout.fillWidth: true
                    elide: Text.ElideRight
                    text: dialog.streamInspector.streamTitle.length > 0
                          ? dialog.streamInspector.streamTitle
                          : dialog.streamInspector.statusMessage
                    color: dialog.streamInspector.streamTitle.length > 0
                           ? Theme.textPrimary : Theme.textSecondary
                    font.pixelSize: 12
                    font.weight: dialog.streamInspector.streamTitle.length > 0
                                 ? Font.Medium : Font.Normal
                }
            }

            ProgressBar {
                visible: dialog.streamInspector.updatingYtDlp
                Layout.fillWidth: true
                from: 0.0
                to: 1.0
                value: dialog.streamInspector.downloadProgress
                indeterminate: dialog.streamInspector.downloadProgress <= 0.0
            }
        }

        // Scrollable quality options when fetched
        ListView {
            id: qualityList
            visible: dialog.streamInspector.qualities.length > 0
            Layout.fillWidth: true
            Layout.preferredHeight: Math.min(200, dialog.streamInspector.qualities.length * 42)
            clip: true
            spacing: 4
            model: dialog.streamInspector.qualities

            ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

            delegate: Rectangle {
                required property var modelData
                readonly property bool isSelected: dialog.selectedFormat === modelData.format

                width: qualityList.width - 8
                height: 38
                radius: 8
                color: isSelected ? Theme.activePill : (qualHover.hovered ? "#20FFFFFF" : "#12FFFFFF")
                border.color: isSelected ? Theme.accent : Theme.borderSubtle
                border.width: 1

                HoverHandler { id: qualHover }

                MouseArea {
                    anchors.fill: parent
                    onClicked: dialog.selectedFormat = modelData.format
                    onDoubleClicked: dialog.submitWithFormat(modelData.format)
                }

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 10
                    anchors.rightMargin: 10
                    spacing: Theme.spaceSm

                    Label {
                        text: modelData.label
                        color: Theme.textPrimary
                        font.pixelSize: 12
                        font.weight: isSelected ? Font.DemiBold : Font.Medium
                    }

                    Label {
                        Layout.fillWidth: true
                        elide: Text.ElideRight
                        horizontalAlignment: Text.AlignRight
                        text: modelData.detail
                        color: Theme.textSecondary
                        font.pixelSize: 11
                    }
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.spaceSm

            HudButton {
                compact: true
                enabled: !dialog.streamInspector.updatingYtDlp && !dialog.streamInspector.busy
                text: dialog.streamInspector.hasManagedYtDlp ? "Update yt-dlp" : "Install yt-dlp"
                toolTipText: "Download the latest official yt-dlp engine (~3 MB) for YouTube & web streams"
                onClicked: dialog.streamInspector.updateYtDlp()
            }

            Item { Layout.fillWidth: true }

            HudButton {
                text: (dialog.streamInspector.updatingYtDlp || dialog.streamInspector.busy) ? "Stop" : "Cancel"
                onClicked: {
                    if (dialog.streamInspector.updatingYtDlp || dialog.streamInspector.busy) {
                        dialog.streamInspector.cancel()
                    } else {
                        dialog.close()
                    }
                }
            }

            HudButton {
                text: "Play Stream"
                accented: true
                enabled: urlField.text.trim().length > 0 && !dialog.streamInspector.updatingYtDlp
                onClicked: dialog.submitWithFormat(dialog.selectedFormat)
            }
        }
    }
}
