import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import SourceMediaPlayer

Rectangle {
    id: hud

    required property MpvController mpvController

    property var stats: ({})

    width: Math.min(360, parent ? parent.width - Theme.spaceLg * 2 : 360)
    implicitHeight: statsCol.implicitHeight + Theme.spaceMd * 2
    radius: Theme.radiusControl
    color: Theme.drawerGlass
    border.color: Theme.borderSubtle
    border.width: 1

    function refresh() {
        if (hud.visible && hud.mpvController.hasMedia) {
            hud.stats = hud.mpvController.queryPlaybackStats()
        }
    }

    onVisibleChanged: {
        if (visible) {
            refresh()
        }
    }

    Connections {
        target: hud.mpvController
        function onFileLoaded() { hud.refresh() }
        function onHasMediaChanged() { hud.refresh() }
    }

    Timer {
        interval: 500
        repeat: true
        running: hud.visible && hud.mpvController.hasMedia
        onTriggered: hud.refresh()
    }

    ColumnLayout {
        id: statsCol
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.margins: Theme.spaceMd
        spacing: 4

        RowLayout {
            Layout.fillWidth: true
            Label {
                Layout.fillWidth: true
                text: "Playback Stats (Tab)"
                color: Theme.accentHover
                font.pixelSize: 12
                font.weight: Font.Bold
            }
            Label {
                text: hud.stats.fileFormat ? String(hud.stats.fileFormat).toUpperCase() : "—"
                color: Theme.textSecondary
                font.pixelSize: 11
                font.family: "monospace"
            }
        }

        Rectangle {
            Layout.fillWidth: true
            height: 1
            color: Theme.borderSubtle
        }

        StatRow {
            label: "Video"
            value: {
                const codec = hud.stats.videoCodec || "—"
                const w = hud.stats.videoWidth || 0
                const h = hud.stats.videoHeight || 0
                return w > 0 ? (codec + "  " + w + "×" + h) : codec
            }
        }
        StatRow {
            label: "FPS / Bitrate"
            value: {
                const fps = hud.stats.videoFps > 0 ? hud.stats.videoFps : (hud.stats.containerFps || 0)
                const kbps = hud.stats.videoBitrateKbps || 0
                const fpsStr = fps > 0 ? fps.toFixed(2) + " fps" : "—"
                const brStr = kbps > 0 ? Math.round(kbps) + " kbps" : "—"
                return fpsStr + "  •  " + brStr
            }
        }
        StatRow {
            label: "HW Decoder"
            value: hud.stats.hwdecCurrent && hud.stats.hwdecCurrent !== "no"
                   ? hud.stats.hwdecCurrent
                   : "Software (CPU)"
        }
        StatRow {
            label: "Pixel / HDR"
            value: {
                const px = hud.stats.pixelFormat || "—"
                const prim = hud.stats.colorPrimaries || ""
                const gamma = hud.stats.colorTransfer || ""
                return prim ? (px + " (" + prim + "/" + gamma + ")") : px
            }
        }
        StatRow {
            label: "Dropped"
            value: String(hud.stats.droppedFrames !== undefined ? hud.stats.droppedFrames : 0)
        }
        StatRow {
            label: "Audio"
            value: {
                const ac = hud.stats.audioCodec || "—"
                const ch = hud.stats.audioChannels || ""
                const sr = hud.stats.audioSampleRate ? Math.round(hud.stats.audioSampleRate / 1000) + " kHz" : ""
                return [ac, ch, sr].filter(s => s.length > 0).join("  •  ")
            }
        }
        StatRow {
            label: "A-V Sync / Cache"
            value: {
                const sync = hud.stats.avSyncMs !== undefined ? hud.stats.avSyncMs.toFixed(1) + " ms" : "0.0 ms"
                const cache = hud.stats.cacheDuration !== undefined ? hud.stats.cacheDuration.toFixed(1) + " s" : "0.0 s"
                return sync + "  •  " + cache
            }
        }
    }

    component StatRow: RowLayout {
        property string label: ""
        property string value: ""

        Layout.fillWidth: true
        spacing: 8

        Label {
            Layout.preferredWidth: 105
            text: label
            color: Theme.textSecondary
            font.pixelSize: 11
        }
        Label {
            Layout.fillWidth: true
            text: value
            color: Theme.textPrimary
            font.pixelSize: 11
            font.family: "monospace"
            elide: Text.ElideRight
            horizontalAlignment: Text.AlignRight
        }
    }
}
