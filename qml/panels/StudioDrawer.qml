import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import SourceMediaPlayer

Rectangle {
    id: drawer

    required property MpvController mpvController
    property bool opened: false
    property int activeTab: 0

    readonly property bool interacting: drawerHover.hovered

    signal openSubtitleRequested()
    signal openCustomShaderRequested()
    signal closeRequested()

    width: Math.min(368, parent ? parent.width - Theme.spaceLg * 2 : 368)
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

    // Consume clicks/wheel so they don't hit video canvas behind.
    MouseArea {
        anchors.fill: parent
        acceptedButtons: Qt.AllButtons
        onWheel: wheel => wheel.accepted = true
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: Theme.spaceMd
        spacing: Theme.spaceSm

        // Segmented header tabs + close icon
        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.spaceXs

            Rectangle {
                Layout.fillWidth: true
                height: 34
                radius: 10
                color: "#16FFFFFF"
                border.color: Theme.borderSubtle
                border.width: 1

                RowLayout {
                    anchors.fill: parent
                    anchors.margins: 3
                    spacing: 3

                    Repeater {
                        model: ["Video", "Audio", "Subtitles"]
                        delegate: Button {
                            required property string modelData
                            required property int index

                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            focusPolicy: Qt.NoFocus
                            onClicked: drawer.activeTab = index

                            contentItem: Label {
                                text: modelData
                                color: drawer.activeTab === index ? "#FFFFFF" : Theme.textSecondary
                                font.pixelSize: 12
                                font.weight: drawer.activeTab === index ? Font.DemiBold : Font.Medium
                                horizontalAlignment: Text.AlignHCenter
                                verticalAlignment: Text.AlignVCenter
                            }

                            background: Rectangle {
                                radius: 7
                                color: drawer.activeTab === index
                                       ? Theme.accent
                                       : (parent.hovered ? Theme.ghostHover : "transparent")
                                Behavior on color { ColorAnimation { duration: Theme.animFast } }
                            }
                        }
                    }
                }
            }

            IconButton {
                iconName: "close"
                buttonSize: 30
                iconSize: 15
                toolTipText: "Close Studio (E)"
                onClicked: drawer.closeRequested()
            }
        }

        StackLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            currentIndex: drawer.activeTab

            // ================= TAB 0: VIDEO STUDIO =================
            Flickable {
                clip: true
                contentWidth: width
                contentHeight: videoCol.implicitHeight + 8
                boundsBehavior: Flickable.StopAtBounds

                ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

                ColumnLayout {
                    id: videoCol
                    width: parent.width - 6
                    spacing: Theme.spaceSm

                    SectionHeader {
                        title: "Color Picture"
                        onResetClicked: drawer.mpvController.resetVideoStudio()
                    }

                    StudioSlider {
                        label: "Brightness"
                        from: -100; to: 100; stepSize: 1
                        value: drawer.mpvController.brightness
                        displayText: String(drawer.mpvController.brightness)
                        onMovedValue: v => drawer.mpvController.setBrightness(Math.round(v))
                    }
                    StudioSlider {
                        label: "Contrast"
                        from: -100; to: 100; stepSize: 1
                        value: drawer.mpvController.contrast
                        displayText: String(drawer.mpvController.contrast)
                        onMovedValue: v => drawer.mpvController.setContrast(Math.round(v))
                    }
                    StudioSlider {
                        label: "Saturation"
                        from: -100; to: 100; stepSize: 1
                        value: drawer.mpvController.saturation
                        displayText: String(drawer.mpvController.saturation)
                        onMovedValue: v => drawer.mpvController.setSaturation(Math.round(v))
                    }
                    StudioSlider {
                        label: "Gamma"
                        from: -100; to: 100; stepSize: 1
                        value: drawer.mpvController.gamma
                        displayText: String(drawer.mpvController.gamma)
                        onMovedValue: v => drawer.mpvController.setGamma(Math.round(v))
                    }
                    StudioSlider {
                        label: "Hue"
                        from: -100; to: 100; stepSize: 1
                        value: drawer.mpvController.hue
                        displayText: String(drawer.mpvController.hue)
                        onMovedValue: v => drawer.mpvController.setHue(Math.round(v))
                    }

                    SectionDivider {}

                    Label {
                        text: "Aspect Ratio"
                        color: Theme.textSecondary
                        font.pixelSize: 11
                        font.weight: Font.Medium
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 4
                        Repeater {
                            model: ["auto", "16:9", "4:3", "21:9", "1:1"]
                            delegate: PillOption {
                                required property string modelData
                                Layout.fillWidth: true
                                text: modelData === "auto" ? "Auto" : modelData
                                selected: drawer.mpvController.aspectRatio === modelData
                                onClicked: drawer.mpvController.setAspectRatio(modelData)
                            }
                        }
                    }

                    StudioSlider {
                        label: "Zoom"
                        from: -0.5; to: 2.0; stepSize: 0.05
                        value: drawer.mpvController.videoZoom
                        displayText: (drawer.mpvController.videoZoom >= 0 ? "+" : "")
                                     + Math.round(drawer.mpvController.videoZoom * 100) + "%"
                        onMovedValue: v => drawer.mpvController.setVideoZoom(v)
                    }

                    StudioSlider {
                        label: "Pan X"
                        from: -1.0; to: 1.0; stepSize: 0.05
                        value: drawer.mpvController.videoPanX
                        displayText: (drawer.mpvController.videoPanX >= 0 ? "+" : "")
                                     + Math.round(drawer.mpvController.videoPanX * 100) + "%"
                        onMovedValue: v => drawer.mpvController.setVideoPanX(v)
                    }

                    StudioSlider {
                        label: "Pan Y"
                        from: -1.0; to: 1.0; stepSize: 0.05
                        value: drawer.mpvController.videoPanY
                        displayText: (drawer.mpvController.videoPanY >= 0 ? "+" : "")
                                     + Math.round(drawer.mpvController.videoPanY * 100) + "%"
                        onMovedValue: v => drawer.mpvController.setVideoPanY(v)
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 6
                        PillOption {
                            Layout.fillWidth: true
                            text: "Rotate " + drawer.mpvController.videoRotate + "°"
                            selected: drawer.mpvController.videoRotate !== 0
                            onClicked: drawer.mpvController.rotateClockwise()
                        }
                        PillOption {
                            Layout.fillWidth: true
                            text: "Flip H"
                            selected: drawer.mpvController.flipHorizontal
                            onClicked: drawer.mpvController.setFlipHorizontal(!drawer.mpvController.flipHorizontal)
                        }
                        PillOption {
                            Layout.fillWidth: true
                            text: "Flip V"
                            selected: drawer.mpvController.flipVertical
                            onClicked: drawer.mpvController.setFlipVertical(!drawer.mpvController.flipVertical)
                        }
                    }

                    SectionDivider {}

                    RowLayout {
                        Layout.fillWidth: true
                        Label {
                            Layout.fillWidth: true
                            text: "Deband (Smooth Gradients)"
                            color: Theme.textPrimary
                            font.pixelSize: 12
                        }
                        Switch {
                            focusPolicy: Qt.NoFocus
                            checked: drawer.mpvController.deband
                            onToggled: drawer.mpvController.setDeband(checked)
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        Label {
                            Layout.fillWidth: true
                            text: "Deinterlace (TV / DVD)"
                            color: Theme.textPrimary
                            font.pixelSize: 12
                        }
                        Switch {
                            focusPolicy: Qt.NoFocus
                            checked: drawer.mpvController.deinterlace
                            onToggled: drawer.mpvController.setDeinterlace(checked)
                        }
                    }

                    Label {
                        text: "HDR Tone-Mapping"
                        color: Theme.textSecondary
                        font.pixelSize: 11
                        font.weight: Font.Medium
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 4
                        Repeater {
                            model: [
                                { id: "auto", label: "Auto" },
                                { id: "bt.2446a", label: "BT.2446a" },
                                { id: "hable", label: "Hable" },
                                { id: "clip", label: "Clip" }
                            ]
                            delegate: PillOption {
                                required property var modelData
                                Layout.fillWidth: true
                                text: modelData.label
                                selected: drawer.mpvController.toneMapping === modelData.id
                                onClicked: drawer.mpvController.setToneMapping(modelData.id)
                            }
                        }
                    }

                    Label {
                        text: "Video Decoder"
                        color: Theme.textSecondary
                        font.pixelSize: 11
                        font.weight: Font.Medium
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 4
                        Repeater {
                            model: [
                                { id: "auto-safe", label: "Auto HW" },
                                { id: "auto-copy", label: "HW Copy" },
                                { id: "no", label: "Software CPU" }
                            ]
                            delegate: PillOption {
                                required property var modelData
                                Layout.fillWidth: true
                                text: modelData.label
                                selected: drawer.mpvController.hwdecMode === modelData.id
                                onClicked: drawer.mpvController.setHwdecMode(modelData.id)
                            }
                        }
                    }

                    Label {
                        text: "GLSL Shader Preset"
                        color: Theme.textSecondary
                        font.pixelSize: 11
                        font.weight: Font.Medium
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 4
                        Repeater {
                            model: [
                                { id: "none", label: "Original" },
                                { id: "cinema_sharpen", label: "Cinema Sharpen" },
                                { id: "vivid_detail", label: "Vivid Detail" }
                            ]
                            delegate: PillOption {
                                required property var modelData
                                Layout.fillWidth: true
                                text: modelData.label
                                selected: drawer.mpvController.shaderPreset === modelData.id
                                onClicked: drawer.mpvController.setShaderPreset(modelData.id)
                            }
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 6

                        PillOption {
                            Layout.fillWidth: true
                            selected: drawer.mpvController.shaderPreset === "custom"
                            text: drawer.mpvController.customShaderPath.length > 0
                                  ? ("Custom: " + drawer.mpvController.customShaderPath.split("/").pop())
                                  : "Load Custom .glsl…"
                            onClicked: drawer.openCustomShaderRequested()
                        }

                        PillOption {
                            visible: drawer.mpvController.shaderPreset === "custom"
                            text: "Clear"
                            onClicked: drawer.mpvController.setShaderPreset("none")
                        }
                    }
                }
            }

            // ================= TAB 1: AUDIO STUDIO =================
            Flickable {
                clip: true
                contentWidth: width
                contentHeight: audioCol.implicitHeight + 8
                boundsBehavior: Flickable.StopAtBounds

                ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

                ColumnLayout {
                    id: audioCol
                    width: parent.width - 6
                    spacing: Theme.spaceSm

                    SectionHeader {
                        title: "10-Band Equalizer"
                        onResetClicked: drawer.mpvController.resetAudioStudio()
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 4
                        Repeater {
                            model: [
                                { id: "flat", label: "Flat" },
                                { id: "cinema", label: "Cinema" },
                                { id: "vocal", label: "Vocal" },
                                { id: "night", label: "Night" },
                                { id: "bass", label: "Bass" }
                            ]
                            delegate: PillOption {
                                required property var modelData
                                Layout.fillWidth: true
                                text: modelData.label
                                selected: drawer.mpvController.eqPreset === modelData.id
                                onClicked: drawer.mpvController.applyEqPreset(modelData.id)
                            }
                        }
                    }

                    // 10-band vertical EQ rack
                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 196
                        radius: 10
                        color: "#14FFFFFF"
                        border.color: Theme.borderSubtle
                        border.width: 1

                        RowLayout {
                            anchors.fill: parent
                            anchors.margins: 8
                            spacing: 2

                            Repeater {
                                model: ["31", "62", "125", "250", "500", "1k", "2k", "4k", "8k", "16k"]
                                delegate: ColumnLayout {
                                    required property string modelData
                                    required property int index

                                    readonly property real bandGain: drawer.mpvController.eqBands.length > index
                                        ? drawer.mpvController.eqBands[index]
                                        : 0.0

                                    Layout.fillWidth: true
                                    Layout.fillHeight: true
                                    spacing: 2

                                    Label {
                                        Layout.alignment: Qt.AlignHCenter
                                        text: (bandGain > 0 ? "+" : "") + bandGain.toFixed(0)
                                        color: Math.abs(bandGain) >= 0.5 ? Theme.accentHover : Theme.textSecondary
                                        font.pixelSize: 9
                                        font.family: "monospace"
                                    }

                                    Slider {
                                        id: eqSlider
                                        Layout.alignment: Qt.AlignHCenter
                                        Layout.fillHeight: true
                                        orientation: Qt.Vertical
                                        focusPolicy: Qt.NoFocus
                                        from: -12.0
                                        to: 12.0
                                        stepSize: 0.5

                                        Binding {
                                            target: eqSlider
                                            property: "value"
                                            value: bandGain
                                            when: !eqSlider.pressed
                                        }

                                        onMoved: drawer.mpvController.setEqBand(index, value)

                                        background: Rectangle {
                                            x: eqSlider.leftPadding + eqSlider.availableWidth / 2 - width / 2
                                            y: eqSlider.topPadding
                                            width: 3
                                            height: eqSlider.availableHeight
                                            radius: 1.5
                                            color: Theme.trackBackground
                                        }

                                        handle: Rectangle {
                                            x: eqSlider.leftPadding + eqSlider.availableWidth / 2 - width / 2
                                            y: eqSlider.topPadding + eqSlider.visualPosition * (eqSlider.availableHeight - height)
                                            width: 11
                                            height: 11
                                            radius: 5.5
                                            color: eqSlider.pressed ? Theme.accentHover : "#FFFFFF"
                                        }
                                    }

                                    Label {
                                        Layout.alignment: Qt.AlignHCenter
                                        text: modelData
                                        color: Theme.textSecondary
                                        font.pixelSize: 9
                                    }
                                }
                            }
                        }
                    }

                    SectionDivider {}

                    RowLayout {
                        Layout.fillWidth: true
                        Label {
                            Layout.fillWidth: true
                            text: "Loudness Normalization"
                            color: Theme.textPrimary
                            font.pixelSize: 12
                        }
                        Switch {
                            focusPolicy: Qt.NoFocus
                            checked: drawer.mpvController.loudnessNorm
                            onToggled: drawer.mpvController.setLoudnessNorm(checked)
                        }
                    }

                    Label {
                        text: "ReplayGain"
                        color: Theme.textSecondary
                        font.pixelSize: 11
                        font.weight: Font.Medium
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 4
                        Repeater {
                            model: [
                                { id: "no", label: "Off" },
                                { id: "track", label: "Track" },
                                { id: "album", label: "Album" }
                            ]
                            delegate: PillOption {
                                required property var modelData
                                Layout.fillWidth: true
                                text: modelData.label
                                selected: drawer.mpvController.replayGainMode === modelData.id
                                onClicked: drawer.mpvController.setReplayGainMode(modelData.id)
                            }
                        }
                    }

                    Label {
                        text: "Channel Layout"
                        color: Theme.textSecondary
                        font.pixelSize: 11
                        font.weight: Font.Medium
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 4
                        Repeater {
                            model: [
                                { id: "auto", label: "Auto" },
                                { id: "stereo", label: "Stereo" },
                                { id: "5.1", label: "5.1" },
                                { id: "7.1", label: "7.1" }
                            ]
                            delegate: PillOption {
                                required property var modelData
                                Layout.fillWidth: true
                                text: modelData.label
                                selected: drawer.mpvController.audioChannels === modelData.id
                                onClicked: drawer.mpvController.setAudioChannels(modelData.id)
                            }
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        Label {
                            Layout.fillWidth: true
                            text: "HDMI Bitstream Passthrough (AC3/DTS)"
                            color: Theme.textPrimary
                            font.pixelSize: 12
                            elide: Text.ElideRight
                        }
                        Switch {
                            focusPolicy: Qt.NoFocus
                            checked: drawer.mpvController.audioPassthrough
                            onToggled: drawer.mpvController.setAudioPassthrough(checked)
                        }
                    }

                    Label {
                        text: "Audio Sync Delay"
                        color: Theme.textSecondary
                        font.pixelSize: 11
                        font.weight: Font.Medium
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 6
                        PillOption {
                            text: "-50 ms"
                            onClicked: drawer.mpvController.adjustAudioDelay(-0.05)
                        }
                        Label {
                            Layout.fillWidth: true
                            horizontalAlignment: Text.AlignHCenter
                            text: Math.round(drawer.mpvController.audioDelay * 1000) + " ms"
                            color: Theme.textPrimary
                            font.pixelSize: 12
                            font.family: "monospace"
                        }
                        PillOption {
                            text: "+50 ms"
                            onClicked: drawer.mpvController.adjustAudioDelay(0.05)
                        }
                        PillOption {
                            text: "0 ms"
                            onClicked: drawer.mpvController.setAudioDelay(0.0)
                        }
                    }

                    SectionDivider {}

                    Label {
                        text: "Audio Output Device"
                        color: Theme.textSecondary
                        font.pixelSize: 11
                        font.weight: Font.Medium
                    }

                    ComboBox {
                        id: audioDeviceCombo
                        Layout.fillWidth: true
                        implicitHeight: 34
                        focusPolicy: Qt.NoFocus
                        textRole: "label"
                        valueRole: "id"
                        model: drawer.mpvController.audioDevices

                        function syncSelectedDevice() {
                            const target = drawer.mpvController.activeAudioDevice
                            const idx = indexOfValue(target)
                            if (idx >= 0 && currentIndex !== idx) {
                                currentIndex = idx
                            }
                        }

                        Component.onCompleted: syncSelectedDevice()
                        onModelChanged: syncSelectedDevice()
                        onActivated: {
                            if (currentValue !== undefined) {
                                drawer.mpvController.setAudioDevice(String(currentValue))
                            }
                        }

                        Connections {
                            target: drawer.mpvController
                            function onAudioStudioChanged() {
                                audioDeviceCombo.syncSelectedDevice()
                            }
                        }

                        contentItem: Text {
                            leftPadding: 10
                            rightPadding: audioDeviceCombo.indicator.width + 6
                            text: audioDeviceCombo.displayText
                            color: Theme.textPrimary
                            font.pixelSize: 12
                            verticalAlignment: Text.AlignVCenter
                            elide: Text.ElideRight
                        }

                        indicator: Text {
                            x: audioDeviceCombo.width - width - 10
                            y: audioDeviceCombo.topPadding + (audioDeviceCombo.availableHeight - height) / 2
                            text: "▾"
                            color: Theme.textSecondary
                            font.pixelSize: 11
                        }

                        background: Rectangle {
                            implicitHeight: 34
                            radius: Theme.radiusControl
                            color: "#1CFFFFFF"
                            border.color: (audioDeviceCombo.activeFocus || audioDeviceCombo.popup.visible)
                                          ? Theme.accent : Theme.borderSubtle
                            border.width: 1
                        }

                        delegate: ItemDelegate {
                            id: deviceDelegate
                            required property var modelData
                            required property int index

                            width: audioDeviceCombo.popup.width - 8
                            height: 32
                            highlighted: audioDeviceCombo.highlightedIndex === index

                            contentItem: Text {
                                text: deviceDelegate.modelData.label
                                color: (deviceDelegate.highlighted || audioDeviceCombo.currentIndex === deviceDelegate.index)
                                       ? Theme.textPrimary : Theme.textSecondary
                                font.pixelSize: 12
                                font.weight: audioDeviceCombo.currentIndex === deviceDelegate.index ? Font.DemiBold : Font.Normal
                                verticalAlignment: Text.AlignVCenter
                                elide: Text.ElideRight
                            }

                            background: Rectangle {
                                radius: 6
                                color: deviceDelegate.highlighted
                                       ? Theme.surfaceHover
                                       : (audioDeviceCombo.currentIndex === deviceDelegate.index ? Theme.activePill : "transparent")
                            }
                        }

                        popup: Popup {
                            y: audioDeviceCombo.height + 4
                            width: audioDeviceCombo.width
                            implicitHeight: Math.min(220, contentItem.implicitHeight + 8)
                            padding: 4

                            contentItem: ListView {
                                clip: true
                                implicitHeight: contentHeight
                                model: audioDeviceCombo.popup.visible ? audioDeviceCombo.delegateModel : null
                                currentIndex: audioDeviceCombo.highlightedIndex
                                ScrollIndicator.vertical: ScrollIndicator {}
                            }

                            background: Rectangle {
                                radius: Theme.radiusControl
                                color: Theme.popupGlass
                                border.color: Theme.borderGlass
                                border.width: 1
                            }
                        }
                    }
                }
            }

            // ================= TAB 2: SUBTITLE STUDIO (DUAL SUBS) =================
            Flickable {
                clip: true
                contentWidth: width
                contentHeight: subCol.implicitHeight + 8
                boundsBehavior: Flickable.StopAtBounds

                ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

                ColumnLayout {
                    id: subCol
                    width: parent.width - 6
                    spacing: Theme.spaceSm

                    SectionHeader {
                        title: "Dual Subtitles"
                        onResetClicked: drawer.mpvController.resetSubtitleStudio()
                    }

                    Label {
                        text: "Primary Subtitle (Bottom)"
                        color: Theme.textSecondary
                        font.pixelSize: 11
                        font.weight: Font.Medium
                    }

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 3

                        PillOption {
                            Layout.fillWidth: true
                            text: "Off"
                            selected: drawer.mpvController.activeSubtitleId === 0
                            onClicked: drawer.mpvController.setSubtitleTrack(0)
                        }

                        Repeater {
                            model: drawer.mpvController.subtitleTracks
                            delegate: PillOption {
                                required property var modelData
                                Layout.fillWidth: true
                                text: modelData.title
                                selected: drawer.mpvController.activeSubtitleId === modelData.id
                                onClicked: drawer.mpvController.setSubtitleTrack(modelData.id)
                            }
                        }
                    }

                    SectionDivider {}

                    Label {
                        text: "Secondary Subtitle (Top — Dual Sub)"
                        color: Theme.textSecondary
                        font.pixelSize: 11
                        font.weight: Font.Medium
                    }

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 3

                        PillOption {
                            Layout.fillWidth: true
                            text: "Off"
                            selected: drawer.mpvController.activeSecondarySubtitleId === 0
                            onClicked: drawer.mpvController.setSecondarySubtitleTrack(0)
                        }

                        Repeater {
                            model: drawer.mpvController.subtitleTracks
                            delegate: PillOption {
                                required property var modelData
                                Layout.fillWidth: true
                                text: modelData.title
                                selected: drawer.mpvController.activeSecondarySubtitleId === modelData.id
                                onClicked: drawer.mpvController.setSecondarySubtitleTrack(modelData.id)
                            }
                        }
                    }

                    SectionDivider {}

                    Label {
                        text: "Subtitle Timing Offset"
                        color: Theme.textSecondary
                        font.pixelSize: 11
                        font.weight: Font.Medium
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 6
                        PillOption {
                            text: "-0.1 s"
                            onClicked: drawer.mpvController.adjustSubDelay(-0.1)
                        }
                        Label {
                            Layout.fillWidth: true
                            horizontalAlignment: Text.AlignHCenter
                            text: (drawer.mpvController.subDelay >= 0 ? "+" : "")
                                  + drawer.mpvController.subDelay.toFixed(1) + " s"
                            color: Theme.textPrimary
                            font.pixelSize: 12
                            font.family: "monospace"
                        }
                        PillOption {
                            text: "+0.1 s"
                            onClicked: drawer.mpvController.adjustSubDelay(0.1)
                        }
                        PillOption {
                            text: "0.0 s"
                            onClicked: drawer.mpvController.setSubDelay(0.0)
                        }
                    }

                    StudioSlider {
                        label: "Subtitle Scale"
                        from: 0.5; to: 2.0; stepSize: 0.05
                        value: drawer.mpvController.subScale
                        displayText: drawer.mpvController.subScale.toFixed(2) + "x"
                        onMovedValue: v => drawer.mpvController.setSubScale(v)
                    }

                    StudioSlider {
                        label: "Vertical Position"
                        from: 0; to: 100; stepSize: 1
                        value: drawer.mpvController.subPos
                        displayText: drawer.mpvController.subPos + "%"
                        onMovedValue: v => drawer.mpvController.setSubPos(Math.round(v))
                    }

                    SectionDivider {}

                    Label {
                        text: "Subtitle Style (Font & Color)"
                        color: Theme.textSecondary
                        font.pixelSize: 11
                        font.weight: Font.Medium
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 4
                        Repeater {
                            model: [
                                { id: "", label: "Default" },
                                { id: "sans-serif", label: "Sans" },
                                { id: "serif", label: "Serif" },
                                { id: "monospace", label: "Mono" }
                            ]
                            delegate: PillOption {
                                required property var modelData
                                Layout.fillWidth: true
                                text: modelData.label
                                selected: drawer.mpvController.subFont === modelData.id
                                onClicked: drawer.mpvController.setSubFont(modelData.id)
                            }
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 6

                        Label {
                            Layout.fillWidth: true
                            text: "Text Color"
                            color: Theme.textSecondary
                            font.pixelSize: 11
                        }

                        Repeater {
                            model: [
                                { hex: "#FFFFFF", label: "White" },
                                { hex: "#FDE047", label: "Yellow" },
                                { hex: "#67E8F9", label: "Cyan" },
                                { hex: "#E2E8F0", label: "Silver" }
                            ]
                            delegate: Button {
                                id: colorSwatch
                                required property var modelData
                                readonly property bool isSelected: drawer.mpvController.subColor.toUpperCase() === modelData.hex

                                implicitWidth: 26
                                implicitHeight: 26
                                focusPolicy: Qt.NoFocus
                                ToolTip.visible: hovered
                                ToolTip.text: modelData.label
                                onClicked: drawer.mpvController.setSubColor(modelData.hex)

                                background: Rectangle {
                                    radius: 13
                                    color: colorSwatch.modelData.hex
                                    border.width: colorSwatch.isSelected ? 2 : 1
                                    border.color: colorSwatch.isSelected ? Theme.accent : "#55FFFFFF"
                                }
                            }
                        }
                    }

                    StudioSlider {
                        label: "Outline Thickness"
                        from: 0.0; to: 6.0; stepSize: 0.5
                        value: drawer.mpvController.subBorderSize
                        displayText: drawer.mpvController.subBorderSize.toFixed(1) + " px"
                        onMovedValue: v => drawer.mpvController.setSubBorderSize(v)
                    }

                    StudioSlider {
                        label: "Background Box"
                        from: 0.0; to: 1.0; stepSize: 0.05
                        value: drawer.mpvController.subBackOpacity
                        displayText: Math.round(drawer.mpvController.subBackOpacity * 100) + "%"
                        onMovedValue: v => drawer.mpvController.setSubBackOpacity(v)
                    }

                    HudButton {
                        Layout.fillWidth: true
                        Layout.topMargin: Theme.spaceXs
                        text: "Load External Subtitle…"
                        onClicked: drawer.openSubtitleRequested()
                    }
                }
            }
        }
    }

    component SectionHeader: RowLayout {
        property string title: ""
        signal resetClicked()

        Layout.fillWidth: true
        Label {
            Layout.fillWidth: true
            text: title
            color: Theme.textPrimary
            font.pixelSize: 13
            font.weight: Font.DemiBold
        }
        PillOption {
            text: "Reset"
            onClicked: resetClicked()
        }
    }

    component SectionDivider: Rectangle {
        Layout.fillWidth: true
        Layout.topMargin: 2
        Layout.bottomMargin: 2
        height: 1
        color: Theme.borderSubtle
    }

    component PillOption: Button {
        id: pill
        property bool selected: false

        focusPolicy: Qt.NoFocus
        implicitHeight: 28
        implicitWidth: Math.max(46, pillLbl.implicitWidth + 16)

        contentItem: Label {
            id: pillLbl
            text: pill.text
            color: pill.selected ? "#FFFFFF" : Theme.textPrimary
            font.pixelSize: 11
            font.weight: pill.selected ? Font.DemiBold : Font.Normal
            elide: Text.ElideRight
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
        }

        background: Rectangle {
            radius: 8
            border.width: pill.selected ? 1 : 0
            border.color: pill.selected ? Theme.accent : "transparent"
            color: pill.selected
                   ? Theme.activePill
                   : (pill.hovered ? Theme.ghostHover : "#16FFFFFF")
            Behavior on color { ColorAnimation { duration: Theme.animFast } }
        }
    }

    component StudioSlider: ColumnLayout {
        id: stSlider
        property string label: ""
        property string displayText: ""
        property real from: 0
        property real to: 100
        property real stepSize: 1
        property real value: 0

        signal movedValue(real v)

        Layout.fillWidth: true
        spacing: 2

        RowLayout {
            Layout.fillWidth: true
            Label {
                Layout.fillWidth: true
                text: stSlider.label
                color: Theme.textSecondary
                font.pixelSize: 11
            }
            Label {
                text: stSlider.displayText
                color: Theme.textPrimary
                font.pixelSize: 11
                font.family: "monospace"
            }
        }

        Slider {
            id: innerSlider
            Layout.fillWidth: true
            focusPolicy: Qt.NoFocus
            from: stSlider.from
            to: stSlider.to
            stepSize: stSlider.stepSize

            Binding {
                target: innerSlider
                property: "value"
                value: stSlider.value
                when: !innerSlider.pressed
            }

            onMoved: stSlider.movedValue(value)

            background: Rectangle {
                x: innerSlider.leftPadding
                y: innerSlider.topPadding + innerSlider.availableHeight / 2 - height / 2
                width: innerSlider.availableWidth
                height: 3
                radius: 1.5
                color: Theme.trackBackground

                Rectangle {
                    width: innerSlider.visualPosition * parent.width
                    height: parent.height
                    radius: 1.5
                    color: Theme.accent
                }
            }

            handle: Rectangle {
                x: innerSlider.leftPadding + innerSlider.visualPosition * (innerSlider.availableWidth - width)
                y: innerSlider.topPadding + innerSlider.availableHeight / 2 - height / 2
                width: 12
                height: 12
                radius: 6
                color: "#FFFFFF"
            }
        }
    }
}
