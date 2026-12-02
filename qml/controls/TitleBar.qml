import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import SourceMediaPlayer

Rectangle {
    id: bar

    required property Window targetWindow
    required property string windowTitle
    required property bool alwaysOnTop
    required property bool miniMode
    required property bool isFullscreen
    required property bool isMaximized

    readonly property bool interacting: barHover.hovered

    signal toggleAlwaysOnTop()
    signal toggleMiniMode()
    signal toggleMaximize()

    height: 44
    color: Theme.surfaceGlass
    border.color: Theme.borderSubtle
    border.width: 1
    radius: 0

    HoverHandler {
        id: barHover
    }

    Item {
        id: dragArea
        anchors.fill: parent
        anchors.rightMargin: controlsRow.width + Theme.spaceMd * 2

        DragHandler {
            target: null
            onActiveChanged: {
                if (active && !bar.isFullscreen) {
                    bar.targetWindow.startSystemMove()
                }
            }
        }

        TapHandler {
            onDoubleTapped: {
                if (!bar.miniMode) {
                    bar.toggleMaximize()
                }
            }
        }

        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: Theme.spaceMd
            anchors.rightMargin: Theme.spaceSm
            spacing: Theme.spaceSm

            Rectangle {
                width: 8
                height: 8
                radius: 4
                color: Theme.accent
            }

            Label {
                Layout.fillWidth: true
                text: bar.windowTitle
                color: Theme.textPrimary
                font.pixelSize: 13
                font.weight: Font.Medium
                elide: Text.ElideMiddle
            }
        }
    }

    RowLayout {
        id: controlsRow
        anchors.right: parent.right
        anchors.rightMargin: Theme.spaceMd
        anchors.verticalCenter: parent.verticalCenter
        spacing: Theme.spaceXs

        HudButton {
            text: "Pin"
            compact: true
            active: bar.alwaysOnTop
            toolTipText: "Always on Top (T)"
            onClicked: bar.toggleAlwaysOnTop()
        }

        HudButton {
            text: bar.miniMode ? "Full" : "Mini"
            compact: true
            active: bar.miniMode
            toolTipText: "Mini-Player (Ctrl+M)"
            onClicked: bar.toggleMiniMode()
        }

        HudButton {
            text: "—"
            compact: true
            toolTipText: "Minimize"
            onClicked: bar.targetWindow.showMinimized()
        }

        HudButton {
            visible: !bar.miniMode
            text: bar.isMaximized || bar.isFullscreen ? "❐" : "□"
            compact: true
            toolTipText: bar.isMaximized ? "Restore" : "Maximize"
            onClicked: bar.toggleMaximize()
        }

        HudButton {
            text: "✕"
            compact: true
            dangerHover: true
            toolTipText: "Close"
            onClicked: bar.targetWindow.close()
        }
    }
}
