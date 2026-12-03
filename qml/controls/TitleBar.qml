import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import SourceMediaPlayer

Item {
    id: bar

    required property Window targetWindow
    required property string windowTitle
    required property bool alwaysOnTop
    required property bool miniMode
    required property bool isFullscreen
    required property bool isMaximized
    required property bool libraryOpen

    readonly property bool interacting: barHover.hovered

    signal toggleLibrary()
    signal toggleAlwaysOnTop()
    signal toggleMiniMode()
    signal toggleMaximize()

    height: 54

    HoverHandler {
        id: barHover
    }

    // Seamless cinema top vignette gradient
    Rectangle {
        anchors.fill: parent
        gradient: Gradient {
            GradientStop { position: 0.0; color: Theme.vignetteTop }
            GradientStop { position: 0.72; color: "#6606080D" }
            GradientStop { position: 1.0; color: "transparent" }
        }
    }

    Item {
        id: dragArea
        anchors.left: parent.left
        anchors.right: controlsRow.left
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        anchors.rightMargin: Theme.spaceSm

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
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.leftMargin: Theme.spaceLg
            anchors.topMargin: 12
            spacing: Theme.spaceSm

            Rectangle {
                width: 7
                height: 7
                radius: 3.5
                color: Theme.accent
            }

            Label {
                Layout.fillWidth: true
                text: bar.windowTitle
                color: Theme.textPrimary
                font.pixelSize: 13
                font.weight: Font.Medium
                elide: Text.ElideRight
            }
        }
    }

    RowLayout {
        id: controlsRow
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.rightMargin: Theme.spaceMd
        anchors.topMargin: 8
        spacing: 2

        IconButton {
            visible: !bar.miniMode
            iconName: "library"
            buttonSize: 30
            iconSize: 16
            active: bar.libraryOpen
            toolTipText: bar.libraryOpen ? "Back to Player (H)" : "Cinema Library Hub (H)"
            onClicked: bar.toggleLibrary()
        }

        IconButton {
            iconName: "pin"
            buttonSize: 30
            iconSize: 16
            active: bar.alwaysOnTop
            toolTipText: bar.alwaysOnTop ? "Unpin Window (T)" : "Pin Always on Top (T)"
            onClicked: bar.toggleAlwaysOnTop()
        }

        IconButton {
            iconName: "mini"
            buttonSize: 30
            iconSize: 16
            active: bar.miniMode
            toolTipText: bar.miniMode ? "Exit Mini-Player (Ctrl+M)" : "Mini-Player (Ctrl+M)"
            onClicked: bar.toggleMiniMode()
        }

        Rectangle {
            Layout.leftMargin: 4
            Layout.rightMargin: 4
            width: 1
            height: 14
            color: "#28FFFFFF"
        }

        IconButton {
            iconName: "minimize"
            buttonSize: 30
            iconSize: 16
            toolTipText: "Minimize"
            onClicked: bar.targetWindow.showMinimized()
        }

        IconButton {
            visible: !bar.miniMode
            iconName: bar.isMaximized || bar.isFullscreen ? "restore" : "maximize"
            buttonSize: 30
            iconSize: 15
            toolTipText: bar.isMaximized || bar.isFullscreen ? "Restore" : "Maximize"
            onClicked: bar.toggleMaximize()
        }

        IconButton {
            iconName: "close"
            buttonSize: 30
            iconSize: 16
            dangerHover: true
            toolTipText: "Close"
            onClicked: bar.targetWindow.close()
        }
    }
}
