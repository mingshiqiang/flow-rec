import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import QtQuick.Dialogs
import FlowRecClient

Window {
    id: root
    title: qsTr("Settings")
    modality: Qt.ApplicationModal
    flags: Qt.FramelessWindowHint | Qt.Dialog
    width: 680
    height: 600
    color: "transparent"

    readonly property bool isDark: SettingsManager.themeMode === 2
                                   || (SettingsManager.themeMode === 0
                                       && Qt.styleHints.colorScheme === Qt.ColorScheme.Dark)
    Material.theme: isDark ? Material.Dark : Material.Light
    Material.accent: Material.Red

    function open() {
        categoryList.currentIndex = 0
        show()
    }

    // ── Window background ─────────────────────────────────────────────────
    Rectangle {
        id: windowSurface
        anchors.fill: parent
        radius: 10
        color: isDark ? "#1e1e1e" : "#f4f5f7"
        border.color: isDark ? "#383838" : "#d0d0d0"
        border.width: 1
    }

    ColumnLayout {
        parent: windowSurface
        anchors.fill: parent
        spacing: 0

        // ── Custom title bar ──────────────────────────────────────────────
        Rectangle {
            Layout.fillWidth: true
            height: 40
            color: isDark ? "#141414" : "#ffffff"
            radius: 10

            Rectangle {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                height: parent.radius
                color: parent.color
            }

            MouseArea {
                anchors.fill: parent
                property point pressPos: Qt.point(0, 0)
                onPressed: (mouse) => { pressPos = Qt.point(mouse.x, mouse.y) }
                onPositionChanged: (mouse) => {
                    root.x += mouse.x - pressPos.x
                    root.y += mouse.y - pressPos.y
                }
            }

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 16
                anchors.rightMargin: 8
                spacing: 8

                Label {
                    text: qsTr("Settings")
                    font.pixelSize: 14
                    font.bold: true
                    Layout.fillWidth: true
                }

                ToolButton {
                    text: "\u2715"
                    font.pixelSize: 14
                    onClicked: root.close()
                    implicitWidth: 36
                    implicitHeight: 36

                    background: Rectangle {
                        color: parent.hovered ? "#e81123" : "transparent"
                        radius: 2
                    }
                }
            }
        }

        // ── Category list + panel ─────────────────────────────────────────
        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 0

            // ── Category list (left) ──────────────────────────────────────
            Pane {
                Layout.preferredWidth: 160
                Layout.fillHeight: true
                padding: 0
                Material.elevation: 1

                ListView {
                    id: categoryList
                    anchors.fill: parent
                    clip: true
                    currentIndex: 0

                    model: ListModel {
                        id: categoriesModel
                        ListElement { title: qsTr("General") }
                        ListElement { title: qsTr("Video") }
                        ListElement { title: qsTr("Audio") }
                        ListElement { title: qsTr("Camera") }
                        ListElement { title: qsTr("Shortcuts") }
                    }

                    delegate: ItemDelegate {
                        width: ListView.view.width
                        text: model.title
                        highlighted: ListView.isCurrentItem
                        onClicked: categoryList.currentIndex = index
                    }
                }
            }

            // ── Divider ───────────────────────────────────────────────────
            Rectangle {
                Layout.fillHeight: true
                Layout.preferredWidth: 1
                color: Material.dividerColor
            }

            // ── Panel (right) ─────────────────────────────────────────────
            StackLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                currentIndex: categoryList.currentIndex

                // ── General ───────────────────────────────────────────────
                Pane {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    padding: 20

                    ScrollView {
                        anchors.fill: parent
                        contentWidth: availableWidth
                        clip: true

                        ColumnLayout {
                            width: parent.width
                            spacing: 20

                            Label {
                                text: qsTr("General")
                                font.pixelSize: 16
                                font.bold: true
                            }

                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 6

                                Label {
                                    text: qsTr("Save recordings to")
                                    font.pixelSize: 12
                                    opacity: 0.7
                                }

                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: 8

                                    TextField {
                                        id: outputDirField
                                        Layout.fillWidth: true
                                        text: SettingsManager.outputDir
                                        selectByMouse: true
                                        onEditingFinished: SettingsManager.outputDir = text
                                    }

                                    Button {
                                        text: qsTr("Browse...")
                                        onClicked: folderDialog.open()
                                    }
                                }

                                Label {
                                    Layout.fillWidth: true
                                    text: qsTr("Files are named FlowRec_YYYY-MM-DD_HH-MM-SS.<ext>")
                                    font.pixelSize: 11
                                    opacity: 0.5
                                    wrapMode: Text.WordWrap
                                }
                            }

                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 6

                                Label {
                                    text: qsTr("Theme")
                                    font.pixelSize: 12
                                    opacity: 0.7
                                }

                                ComboBox {
                                    id: themeCombo
                                    Layout.preferredWidth: 200
                                    model: [qsTr("Follow System"), qsTr("Light"), qsTr("Dark")]
                                    currentIndex: SettingsManager.themeMode
                                    onActivated: SettingsManager.themeMode = currentIndex
                                }
                            }
                        }
                    }
                }

                // ── Video ──────────────────────────────────────────────────
                Pane {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    padding: 20

                    ScrollView {
                        anchors.fill: parent
                        contentWidth: availableWidth
                        clip: true

                        ColumnLayout {
                            width: parent.width
                            spacing: 20

                            Label {
                                text: qsTr("Video")
                                font.pixelSize: 16
                                font.bold: true
                            }

                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 6

                                Label {
                                    text: qsTr("Container format")
                                    font.pixelSize: 12
                                    opacity: 0.7
                                }

                                ComboBox {
                                    id: formatCombo
                                    Layout.preferredWidth: 200
                                    model: SettingsManager.supportedFormats()
                                    currentIndex: Math.max(0, model.indexOf(SettingsManager.videoFormat))
                                    onActivated: SettingsManager.videoFormat = currentText
                                }

                                Label {
                                    Layout.fillWidth: true
                                    text: qsTr("MP4 has wide playback support; MKV handles crashes more gracefully.")
                                    font.pixelSize: 11
                                    opacity: 0.5
                                    wrapMode: Text.WordWrap
                                }
                            }

                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 6

                                Label {
                                    text: qsTr("Resolution")
                                    font.pixelSize: 12
                                    opacity: 0.7
                                }

                                ComboBox {
                                    id: resolutionCombo
                                    Layout.preferredWidth: 200
                                    model: ["1920 × 1080", "2560 × 1440", "3840 × 2160"]

                                    readonly property var resolutions: [
                                        { w: 1920, h: 1080 },
                                        { w: 2560, h: 1440 },
                                        { w: 3840, h: 2160 }
                                    ]

                                    function syncFromSettings() {
                                        for (var i = 0; i < resolutions.length; ++i) {
                                            if (resolutions[i].w === SettingsManager.captureWidth
                                                    && resolutions[i].h === SettingsManager.captureHeight) {
                                                currentIndex = i
                                                return
                                            }
                                        }
                                        currentIndex = 0
                                    }

                                    Component.onCompleted: syncFromSettings()

                                    onActivated: {
                                        SettingsManager.captureWidth  = resolutions[currentIndex].w
                                        SettingsManager.captureHeight = resolutions[currentIndex].h
                                    }
                                }
                            }

                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 6

                                Label {
                                    text: qsTr("Frame rate")
                                    font.pixelSize: 12
                                    opacity: 0.7
                                }

                                ComboBox {
                                    id: fpsCombo
                                    Layout.preferredWidth: 200
                                    model: ["24 fps", "30 fps", "60 fps", "90 fps", "120 fps"]
                                    readonly property var fpsValues: [24, 30, 60, 90, 120]

                                    function syncFromSettings() {
                                        var idx = fpsValues.indexOf(SettingsManager.fps)
                                        currentIndex = idx >= 0 ? idx : 1
                                    }
                                    Component.onCompleted: syncFromSettings()

                                    onActivated: SettingsManager.fps = fpsValues[currentIndex]
                                }
                            }

                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 6

                                Label {
                                    text: qsTr("Screen capture backend")
                                    font.pixelSize: 12
                                    opacity: 0.7
                                }

                                ComboBox {
                                    id: captureBackendCombo
                                    Layout.preferredWidth: 240
                                    model: [qsTr("GDI (Compatibility)"), qsTr("DXGI (Desktop Duplication)")]
                                    currentIndex: SettingsManager.screenCaptureBackend
                                    onActivated: SettingsManager.screenCaptureBackend = currentIndex
                                }

                                Label {
                                    Layout.fillWidth: true
                                    text: qsTr("DXGI is faster for GPU-composited apps, but captures a single monitor area and may record occluding windows.")
                                    font.pixelSize: 11
                                    opacity: 0.5
                                    wrapMode: Text.WordWrap
                                }
                            }

                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 6

                                Label {
                                    text: qsTr("Camera mode")
                                    font.pixelSize: 12
                                    opacity: 0.7
                                }

                                ComboBox {
                                    id: modeCombo
                                    Layout.preferredWidth: 240
                                    model: [qsTr("Picture-in-Picture"), qsTr("Camera Only")]

                                    function syncFromSettings() {
                                        currentIndex = (SettingsManager.videoSourceMode === 1) ? 1 : 0
                                    }
                                    Component.onCompleted: syncFromSettings()

                                    onActivated: SettingsManager.videoSourceMode = (currentIndex === 0 ? 2 : 1)
                                }

                                Label {
                                    Layout.fillWidth: true
                                    text: qsTr("Takes effect only when camera is enabled on the recording page.")
                                    font.pixelSize: 11
                                    opacity: 0.5
                                    wrapMode: Text.WordWrap
                                }
                            }
                        }
                    }
                }

                // ── Audio ──────────────────────────────────────────────────
                Pane {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    padding: 20

                    ScrollView {
                        anchors.fill: parent
                        contentWidth: availableWidth
                        clip: true

                        ColumnLayout {
                            width: parent.width
                            spacing: 16

                            Label {
                                text: qsTr("Audio")
                                font.pixelSize: 16
                                font.bold: true
                            }

                            Switch {
                                text: qsTr("Capture system audio")
                                checked: SettingsManager.captureSystemAudio
                                onToggled: SettingsManager.captureSystemAudio = checked
                            }

                            Label {
                                Layout.fillWidth: true
                                text: qsTr("Uses \"Stereo Mix\" or \"virtual-audio-capturer\" if available.")
                                font.pixelSize: 11
                                opacity: 0.5
                                wrapMode: Text.WordWrap
                            }

                            Rectangle {
                                Layout.fillWidth: true
                                Layout.preferredHeight: 1
                                color: Material.dividerColor
                            }

                            Switch {
                                id: micSwitch
                                text: qsTr("Capture microphone")
                                checked: SettingsManager.captureMicrophone
                                onToggled: SettingsManager.captureMicrophone = checked
                            }

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 8
                                enabled: micSwitch.checked

                                ComboBox {
                                    id: micCombo
                                    Layout.fillWidth: true
                                    model: [""]

                                    function refresh() {
                                        const devices = SettingsManager.availableMicrophones()
                                        model = devices.length > 0 ? devices : [qsTr("(no devices detected)")]
                                        const saved = SettingsManager.microphoneDevice
                                        const idx = model.indexOf(saved)
                                        currentIndex = idx >= 0 ? idx : 0
                                    }

                                    onActivated: {
                                        if (model.length > 0 && currentText !== qsTr("(no devices detected)")) {
                                            SettingsManager.microphoneDevice = currentText
                                        }
                                    }
                                }

                                Button {
                                    text: qsTr("Refresh")
                                    onClicked: micCombo.refresh()
                                }
                            }

                            Label {
                                Layout.fillWidth: true
                                text: qsTr("Microphone audio is mixed with system audio into a single track.")
                                font.pixelSize: 11
                                opacity: 0.5
                                wrapMode: Text.WordWrap
                            }

                            Component.onCompleted: micCombo.refresh()
                        }
                    }
                }

                // ── Camera ─────────────────────────────────────────────────
                Pane {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    padding: 20

                    ScrollView {
                        anchors.fill: parent
                        contentWidth: availableWidth
                        clip: true

                        ColumnLayout {
                            width: parent.width
                            spacing: 16

                            Label {
                                text: qsTr("Camera")
                                font.pixelSize: 16
                                font.bold: true
                            }

                            Label {
                                Layout.fillWidth: true
                                text: qsTr("Select a camera device for camera-only or picture-in-picture recording.")
                                font.pixelSize: 12
                                opacity: 0.7
                                wrapMode: Text.WordWrap
                            }

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 8

                                ComboBox {
                                    id: camCombo
                                    Layout.fillWidth: true
                                    model: [""]

                                    function refresh() {
                                        const devices = SettingsManager.availableCameras()
                                        model = devices.length > 0 ? devices : [qsTr("(no cameras detected)")]
                                        const saved = SettingsManager.cameraDevice
                                        const idx = model.indexOf(saved)
                                        currentIndex = idx >= 0 ? idx : 0
                                    }

                                    onActivated: {
                                        if (model.length > 0 && currentText !== qsTr("(no cameras detected)")) {
                                            SettingsManager.cameraDevice = currentText
                                        }
                                    }
                                }

                                Button {
                                    text: qsTr("Refresh")
                                    onClicked: camCombo.refresh()
                                }
                            }

                            Label {
                                Layout.fillWidth: true
                                text: qsTr("The selected camera is used when Camera or PiP mode is enabled on the main screen.")
                                font.pixelSize: 11
                                opacity: 0.5
                                wrapMode: Text.WordWrap
                            }

                            Component.onCompleted: camCombo.refresh()
                        }
                    }
                }

                // ── Shortcuts ─────────────────────────────────────────────
                Pane {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    padding: 20

                    ScrollView {
                        anchors.fill: parent
                        contentWidth: availableWidth
                        clip: true

                        ColumnLayout {
                            width: parent.width
                            spacing: 20

                            Label {
                                text: qsTr("Shortcuts")
                                font.pixelSize: 16
                                font.bold: true
                            }

                            Label {
                                Layout.fillWidth: true
                                text: qsTr("Customize the global hotkeys used while recording.")
                                font.pixelSize: 12
                                opacity: 0.7
                                wrapMode: Text.WordWrap
                            }

                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 6

                                Label {
                                    text: qsTr("Start / Stop recording")
                                    font.pixelSize: 12
                                    opacity: 0.7
                                }

                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: 8

                                    TextField {
                                        id: startStopShortcutField
                                        Layout.preferredWidth: 160
                                        text: SettingsManager.startStopShortcut
                                        selectByMouse: true
                                        placeholderText: qsTr("e.g. Ctrl+F9")

                                        onEditingFinished: {
                                            if (text.trim() !== "") {
                                                SettingsManager.startStopShortcut = text.trim()
                                            }
                                        }
                                    }

                                    Button {
                                        text: qsTr("Reset")
                                        onClicked: {
                                            SettingsManager.startStopShortcut = "Ctrl+F9"
                                            startStopShortcutField.text = "Ctrl+F9"
                                        }
                                    }
                                }

                                Label {
                                    Layout.fillWidth: true
                                    text: qsTr("Format: Ctrl/Alt/Shift + key. Examples: Ctrl+F9, Ctrl+Shift+S, Alt+P")
                                    font.pixelSize: 11
                                    opacity: 0.5
                                    wrapMode: Text.WordWrap
                                }
                            }

                            Rectangle {
                                Layout.fillWidth: true
                                Layout.preferredHeight: 1
                                color: Material.dividerColor
                            }

                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 6

                                Label {
                                    text: qsTr("Pause / Resume recording")
                                    font.pixelSize: 12
                                    opacity: 0.7
                                }

                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: 8

                                    TextField {
                                        id: pauseShortcutField
                                        Layout.preferredWidth: 160
                                        text: SettingsManager.pauseShortcut
                                        selectByMouse: true
                                        placeholderText: qsTr("e.g. Ctrl+F10")

                                        onEditingFinished: {
                                            if (text.trim() !== "") {
                                                SettingsManager.pauseShortcut = text.trim()
                                            }
                                        }
                                    }

                                    Button {
                                        text: qsTr("Reset")
                                        onClicked: {
                                            SettingsManager.pauseShortcut = "Ctrl+F10"
                                            pauseShortcutField.text = "Ctrl+F10"
                                        }
                                    }
                                }

                                Label {
                                    Layout.fillWidth: true
                                    text: qsTr("Format: Ctrl/Alt/Shift + key. Examples: Ctrl+F10, Ctrl+Shift+P, Alt+R")
                                    font.pixelSize: 11
                                    opacity: 0.5
                                    wrapMode: Text.WordWrap
                                }
                            }

                            Item { Layout.fillHeight: true }
                        }
                    }
                }
            }
        }
    }

    // ── Folder picker ─────────────────────────────────────────────────────
    FolderDialog {
        id: folderDialog
        title: qsTr("Choose recording folder")
        currentFolder: "file:///" + SettingsManager.outputDir
        onAccepted: {
            const path = SettingsManager.urlToLocalPath(selectedFolder.toString())
            SettingsManager.outputDir = path
            outputDirField.text = path
        }
    }
}
