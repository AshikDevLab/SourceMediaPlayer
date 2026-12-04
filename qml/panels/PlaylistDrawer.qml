import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import SourceMediaPlayer

Rectangle {
    id: drawer

    required property PlaylistModel playlistModel
    property bool opened: false

    readonly property bool interacting: drawerHover.hovered || searchField.activeFocus

    signal openFolderRequested()
    signal loadPlaylistRequested()
    signal savePlaylistRequested()
    signal closeRequested()

    width: Math.min(340, parent ? parent.width - Theme.spaceLg * 2 : 340)
    radius: Theme.radiusPill
    color: Theme.drawerGlass
    border.color: Theme.borderGlass
    border.width: 1
    visible: x < (parent ? parent.width + 8 : 9999)

    x: opened && parent ? parent.width - width - Theme.spaceLg : (parent ? parent.width + 20 : 2000)

    Behavior on x {
        NumberAnimation {
            duration: Theme.animNormal
            easing.type: Easing.OutCubic
        }
    }

    HoverHandler {
        id: drawerHover
    }

    // Consume clicks so they don't toggle playback on the video canvas behind.
    MouseArea {
        anchors.fill: parent
        acceptedButtons: Qt.AllButtons
        onWheel: wheel => wheel.accepted = true
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: Theme.spaceMd
        spacing: Theme.spaceSm

        // Drawer header with crisp ghost icon buttons
        RowLayout {
            Layout.fillWidth: true
            spacing: 2

            Label {
                Layout.fillWidth: true
                text: "Playlist (" + drawer.playlistModel.count + ")"
                color: Theme.textPrimary
                font.pixelSize: 14
                font.weight: Font.DemiBold
            }

            Label {
                visible: drawer.playlistModel.scanning
                Layout.rightMargin: 4
                text: "Scanning…"
                color: Theme.accentHover
                font.pixelSize: 11
            }

            IconButton {
                iconName: "shuffle"
                buttonSize: 28
                iconSize: 15
                active: drawer.playlistModel.shuffle
                toolTipText: "Toggle Shuffle"
                onClicked: drawer.playlistModel.toggleShuffle()
            }

            IconButton {
                iconName: "repeat"
                buttonSize: 28
                iconSize: 15
                active: drawer.playlistModel.repeatMode !== PlaylistModel.RepeatOff
                badgeText: {
                    switch (drawer.playlistModel.repeatMode) {
                    case PlaylistModel.RepeatOne: return "1"
                    case PlaylistModel.RepeatAll: return "∞"
                    default: return ""
                    }
                }
                toolTipText: {
                    switch (drawer.playlistModel.repeatMode) {
                    case PlaylistModel.RepeatOne: return "Repeat: Current"
                    case PlaylistModel.RepeatAll: return "Repeat: All"
                    default: return "Repeat: Off"
                    }
                }
                onClicked: drawer.playlistModel.cycleRepeatMode()
            }

            IconButton {
                iconName: "folder-open"
                buttonSize: 28
                iconSize: 15
                toolTipText: "Open Folder"
                onClicked: drawer.openFolderRequested()
            }

            IconButton {
                iconName: "trash"
                buttonSize: 28
                iconSize: 15
                enabled: drawer.playlistModel.count > 0
                toolTipText: "Clear Playlist"
                onClicked: drawer.playlistModel.clear()
            }

            IconButton {
                iconName: "close"
                buttonSize: 28
                iconSize: 15
                toolTipText: "Close Drawer (L)"
                onClicked: drawer.closeRequested()
            }
        }

        // Filter & M3U actions
        RowLayout {
            Layout.fillWidth: true
            spacing: 4

            TextField {
                id: searchField
                Layout.fillWidth: true
                placeholderText: "Filter media…"
                placeholderTextColor: Theme.textSecondary
                color: Theme.textPrimary
                font.pixelSize: 12
                selectByMouse: true
                leftPadding: 10
                rightPadding: 10
                topPadding: 7
                bottomPadding: 7

                background: Rectangle {
                    radius: 8
                    color: "#1CFFFFFF"
                    border.color: searchField.activeFocus ? Theme.accent : Theme.borderSubtle
                    border.width: 1
                }
            }

            HudButton {
                compact: true
                text: "M3U"
                toolTipText: "Open .m3u / .m3u8 Playlist or IPTV list"
                onClicked: drawer.loadPlaylistRequested()
            }

            HudButton {
                compact: true
                enabled: drawer.playlistModel.count > 0
                text: "Save"
                toolTipText: "Save Playlist as .m3u"
                onClicked: drawer.savePlaylistRequested()
            }
        }

        // Virtualized playlist list
        ListView {
            id: listView
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            spacing: 3
            model: drawer.playlistModel

            ScrollBar.vertical: ScrollBar {
                policy: ScrollBar.AsNeeded
            }

            Label {
                anchors.centerIn: parent
                visible: drawer.playlistModel.count === 0
                text: "Playlist is empty.\nDrop files or open a folder."
                horizontalAlignment: Text.AlignHCenter
                color: Theme.textSecondary
                font.pixelSize: 12
            }

            delegate: Rectangle {
                id: rowItem

                required property string title
                required property bool isCurrent
                required property int itemIndex

                readonly property string needle: searchField.text.trim().toLowerCase()
                readonly property bool matchesFilter: needle.length === 0
                    || title.toLowerCase().indexOf(needle) !== -1

                visible: matchesFilter
                width: listView.width - 8
                height: matchesFilter ? 40 : 0
                radius: 8
                color: {
                    if (isCurrent) return Theme.activePill
                    if (rowHover.hovered) return Theme.ghostHover
                    return "transparent"
                }
                border.width: isCurrent ? 1 : 0
                border.color: isCurrent ? Theme.accent : "transparent"

                HoverHandler {
                    id: rowHover
                }

                Rectangle {
                    visible: rowItem.isCurrent
                    anchors.left: parent.left
                    anchors.verticalCenter: parent.verticalCenter
                    anchors.leftMargin: 4
                    width: 3
                    height: 20
                    radius: 2
                    color: Theme.accent
                }

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: rowItem.isCurrent ? 14 : 10
                    anchors.rightMargin: 6
                    spacing: 6

                    Label {
                        text: (rowItem.itemIndex + 1) + "."
                        color: Theme.textSecondary
                        font.pixelSize: 11
                        font.family: "monospace"
                    }

                    Label {
                        Layout.fillWidth: true
                        text: rowItem.title
                        color: rowItem.isCurrent ? Theme.textPrimary : "#E2E8F0"
                        font.pixelSize: 12
                        font.weight: rowItem.isCurrent ? Font.DemiBold : Font.Normal
                        elide: Text.ElideRight
                    }

                    Button {
                        visible: rowHover.hovered && rowItem.itemIndex > 0
                        focusPolicy: Qt.NoFocus
                        implicitWidth: 20
                        implicitHeight: 22
                        ToolTip.visible: hovered
                        ToolTip.text: "Move Up"
                        onClicked: drawer.playlistModel.moveItem(rowItem.itemIndex, rowItem.itemIndex - 1)
                        contentItem: Label {
                            text: "▲"
                            color: Theme.textSecondary
                            font.pixelSize: 9
                            horizontalAlignment: Text.AlignHCenter
                            verticalAlignment: Text.AlignVCenter
                        }
                        background: Rectangle {
                            radius: 4
                            color: parent.hovered ? Theme.ghostHover : "transparent"
                        }
                    }

                    Button {
                        visible: rowHover.hovered && rowItem.itemIndex + 1 < drawer.playlistModel.count
                        focusPolicy: Qt.NoFocus
                        implicitWidth: 20
                        implicitHeight: 22
                        ToolTip.visible: hovered
                        ToolTip.text: "Move Down"
                        onClicked: drawer.playlistModel.moveItem(rowItem.itemIndex, rowItem.itemIndex + 1)
                        contentItem: Label {
                            text: "▼"
                            color: Theme.textSecondary
                            font.pixelSize: 9
                            horizontalAlignment: Text.AlignHCenter
                            verticalAlignment: Text.AlignVCenter
                        }
                        background: Rectangle {
                            radius: 4
                            color: parent.hovered ? Theme.ghostHover : "transparent"
                        }
                    }

                    IconButton {
                        visible: rowHover.hovered
                        iconName: "close"
                        buttonSize: 24
                        iconSize: 13
                        dangerHover: true
                        toolTipText: "Remove from playlist"
                        onClicked: drawer.playlistModel.removeAt(rowItem.itemIndex)
                    }
                }

                MouseArea {
                    anchors.fill: parent
                    anchors.rightMargin: rowHover.hovered ? 76 : 0
                    cursorShape: Qt.PointingHandCursor
                    onClicked: drawer.playlistModel.playIndex(rowItem.itemIndex)
                }
            }
        }
    }
}
