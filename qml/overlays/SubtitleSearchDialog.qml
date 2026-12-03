import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import SourceMediaPlayer

Popup {
    id: dialog

    required property MpvController mpvController
    required property SettingsStore settingsStore
    required property SubtitleSearchService subtitleSearchService

    signal openPreferencesRequested()

    anchors.centerIn: Overlay.overlay
    width: Math.min(580, parent ? parent.width - 36 : 580)
    height: Math.min(480, parent ? parent.height - 48 : 480)
    modal: true
    focus: true
    padding: Theme.spaceLg
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside

    function openForCurrentMedia() {
        const seed = mpvController.mediaTitle.length > 0
            ? mpvController.mediaTitle
            : mpvController.currentPath
        queryField.text = subtitleSearchService.suggestQuery(seed)
        open()
        queryField.forceActiveFocus()
    }

    function runSearch() {
        subtitleSearchService.search(
            queryField.text,
            langCombo.currentValue,
            settingsStore.openSubtitlesApiKey)
    }

    Connections {
        target: dialog.subtitleSearchService

        function onSubtitleDownloaded() {
            if (dialog.visible) {
                dialog.close()
            }
        }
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

        RowLayout {
            Layout.fillWidth: true

            Label {
                Layout.fillWidth: true
                text: "Online Subtitle Lookup"
                color: Theme.textPrimary
                font.pixelSize: 16
                font.weight: Font.DemiBold
            }

            HudButton {
                compact: true
                visible: dialog.settingsStore.openSubtitlesApiKey.length === 0
                text: "Set API Key…"
                onClicked: {
                    dialog.close()
                    dialog.openPreferencesRequested()
                }
            }

            IconButton {
                iconName: "close"
                buttonSize: 28
                iconSize: 14
                toolTipText: "Close"
                onClicked: dialog.close()
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.spaceSm

            TextField {
                id: queryField
                Layout.fillWidth: true
                placeholderText: "Movie or episode title…"
                placeholderTextColor: Theme.textSecondary
                color: Theme.textPrimary
                font.pixelSize: 13
                selectByMouse: true
                leftPadding: 10
                rightPadding: 10
                topPadding: 8
                bottomPadding: 8
                onAccepted: dialog.runSearch()

                background: Rectangle {
                    radius: Theme.radiusControl
                    color: "#1CFFFFFF"
                    border.color: queryField.activeFocus ? Theme.accent : Theme.borderSubtle
                    border.width: 1
                }
            }

            ComboBox {
                id: langCombo
                Layout.preferredWidth: 112
                implicitHeight: 34
                textRole: "label"
                valueRole: "code"
                model: [
                    { code: "en", label: "English" },
                    { code: "es", label: "Spanish" },
                    { code: "fr", label: "French" },
                    { code: "de", label: "German" },
                    { code: "ja", label: "Japanese" },
                    { code: "ko", label: "Korean" },
                    { code: "zh", label: "Chinese" },
                    { code: "ar", label: "Arabic" },
                    { code: "hi", label: "Hindi" },
                    { code: "bn", label: "Bengali" },
                    { code: "all", label: "Any" }
                ]

                contentItem: Text {
                    leftPadding: 10
                    rightPadding: langCombo.indicator.width + 6
                    text: langCombo.displayText
                    color: Theme.textPrimary
                    font.pixelSize: 12
                    verticalAlignment: Text.AlignVCenter
                    elide: Text.ElideRight
                }

                indicator: Text {
                    x: langCombo.width - width - 10
                    y: langCombo.topPadding + (langCombo.availableHeight - height) / 2
                    text: "▾"
                    color: Theme.textSecondary
                    font.pixelSize: 11
                }

                background: Rectangle {
                    implicitWidth: 112
                    implicitHeight: 34
                    radius: Theme.radiusControl
                    color: "#1CFFFFFF"
                    border.color: (langCombo.activeFocus || langCombo.popup.visible)
                                  ? Theme.accent : Theme.borderSubtle
                    border.width: 1
                }

                delegate: ItemDelegate {
                    id: langDelegate
                    required property var modelData
                    required property int index

                    width: langCombo.popup.width - 8
                    height: 30
                    highlighted: langCombo.highlightedIndex === index

                    contentItem: Text {
                        text: langDelegate.modelData.label
                        color: (langDelegate.highlighted || langCombo.currentIndex === langDelegate.index)
                               ? Theme.textPrimary : Theme.textSecondary
                        font.pixelSize: 12
                        font.weight: langCombo.currentIndex === langDelegate.index ? Font.DemiBold : Font.Normal
                        verticalAlignment: Text.AlignVCenter
                        elide: Text.ElideRight
                    }

                    background: Rectangle {
                        radius: 6
                        color: langDelegate.highlighted
                               ? Theme.surfaceHover
                               : (langCombo.currentIndex === langDelegate.index ? Theme.activePill : "transparent")
                    }
                }

                popup: Popup {
                    y: langCombo.height + 4
                    width: langCombo.width
                    implicitHeight: Math.min(240, contentItem.implicitHeight + 8)
                    padding: 4

                    contentItem: ListView {
                        clip: true
                        implicitHeight: contentHeight
                        model: langCombo.popup.visible ? langCombo.delegateModel : null
                        currentIndex: langCombo.highlightedIndex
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

            HudButton {
                text: "Search"
                accented: true
                enabled: !dialog.subtitleSearchService.busy && queryField.text.trim().length > 0
                onClicked: dialog.runSearch()
            }
        }

        RowLayout {
            Layout.fillWidth: true
            visible: dialog.subtitleSearchService.busy || dialog.subtitleSearchService.statusMessage.length > 0
            spacing: Theme.spaceSm

            BusyIndicator {
                implicitWidth: 18
                implicitHeight: 18
                running: dialog.subtitleSearchService.busy
                visible: dialog.subtitleSearchService.busy
            }

            Label {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                text: dialog.subtitleSearchService.statusMessage
                color: Theme.textSecondary
                font.pixelSize: 11
            }
        }

        ListView {
            id: resultsList
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            spacing: 4
            model: dialog.subtitleSearchService.results

            ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

            delegate: Rectangle {
                required property var modelData
                width: resultsList.width - 8
                height: 48
                radius: 8
                color: "#14FFFFFF"
                border.color: Theme.borderSubtle
                border.width: 1

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 12
                    anchors.rightMargin: 8
                    spacing: Theme.spaceSm

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 2

                        Label {
                            Layout.fillWidth: true
                            elide: Text.ElideRight
                            text: modelData.release
                            color: Theme.textPrimary
                            font.pixelSize: 12
                            font.weight: Font.Medium
                        }

                        Label {
                            Layout.fillWidth: true
                            elide: Text.ElideRight
                            text: modelData.language
                                  + "  •  " + modelData.downloadCount + " downloads"
                                  + (modelData.hearingImpaired ? "  •  HI" : "")
                            color: Theme.textSecondary
                            font.pixelSize: 10
                        }
                    }

                    HudButton {
                        compact: true
                        accented: true
                        enabled: !dialog.subtitleSearchService.busy
                        text: "Load"
                        onClicked: dialog.subtitleSearchService.downloadSubtitle(
                                       modelData.fileId,
                                       modelData.fileName,
                                       dialog.settingsStore.openSubtitlesApiKey)
                    }
                }
            }
        }
    }
}
