import QtQuick
import QtQuick.Controls
import SourceMediaPlayer

Button {
    id: btn

    property bool accented: false
    property bool active: false
    property bool dangerHover: false
    property bool compact: false
    property string toolTipText: ""

    focusPolicy: Qt.NoFocus
    implicitHeight: compact ? 28 : 32
    implicitWidth: Math.max(compact ? 30 : 48, btnLabel.implicitWidth + (compact ? 14 : 20))

    ToolTip.visible: hovered && toolTipText.length > 0
    ToolTip.delay: 450
    ToolTip.text: toolTipText

    contentItem: Label {
        id: btnLabel
        text: btn.text
        color: btn.enabled ? Theme.textPrimary : Theme.textSecondary
        font.pixelSize: btn.compact ? 11 : 12
        font.weight: Font.Medium
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
    }

    background: Rectangle {
        radius: btn.compact ? 8 : Theme.radiusControl
        border.width: btn.active ? 1 : 0
        border.color: btn.active ? Theme.accent : "transparent"
        color: {
            if (!btn.enabled) return "#12FFFFFF"
            if (btn.dangerHover && btn.hovered) return Theme.dangerHover
            if (btn.accented) return btn.hovered ? Theme.accentHover : Theme.accent
            if (btn.active) return btn.hovered ? "#443B82F6" : Theme.activePill
            return btn.hovered ? Theme.surfaceHover : "#18FFFFFF"
        }
        Behavior on color { ColorAnimation { duration: Theme.animFast } }
    }
}
