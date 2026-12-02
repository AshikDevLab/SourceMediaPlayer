pragma Singleton
import QtQuick

QtObject {
    readonly property color background: "#0A0B0E"
    readonly property color surfaceGlass: "#CC12151C"
    readonly property color hudGlass: "#BD10131B"
    readonly property color surfaceElevated: "#E61B202B"
    readonly property color drawerGlass: "#E610131B"
    readonly property color popupGlass: "#F4141822"
    readonly property color vignetteTop: "#CC06080D"
    readonly property color vignetteBottom: "#E006080D"
    readonly property color surfaceHover: "#26FFFFFF"
    readonly property color ghostHover: "#22FFFFFF"
    readonly property color ghostPressed: "#34FFFFFF"
    readonly property color activePill: "#383B82F6"
    readonly property color borderSubtle: "#22FFFFFF"
    readonly property color borderGlass: "#20FFFFFF"
    readonly property color accent: "#3B82F6"
    readonly property color accentHover: "#60A5FA"
    readonly property color boostWarning: "#F59E0B"
    readonly property color badgeEmerald: "#34D399"
    readonly property color danger: "#EF4444"
    readonly property color dangerHover: "#DC2626"
    readonly property color textPrimary: "#F8FAFC"
    readonly property color textSecondary: "#94A3B8"
    readonly property color trackBackground: "#38FFFFFF"
    readonly property color chapterTick: "#99FFFFFF"

    readonly property int radiusPill: 18
    readonly property int radiusControl: 10
    readonly property int radiusCard: 18

    readonly property int spaceXs: 4
    readonly property int spaceSm: 8
    readonly property int spaceMd: 12
    readonly property int spaceLg: 18
    readonly property int spaceXl: 24

    readonly property int animFast: 140
    readonly property int animNormal: 240
}
