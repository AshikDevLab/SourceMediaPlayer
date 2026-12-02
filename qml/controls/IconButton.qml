import QtQuick
import QtQuick.Controls
import SourceMediaPlayer

Button {
    id: btn

    property string iconName: ""
    property int iconSize: 18
    property int buttonSize: 34
    property bool circular: false
    property bool accented: false
    property bool active: false
    property color activeColor: Theme.accentHover
    property bool dangerHover: false
    property bool badgeDot: false
    property color badgeDotColor: Theme.badgeEmerald
    property string badgeText: ""
    property string toolTipText: ""

    focusPolicy: Qt.NoFocus
    display: AbstractButton.IconOnly
    implicitWidth: buttonSize
    implicitHeight: buttonSize
    padding: 0

    icon.source: iconName.length > 0 ? Qt.resolvedUrl("icons/" + iconName + ".svg") : ""
    icon.width: iconSize
    icon.height: iconSize
    icon.color: {
        if (!btn.enabled) return "#55F8FAFC"
        if (btn.accented) return "#FFFFFF"
        if (btn.active) return btn.activeColor
        if (btn.hovered) return "#FFFFFF"
        return "#E2E8F0"
    }

    ToolTip.visible: hovered && toolTipText.length > 0
    ToolTip.delay: 420
    ToolTip.text: toolTipText

    background: Rectangle {
        radius: btn.circular ? width / 2 : 10
        color: {
            if (!btn.enabled) return "transparent"
            if (btn.dangerHover && btn.hovered) return Theme.dangerHover
            if (btn.accented) {
                if (btn.down) return "#2563EB"
                return btn.hovered ? Theme.accentHover : Theme.accent
            }
            if (btn.down) return Theme.ghostPressed
            if (btn.active) return btn.hovered ? "#483B82F6" : Theme.activePill
            return btn.hovered ? Theme.ghostHover : "transparent"
        }
        Behavior on color { ColorAnimation { duration: Theme.animFast } }
    }

    // Subtle status dot (e.g. bookmarks present)
    Rectangle {
        visible: btn.badgeDot && btn.badgeText.length === 0
        anchors.top: parent.top
        anchors.right: parent.right
        anchors.topMargin: 5
        anchors.rightMargin: 5
        width: 6
        height: 6
        radius: 3
        color: btn.badgeDotColor
    }

    // Compact numeric badge (e.g. playlist count)
    Rectangle {
        visible: btn.badgeText.length > 0
        anchors.top: parent.top
        anchors.right: parent.right
        anchors.topMargin: 2
        anchors.rightMargin: 1
        height: 13
        width: Math.max(15, badgeLbl.implicitWidth + 6)
        radius: 6.5
        color: btn.active ? Theme.accent : "#AA1E293B"
        border.color: "#33FFFFFF"
        border.width: 1

        Label {
            id: badgeLbl
            anchors.centerIn: parent
            text: btn.badgeText
            color: "#FFFFFF"
            font.pixelSize: 9
            font.weight: Font.Bold
        }
    }
}
