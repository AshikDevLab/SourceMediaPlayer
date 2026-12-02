pragma Singleton
import QtQuick

QtObject {
    readonly property color background: "#0A0B0E"
    readonly property color surfaceGlass: "#CC12151C"
    readonly property color surfaceElevated: "#E61B202B"
    readonly property color drawerGlass: "#E010131A"
    readonly property color popupGlass: "#F2151923"
    readonly property color surfaceHover: "#28FFFFFF"
    readonly property color activePill: "#333B82F6"
    readonly property color borderSubtle: "#26FFFFFF"
    readonly property color accent: "#3B82F6"
    readonly property color accentHover: "#60A5FA"
    readonly property color boostWarning: "#F59E0B"
    readonly property color danger: "#EF4444"
    readonly property color dangerHover: "#DC2626"
    readonly property color textPrimary: "#F8FAFC"
    readonly property color textSecondary: "#94A3B8"
    readonly property color trackBackground: "#38FFFFFF"
    readonly property color chapterTick: "#99FFFFFF"

    readonly property int radiusPill: 16
    readonly property int radiusControl: 10
    readonly property int radiusCard: 20

    readonly property int spaceXs: 4
    readonly property int spaceSm: 8
    readonly property int spaceMd: 12
    readonly property int spaceLg: 18
    readonly property int spaceXl: 24

    readonly property int animFast: 140
    readonly property int animNormal: 240
}
