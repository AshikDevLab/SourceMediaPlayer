import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import SourceMediaPlayer

Popup {
    id: dialog

    required property HotkeyStore hotkeyStore
    required property SettingsStore settingsStore
    required property MpvController mpvController
    required property HistoryStore historyStore

    signal loadCustomShaderRequested()

    property int activeTab: 0
    property string capturingActionId: ""
    property string statusMessage: ""
    property bool statusError: false

    anchors.centerIn: Overlay.overlay
    width: Math.min(600, parent ? parent.width - 36 : 600)
    height: Math.min(520, parent ? parent.height - 48 : 520)
    modal: true
    focus: true
    padding: Theme.spaceLg
    closePolicy: capturingActionId.length > 0
        ? Popup.NoAutoClose
        : (Popup.CloseOnEscape | Popup.CloseOnPressOutside)

    onOpened: {
        capturingActionId = ""
        statusMessage = ""
        statusError = false
        apiKeyField.text = settingsStore.openSubtitlesApiKey
    }

    function openOnTab(tabIndex) {
        activeTab = tabIndex
        open()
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

        // Header + close button
        RowLayout {
            Layout.fillWidth: true

            Label {
                Layout.fillWidth: true
                text: "Preferences"
                color: Theme.textPrimary
                font.pixelSize: 17
                font.weight: Font.DemiBold
            }

            IconButton {
                iconName: "close"
                buttonSize: 28
                iconSize: 14
                toolTipText: "Close Preferences"
                onClicked: {
                    dialog.capturingActionId = ""
                    dialog.close()
                }
            }
        }

        // Segmented tabs
        Rectangle {
            Layout.fillWidth: true
            height: 36
            radius: 10
            color: "#16FFFFFF"
            border.color: Theme.borderSubtle
            border.width: 1

            RowLayout {
                anchors.fill: parent
                anchors.margins: 3
                spacing: 3

                Repeater {
                    model: ["Hotkeys", "Appearance & Mouse", "Extensions & Shaders", "Online Subtitles"]
                    delegate: Button {
                        required property string modelData
                        required property int index

                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        focusPolicy: Qt.NoFocus
                        onClicked: {
                            dialog.capturingActionId = ""
                            dialog.activeTab = index
                        }

                        contentItem: Label {
                            text: modelData
                            color: dialog.activeTab === index ? "#FFFFFF" : Theme.textSecondary
                            font.pixelSize: 12
                            font.weight: dialog.activeTab === index ? Font.DemiBold : Font.Medium
                            horizontalAlignment: Text.AlignHCenter
                            verticalAlignment: Text.AlignVCenter
                        }

                        background: Rectangle {
                            radius: 7
                            color: dialog.activeTab === index
                                   ? Theme.accent
                                   : (parent.hovered ? Theme.ghostHover : "transparent")
                            Behavior on color { ColorAnimation { duration: Theme.animFast } }
                        }
                    }
                }
            }
        }

        StackLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            currentIndex: dialog.activeTab

            // ================= TAB 0: HOTKEYS =================
            ColumnLayout {
                spacing: Theme.spaceSm

                RowLayout {
                    Layout.fillWidth: true

                    Label {
                        Layout.fillWidth: true
                        text: dialog.capturingActionId.length > 0
                              ? "Press any key combination now (Esc to cancel)…"
                              : "Click a shortcut button to rebind."
                        color: dialog.capturingActionId.length > 0 ? Theme.accentHover : Theme.textSecondary
                        font.pixelSize: 12
                    }

                    HudButton {
                        compact: true
                        text: "Reset Defaults"
                        onClicked: {
                            dialog.capturingActionId = ""
                            dialog.hotkeyStore.resetDefaults()
                            dialog.statusError = false
                            dialog.statusMessage = "Shortcuts restored to defaults."
                        }
                    }
                }

                Label {
                    visible: dialog.statusMessage.length > 0
                    Layout.fillWidth: true
                    text: dialog.statusMessage
                    color: dialog.statusError ? Theme.danger : Theme.badgeEmerald
                    font.pixelSize: 11
                }

                ListView {
                    id: hotkeysList
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    spacing: 4
                    model: dialog.hotkeyStore.actionsModel

                    ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

                    delegate: Rectangle {
                        required property var modelData
                        readonly property bool isCapturing: dialog.capturingActionId === modelData.id

                        width: hotkeysList.width - 8
                        height: 36
                        radius: 8
                        color: isCapturing ? "#263B82F6" : "#12FFFFFF"
                        border.color: isCapturing ? Theme.accent : Theme.borderSubtle
                        border.width: 1

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 12
                            anchors.rightMargin: 8
                            spacing: Theme.spaceSm

                            Label {
                                Layout.fillWidth: true
                                text: modelData.label
                                color: Theme.textPrimary
                                font.pixelSize: 12
                                elide: Text.ElideRight
                            }

                            Button {
                                id: keyCaptureBtn
                                focusPolicy: Qt.StrongFocus
                                implicitHeight: 26
                                implicitWidth: Math.max(96, keyLbl.implicitWidth + 20)

                                onClicked: {
                                    if (isCapturing) {
                                        dialog.capturingActionId = ""
                                    } else {
                                        dialog.statusMessage = ""
                                        dialog.capturingActionId = modelData.id
                                        keyCaptureBtn.forceActiveFocus()
                                    }
                                }

                                Keys.onPressed: event => {
                                    if (!isCapturing) {
                                        return
                                    }
                                    event.accepted = true
                                    if (event.key === Qt.Key_Escape && event.modifiers === Qt.NoModifier) {
                                        dialog.capturingActionId = ""
                                        return
                                    }
                                    const seq = dialog.hotkeyStore.formatKeyEvent(event.key, event.modifiers)
                                    if (seq.length === 0) {
                                        return
                                    }
                                    const err = dialog.hotkeyStore.setBinding(modelData.id, seq)
                                    if (err.length > 0) {
                                        dialog.statusError = true
                                        dialog.statusMessage = err
                                    } else {
                                        dialog.statusError = false
                                        dialog.statusMessage = modelData.label + " bound to " + seq
                                    }
                                    dialog.capturingActionId = ""
                                }

                                contentItem: Label {
                                    id: keyLbl
                                    text: isCapturing ? "Press Key…" : modelData.sequence
                                    color: isCapturing ? Theme.accentHover : Theme.textPrimary
                                    font.pixelSize: 11
                                    font.family: "monospace"
                                    horizontalAlignment: Text.AlignHCenter
                                    verticalAlignment: Text.AlignVCenter
                                }

                                background: Rectangle {
                                    radius: 6
                                    color: isCapturing
                                           ? Theme.activePill
                                           : (keyCaptureBtn.hovered ? Theme.ghostHover : "#1FFFFFFF")
                                    border.color: isCapturing ? Theme.accent : Theme.borderSubtle
                                    border.width: 1
                                }
                            }
                        }
                    }
                }
            }

            // ================= TAB 1: APPEARANCE & MOUSE =================
            ColumnLayout {
                spacing: Theme.spaceMd

                Rectangle {
                    Layout.fillWidth: true
                    implicitHeight: accentCol.implicitHeight + Theme.spaceLg
                    radius: Theme.radiusControl
                    color: "#12FFFFFF"
                    border.color: Theme.borderSubtle
                    border.width: 1

                    ColumnLayout {
                        id: accentCol
                        anchors.fill: parent
                        anchors.margins: Theme.spaceMd
                        spacing: Theme.spaceSm

                        Label {
                            text: "Control Theme Accent"
                            color: Theme.textPrimary
                            font.pixelSize: 13
                            font.weight: Font.DemiBold
                        }

                        Label {
                            Layout.fillWidth: true
                            wrapMode: Text.WordWrap
                            text: "Choose the signature highlight color for playback controls, seekbar, and active pills."
                            color: Theme.textSecondary
                            font.pixelSize: 12
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 6

                            Repeater {
                                model: [
                                    { id: "blue", label: "Blue", hex: "#3B82F6" },
                                    { id: "amber", label: "Amber", hex: "#F59E0B" },
                                    { id: "emerald", label: "Emerald", hex: "#10B981" },
                                    { id: "crimson", label: "Crimson", hex: "#EF4444" },
                                    { id: "violet", label: "Violet", hex: "#8B5CF6" }
                                ]
                                delegate: Button {
                                    id: accentBtn
                                    required property var modelData
                                    readonly property bool isSelected: dialog.settingsStore.themeAccent === modelData.id

                                    Layout.fillWidth: true
                                    implicitHeight: 34
                                    focusPolicy: Qt.NoFocus
                                    onClicked: dialog.settingsStore.setThemeAccent(modelData.id)

                                    contentItem: RowLayout {
                                        spacing: 6
                                        Item { Layout.fillWidth: true }
                                        Rectangle {
                                            width: 10
                                            height: 10
                                            radius: 5
                                            color: accentBtn.modelData.hex
                                        }
                                        Label {
                                            text: accentBtn.modelData.label
                                            color: accentBtn.isSelected ? "#FFFFFF" : Theme.textSecondary
                                            font.pixelSize: 11
                                            font.weight: accentBtn.isSelected ? Font.DemiBold : Font.Normal
                                        }
                                        Item { Layout.fillWidth: true }
                                    }

                                    background: Rectangle {
                                        radius: 8
                                        color: accentBtn.isSelected
                                               ? Theme.activePill
                                               : (accentBtn.hovered ? Theme.ghostHover : "#18FFFFFF")
                                        border.color: accentBtn.isSelected ? Theme.accent : Theme.borderSubtle
                                        border.width: 1
                                    }
                                }
                            }
                        }
                    }
                }

                Rectangle {
                    Layout.fillWidth: true
                    implicitHeight: mouseCol.implicitHeight + Theme.spaceLg
                    radius: Theme.radiusControl
                    color: "#12FFFFFF"
                    border.color: Theme.borderSubtle
                    border.width: 1

                    ColumnLayout {
                        id: mouseCol
                        anchors.fill: parent
                        anchors.margins: Theme.spaceMd
                        spacing: Theme.spaceSm

                        Label {
                            text: "Mouse Wheel Action on Video"
                            color: Theme.textPrimary
                            font.pixelSize: 13
                            font.weight: Font.DemiBold
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 6

                            Repeater {
                                model: [
                                    { id: "volume", label: "Volume ±5%" },
                                    { id: "seek", label: "Seek ±5s" },
                                    { id: "none", label: "Disabled" }
                                ]
                                delegate: HudButton {
                                    required property var modelData
                                    Layout.fillWidth: true
                                    active: dialog.settingsStore.wheelAction === modelData.id
                                    text: modelData.label
                                    onClicked: dialog.settingsStore.setWheelAction(modelData.id)
                                }
                            }
                        }
                    }
                }

                Rectangle {
                    Layout.fillWidth: true
                    implicitHeight: historyCol.implicitHeight + Theme.spaceLg
                    radius: Theme.radiusControl
                    color: "#12FFFFFF"
                    border.color: Theme.borderSubtle
                    border.width: 1

                    ColumnLayout {
                        id: historyCol
                        anchors.fill: parent
                        anchors.margins: Theme.spaceMd
                        spacing: Theme.spaceSm

                        Label {
                            text: "Watch History & Resume"
                            color: Theme.textPrimary
                            font.pixelSize: 13
                            font.weight: Font.DemiBold
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: Theme.spaceSm

                            Label {
                                Layout.fillWidth: true
                                wrapMode: Text.WordWrap
                                text: "Wipe all saved playback timestamps and bookmarks."
                                color: Theme.textSecondary
                                font.pixelSize: 12
                            }

                            HudButton {
                                text: "Clear Watch History"
                                onClicked: {
                                    dialog.historyStore.clearHistory()
                                    dialog.statusError = false
                                    dialog.statusMessage = "Watch history and resume positions cleared."
                                }
                            }
                        }

                        Label {
                            visible: dialog.statusMessage.length > 0 && dialog.activeTab === 1
                            text: dialog.statusMessage
                            color: Theme.badgeEmerald
                            font.pixelSize: 11
                        }
                    }
                }

                Item { Layout.fillHeight: true }
            }

            // ================= TAB 2: EXTENSIONS & SHADERS =================
            ColumnLayout {
                spacing: Theme.spaceMd

                Rectangle {
                    Layout.fillWidth: true
                    implicitHeight: scriptsCol.implicitHeight + Theme.spaceLg
                    radius: Theme.radiusControl
                    color: "#12FFFFFF"
                    border.color: Theme.borderSubtle
                    border.width: 1

                    ColumnLayout {
                        id: scriptsCol
                        anchors.fill: parent
                        anchors.margins: Theme.spaceMd
                        spacing: Theme.spaceSm

                        Label {
                            text: "mpv Lua / JS User Scripts"
                            color: Theme.textPrimary
                            font.pixelSize: 13
                            font.weight: Font.DemiBold
                        }

                        Label {
                            Layout.fillWidth: true
                            wrapMode: Text.WordWrap
                            text: "Place .lua or .js mpv scripts in the folder below to auto-load them on startup."
                            color: Theme.textSecondary
                            font.pixelSize: 12
                        }

                        Label {
                            Layout.fillWidth: true
                            elide: Text.ElideMiddle
                            text: dialog.settingsStore.scriptsDir
                            color: Theme.accentHover
                            font.pixelSize: 11
                            font.family: "monospace"
                        }

                        RowLayout {
                            HudButton {
                                text: "Open Scripts Folder"
                                accented: true
                                onClicked: dialog.settingsStore.openScriptsFolder()
                            }
                            Item { Layout.fillWidth: true }
                        }
                    }
                }

                Rectangle {
                    Layout.fillWidth: true
                    implicitHeight: shadersCol.implicitHeight + Theme.spaceLg
                    radius: Theme.radiusControl
                    color: "#12FFFFFF"
                    border.color: Theme.borderSubtle
                    border.width: 1

                    ColumnLayout {
                        id: shadersCol
                        anchors.fill: parent
                        anchors.margins: Theme.spaceMd
                        spacing: Theme.spaceSm

                        Label {
                            text: "Custom GLSL Shader (.glsl / .hook)"
                            color: Theme.textPrimary
                            font.pixelSize: 13
                            font.weight: Font.DemiBold
                        }

                        Label {
                            Layout.fillWidth: true
                            wrapMode: Text.WordWrap
                            text: dialog.mpvController.customShaderPath.length > 0
                                  ? dialog.mpvController.customShaderPath
                                  : "Load any mpv-compatible GLSL user shader (e.g. Anime4K or FSRCNNX)."
                            color: dialog.mpvController.customShaderPath.length > 0
                                   ? Theme.badgeEmerald
                                   : Theme.textSecondary
                            font.pixelSize: 11
                            elide: Text.ElideMiddle
                        }

                        RowLayout {
                            spacing: Theme.spaceSm
                            HudButton {
                                text: "Load External .glsl Shader…"
                                onClicked: dialog.loadCustomShaderRequested()
                            }
                            HudButton {
                                visible: dialog.mpvController.customShaderPath.length > 0
                                text: "Clear"
                                onClicked: dialog.mpvController.setShaderPreset("none")
                            }
                            Item { Layout.fillWidth: true }
                        }
                    }
                }

                Item { Layout.fillHeight: true }
            }

            // ================= TAB 3: ONLINE SUBTITLES =================
            ColumnLayout {
                spacing: Theme.spaceMd

                Label {
                    text: "OpenSubtitles.com REST API v1"
                    color: Theme.textPrimary
                    font.pixelSize: 13
                    font.weight: Font.DemiBold
                }

                Label {
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    text: "Enter your free personal API key from opensubtitles.com/consumers to enable one-click online subtitle search and download (Ctrl+Shift+S)."
                    color: Theme.textSecondary
                    font.pixelSize: 12
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: Theme.spaceSm

                    TextField {
                        id: apiKeyField
                        Layout.fillWidth: true
                        echoMode: TextInput.PasswordEchoOnEdit
                        placeholderText: "OpenSubtitles API Key…"
                        placeholderTextColor: Theme.textSecondary
                        color: Theme.textPrimary
                        font.pixelSize: 12
                        font.family: "monospace"
                        leftPadding: 10
                        rightPadding: 10
                        topPadding: 8
                        bottomPadding: 8

                        background: Rectangle {
                            radius: Theme.radiusControl
                            color: "#1CFFFFFF"
                            border.color: apiKeyField.activeFocus ? Theme.accent : Theme.borderSubtle
                            border.width: 1
                        }
                    }

                    HudButton {
                        text: "Save Key"
                        accented: true
                        onClicked: {
                            dialog.settingsStore.setOpenSubtitlesApiKey(apiKeyField.text)
                            dialog.statusError = false
                            dialog.statusMessage = "OpenSubtitles API key saved."
                        }
                    }
                }

                Label {
                    visible: dialog.statusMessage.length > 0 && dialog.activeTab === 3
                    text: dialog.statusMessage
                    color: Theme.badgeEmerald
                    font.pixelSize: 11
                }

                Item { Layout.fillHeight: true }
            }
        }
    }
}
