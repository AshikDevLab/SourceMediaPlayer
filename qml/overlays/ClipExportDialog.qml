import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import SourceMediaPlayer

Popup {
    id: dialog

    required property MpvController mpvController
    required property ClipExporter clipExporter

    property double startSec: 0.0
    property double endSec: 15.0
    property string exportMode: "lossless"
    property int gifWidth: 640
    property int gifFps: 15

    anchors.centerIn: Overlay.overlay
    width: Math.min(540, parent ? parent.width - 36 : 540)
    modal: true
    focus: true
    padding: Theme.spaceLg
    closePolicy: clipExporter.exporting
        ? Popup.NoAutoClose
        : (Popup.CloseOnEscape | Popup.CloseOnPressOutside)

    function clampAndRefreshPath() {
        const maxDur = mpvController.duration > 0.0 ? mpvController.duration : 86400.0
        startSec = Math.max(0.0, Math.min(maxDur - 0.1, startSec))
        endSec = Math.max(startSec + 0.1, Math.min(maxDur, endSec))
        startField.text = startSec.toFixed(1)
        endField.text = endSec.toFixed(1)
        outputField.text = clipExporter.suggestOutputPathFor(
            mpvController.currentPath,
            startSec,
            endSec,
            dialog.exportMode)
    }

    function openForCurrentMedia() {
        if (!mpvController.hasMedia || mpvController.currentPath.length === 0) {
            return
        }
        if (mpvController.abLoopActive) {
            startSec = mpvController.abLoopA
            endSec = mpvController.abLoopB
        } else {
            const pos = Math.max(0.0, mpvController.position)
            const dur = mpvController.duration > 0.0 ? mpvController.duration : (pos + 15.0)
            startSec = pos
            endSec = Math.min(dur, pos + 15.0)
            if (endSec <= startSec + 0.2 && startSec >= 1.0) {
                startSec = Math.max(0.0, dur - 15.0)
                endSec = dur
            }
        }
        clampAndRefreshPath()
        open()
    }

    function syncFieldsToModel() {
        const parsedStart = parseFloat(startField.text)
        const parsedEnd = parseFloat(endField.text)
        if (!isNaN(parsedStart)) {
            startSec = parsedStart
        }
        if (!isNaN(parsedEnd)) {
            endSec = parsedEnd
        }
        clampAndRefreshPath()
    }

    Connections {
        target: dialog.clipExporter

        function onExportFinished() {
            if (dialog.visible) {
                dialog.close()
            }
        }
    }

    FileDialog {
        id: saveClipDialog
        title: "Choose Output Clip Location"
        fileMode: FileDialog.SaveFile
        onAccepted: {
            const urlStr = selectedFile.toString()
            if (urlStr.startsWith("file://")) {
                outputField.text = decodeURIComponent(urlStr.slice(7))
            } else {
                outputField.text = urlStr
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
                    text: "Creator Export Studio"
                    color: Theme.textPrimary
                    font.pixelSize: 16
                    font.weight: Font.DemiBold
                }

                Label {
                    Layout.fillWidth: true
                    elide: Text.ElideRight
                    text: dialog.exportMode === "lossless"
                          ? "Fast lossless stream-copy video clip with zero re-encoding."
                          : (dialog.exportMode === "gif" || dialog.exportMode === "webp"
                             ? "Palette-optimized looping animated clip for instant sharing."
                             : "Extract high-quality audio segment directly from your media.")
                    color: Theme.textSecondary
                    font.pixelSize: 12
                }
            }

            HudButton {
                compact: true
                visible: dialog.mpvController.abLoopActive
                enabled: !dialog.clipExporter.exporting
                text: "Use A–B"
                onClicked: {
                    dialog.startSec = dialog.mpvController.abLoopA
                    dialog.endSec = dialog.mpvController.abLoopB
                    dialog.clampAndRefreshPath()
                }
            }
        }

        // Export Format Selector
        RowLayout {
            Layout.fillWidth: true
            spacing: 4

            Repeater {
                model: [
                    { id: "lossless", label: "Lossless Video" },
                    { id: "gif", label: "GIF" },
                    { id: "webp", label: "WebP" },
                    { id: "mp3", label: "MP3" },
                    { id: "flac", label: "FLAC" }
                ]
                delegate: HudButton {
                    required property var modelData
                    Layout.fillWidth: true
                    compact: true
                    enabled: !dialog.clipExporter.exporting
                    active: dialog.exportMode === modelData.id
                    text: modelData.label
                    onClicked: {
                        dialog.exportMode = modelData.id
                        dialog.clampAndRefreshPath()
                    }
                }
            }
        }

        // GIF / WebP Quality Presets
        RowLayout {
            Layout.fillWidth: true
            visible: dialog.exportMode === "gif" || dialog.exportMode === "webp"
            spacing: Theme.spaceSm

            Label {
                text: "Width:"
                color: Theme.textSecondary
                font.pixelSize: 11
            }
            Repeater {
                model: [480, 640, 960]
                delegate: HudButton {
                    required property int modelData
                    compact: true
                    enabled: !dialog.clipExporter.exporting
                    active: dialog.gifWidth === modelData
                    text: modelData + "p"
                    onClicked: dialog.gifWidth = modelData
                }
            }

            Item { Layout.fillWidth: true }

            Label {
                text: "FPS:"
                color: Theme.textSecondary
                font.pixelSize: 11
            }
            Repeater {
                model: [12, 15, 24]
                delegate: HudButton {
                    required property int modelData
                    compact: true
                    enabled: !dialog.clipExporter.exporting
                    active: dialog.gifFps === modelData
                    text: String(modelData)
                    onClicked: dialog.gifFps = modelData
                }
            }
        }

        // Start & End Controls
        GridLayout {
            Layout.fillWidth: true
            columns: 2
            columnSpacing: Theme.spaceMd
            rowSpacing: Theme.spaceXs

            Label {
                text: "Start Time (sec)"
                color: Theme.textSecondary
                font.pixelSize: 11
            }

            Label {
                text: "End Time (sec)"
                color: Theme.textSecondary
                font.pixelSize: 11
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 4

                TextField {
                    id: startField
                    Layout.fillWidth: true
                    enabled: !dialog.clipExporter.exporting
                    color: Theme.textPrimary
                    font.pixelSize: 13
                    font.family: "monospace"
                    validator: DoubleValidator { bottom: 0.0; decimals: 2 }
                    leftPadding: 10
                    rightPadding: 10
                    topPadding: 7
                    bottomPadding: 7
                    onEditingFinished: dialog.syncFieldsToModel()

                    background: Rectangle {
                        radius: 8
                        color: "#1CFFFFFF"
                        border.color: startField.activeFocus ? Theme.accent : Theme.borderSubtle
                        border.width: 1
                    }
                }

                HudButton {
                    compact: true
                    enabled: !dialog.clipExporter.exporting
                    text: "-1s"
                    onClicked: {
                        dialog.startSec -= 1.0
                        dialog.clampAndRefreshPath()
                    }
                }

                HudButton {
                    compact: true
                    enabled: !dialog.clipExporter.exporting
                    text: "Now"
                    onClicked: {
                        dialog.startSec = dialog.mpvController.position
                        dialog.clampAndRefreshPath()
                    }
                }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 4

                TextField {
                    id: endField
                    Layout.fillWidth: true
                    enabled: !dialog.clipExporter.exporting
                    color: Theme.textPrimary
                    font.pixelSize: 13
                    font.family: "monospace"
                    validator: DoubleValidator { bottom: 0.1; decimals: 2 }
                    leftPadding: 10
                    rightPadding: 10
                    topPadding: 7
                    bottomPadding: 7
                    onEditingFinished: dialog.syncFieldsToModel()

                    background: Rectangle {
                        radius: 8
                        color: "#1CFFFFFF"
                        border.color: endField.activeFocus ? Theme.accent : Theme.borderSubtle
                        border.width: 1
                    }
                }

                HudButton {
                    compact: true
                    enabled: !dialog.clipExporter.exporting
                    text: "+1s"
                    onClicked: {
                        dialog.endSec += 1.0
                        dialog.clampAndRefreshPath()
                    }
                }

                HudButton {
                    compact: true
                    enabled: !dialog.clipExporter.exporting
                    text: "Now"
                    onClicked: {
                        dialog.endSec = dialog.mpvController.position
                        dialog.clampAndRefreshPath()
                    }
                }
            }
        }

        Label {
            text: "Range: " + dialog.mpvController.formatSeconds(dialog.startSec)
                  + " → " + dialog.mpvController.formatSeconds(dialog.endSec)
                  + "  •  Clip length: "
                  + dialog.mpvController.formatSeconds(Math.max(0.0, dialog.endSec - dialog.startSec))
            color: Theme.accentHover
            font.pixelSize: 12
            font.family: "monospace"
        }

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 4

            Label {
                text: "Output File"
                color: Theme.textSecondary
                font.pixelSize: 11
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: Theme.spaceSm

                TextField {
                    id: outputField
                    Layout.fillWidth: true
                    enabled: !dialog.clipExporter.exporting
                    color: Theme.textPrimary
                    font.pixelSize: 12
                    selectByMouse: true
                    leftPadding: 10
                    rightPadding: 10
                    topPadding: 8
                    bottomPadding: 8

                    background: Rectangle {
                        radius: Theme.radiusControl
                        color: "#1CFFFFFF"
                        border.color: outputField.activeFocus ? Theme.accent : Theme.borderSubtle
                        border.width: 1
                    }
                }

                HudButton {
                    text: "Browse…"
                    enabled: !dialog.clipExporter.exporting
                    onClicked: saveClipDialog.open()
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.spaceSm

            BusyIndicator {
                implicitWidth: 20
                implicitHeight: 20
                running: dialog.clipExporter.exporting
                visible: dialog.clipExporter.exporting
            }

            Label {
                visible: dialog.clipExporter.exporting
                text: dialog.exportMode === "lossless"
                      ? "Remuxing lossless clip…"
                      : "Encoding " + dialog.exportMode.toUpperCase() + " clip…"
                color: Theme.textSecondary
                font.pixelSize: 12
            }

            Item { Layout.fillWidth: true }

            HudButton {
                text: "Cancel"
                enabled: !dialog.clipExporter.exporting
                onClicked: dialog.close()
            }

            HudButton {
                text: dialog.clipExporter.exporting ? "Exporting…" : "Export Clip"
                accented: true
                enabled: !dialog.clipExporter.exporting && outputField.text.trim().length > 0
                onClicked: {
                    dialog.syncFieldsToModel()
                    dialog.clipExporter.startExportEx(
                        dialog.mpvController.currentPath,
                        outputField.text.trim(),
                        dialog.startSec,
                        dialog.endSec,
                        dialog.exportMode,
                        dialog.gifWidth,
                        dialog.gifFps)
                }
            }
        }
    }
}
