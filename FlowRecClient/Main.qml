import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import QtQuick.Window
import FlowRecClient

ApplicationWindow {
    id: root
    readonly property int windowRadius: 14

    width: 1000
    height: 400
    visible: true
    title: qsTr("FlowRec V%1").arg(UpdateManager.appVersion)
    flags: Qt.Window | Qt.FramelessWindowHint | Qt.WindowMinimizeHint
    color: "transparent"
    background: Rectangle { color: "transparent" }

    // ── Material theme (follows themeMode setting) ────────────────────────
    // themeMode: 0=Follow System, 1=Light, 2=Dark
    readonly property bool isDark: SettingsManager.themeMode === 2
                                   || (SettingsManager.themeMode === 0
                                       && Qt.styleHints.colorScheme === Qt.ColorScheme.Dark)
    Material.theme: isDark ? Material.Dark : Material.Light
    Material.accent: Material.Red

    // Palette helpers used throughout the new UI.
    readonly property color bodyBg:    isDark ? "#1e1e1e" : "#f4f5f7"
    readonly property color cardBg:    isDark ? "#2a2a2a" : "#ffffff"
    readonly property color subtleBg:  isDark ? "#252525" : "#ececec"
    readonly property color dividerCol: isDark ? "#383838" : "#e2e4e8"
    readonly property color textDim:    isDark ? "#9aa0a6" : "#606468"
    readonly property color startRed:   "#e94a3f"

    // Central timer so both pages can display the running duration.
    property int recordSeconds: 0
    readonly property string recordTimeText: {
        var h = Math.floor(recordSeconds / 3600)
        var m = Math.floor((recordSeconds % 3600) / 60)
        var s = recordSeconds % 60
        return String(h).padStart(2,"0") + ":"
             + String(m).padStart(2,"0") + ":"
             + String(s).padStart(2,"0")
    }

    // Active recording mode (maps 1:1 to CaptureMode in C++).
    //   0=FullScreen, 1=Region, 2=Game (foreground window), 3=AppWindow
    property int currentMode: 0
    readonly property var modeLabels: [
        qsTr("Full Screen"), qsTr("Region"),
        qsTr("Game"), qsTr("App Window")
    ]

    // Region mode pending state (chosen by RegionSelector).
    property int pendingRegionX: 0
    property int pendingRegionY: 0
    property int pendingRegionW: 0
    property int pendingRegionH: 0
    readonly property bool hasRegion: pendingRegionW > 0 && pendingRegionH > 0

    // Window mode pending target.
    property string pendingWindowTitle: ""

    // Countdown state (unified for all modes).
    property int countdown: 0

    Timer {
        id: recTimer
        interval: 1000
        repeat: true
        running: RecordingManager.isRecording && !RecordingManager.isPaused
        onTriggered: root.recordSeconds++
    }

    // ── Toast (bottom, for placeholder modes) ─────────────────────────────
    function showToast(msg) {
        toastLabel.text = msg
        toast.opacity = 1.0
        toastHide.restart()
    }

    // Resolve camera / PiP mode the same way the Start button used to.
    function resolveVideoSourceMode() {
        var mode = 0
        if (SettingsManager.captureCamera
                && SettingsManager.cameraDevice !== "") {
            mode = SettingsManager.videoSourceMode
            if (mode !== 1 && mode !== 2) mode = 2
        }
        return mode
    }

    // Dispatch to the correct startRecording flow based on currentMode.
    // All modes validate prerequisites first, then start the 3-second countdown.
    function beginRecordingForCurrentMode() {
        switch (root.currentMode) {
        case 0: // Desktop: no prerequisite
            root.startCountdown()
            break
        case 1: // Region: need region first
            if (!root.hasRegion) {
                regionSelector.begin()
                return
            }
            root.startCountdown()
            break
        case 2: // Game: countdown, then grab foreground window
            root.startCountdown()
            break
        case 3: // App Window: need window title first
            if (root.pendingWindowTitle === "") {
                windowPickerDialog.autoStartOnAccept = true
                windowPickerDialog.refresh()
                windowPickerDialog.open()
                return
            }
            root.startCountdown()
            break
        }
    }

    function startCountdown() {
        root.countdown = 3
        root.hide()
        countdownOverlay.visible = true
        countdownTimer.start()
    }

    // Actually fire the RecordingManager call for each mode.
    function doStartDesktopRecording() {
        root.recordSeconds = 0
        var mode = root.resolveVideoSourceMode()
        RecordingManager.startRecordingEx(
            SettingsManager.captureWidth, SettingsManager.captureHeight,
            SettingsManager.fps,
            SettingsManager.captureSystemAudio,
            SettingsManager.captureMicrophone,
            SettingsManager.microphoneDevice,
            mode,
            (SettingsManager.captureCamera ? SettingsManager.cameraDevice : ""),
            /*captureMode=*/ 0,
            0, 0, 0, 0,
            "",
            SettingsManager.screenCaptureBackend)
    }

    function doStartRegionRecording() {
        root.recordSeconds = 0
        var mode = root.resolveVideoSourceMode()
        RecordingManager.startRecordingEx(
            0, 0,
            SettingsManager.fps,
            SettingsManager.captureSystemAudio,
            SettingsManager.captureMicrophone,
            SettingsManager.microphoneDevice,
            mode,
            (SettingsManager.captureCamera ? SettingsManager.cameraDevice : ""),
            /*captureMode=*/ 1,
            root.pendingRegionX, root.pendingRegionY,
            root.pendingRegionW, root.pendingRegionH,
            "",
            SettingsManager.screenCaptureBackend)
    }

    function doStartWindowRecording() {
        root.recordSeconds = 0
        var mode = root.resolveVideoSourceMode()
        RecordingManager.startRecordingEx(
            0, 0,
            SettingsManager.fps,
            SettingsManager.captureSystemAudio,
            SettingsManager.captureMicrophone,
            SettingsManager.microphoneDevice,
            mode,
            (SettingsManager.captureCamera ? SettingsManager.cameraDevice : ""),
            /*captureMode=*/ 2,
            0, 0, 0, 0,
            root.pendingWindowTitle,
            SettingsManager.screenCaptureBackend)
    }

    // Countdown ends -> execute mode-specific start -> tray is already showing.
    function onCountdownFinished() {
        countdownOverlay.visible = false
        switch (root.currentMode) {
        case 0:
            doStartDesktopRecording()
            break
        case 1:
            doStartRegionRecording()
            break
        case 2: {
            var title = WindowPicker.foregroundWindowTitle()
            if (title === "") {
                root.showToast(qsTr("No foreground window detected. Please try again."))
                root.show()
                return
            }
            root.pendingWindowTitle = title
            doStartWindowRecording()
            break
        }
        case 3:
            doStartWindowRecording()
            break
        }
        TrayManager.setRecordingState(1)
    }

    Timer {
        id: countdownTimer
        interval: 1000
        repeat: true
        onTriggered: {
            root.countdown -= 1
            if (root.countdown <= 0) {
                countdownTimer.stop()
                root.onCountdownFinished()
            }
        }
    }

    // Region selector (transparent full-screen overlay).
    RegionSelector {
        id: regionSelector
        onRegionSelected: (x, y, w, h) => {
            root.pendingRegionX = x
            root.pendingRegionY = y
            root.pendingRegionW = w
            root.pendingRegionH = h
            // Region is now set; kick off the countdown.
            if (root.currentMode === 1) {
                root.startCountdown()
            }
        }
        onCancelled: { /* no-op */ }
    }

    // Unified 3-second countdown overlay – independent fullscreen window.
    Window {
        id: countdownOverlay
        visible: false
        transientParent: null
        flags: Qt.FramelessWindowHint | Qt.WindowStaysOnTopHint | Qt.Tool
        color: "#cc000000"
        x: Screen.virtualX
        y: Screen.virtualY
        width: Screen.width
        height: Screen.height

        ColumnLayout {
            anchors.centerIn: parent
            spacing: 24

            Label {
                Layout.alignment: Qt.AlignHCenter
                text: root.currentMode === 2
                      ? qsTr("Switch to the game window now")
                      : qsTr("Recording will start in")
                color: "white"
                font.pixelSize: 32
            }
            Label {
                Layout.alignment: Qt.AlignHCenter
                text: root.countdown > 0 ? String(root.countdown) : ""
                color: root.startRed
                font.pixelSize: 160
                font.bold: true
            }

            // Mode label
            Label {
                Layout.alignment: Qt.AlignHCenter
                text: qsTr("Mode: %1").arg(root.modeLabels[root.currentMode])
                color: "#aaaaaa"
                font.pixelSize: 20
            }

            // Hotkey hints
            Label {
                Layout.alignment: Qt.AlignHCenter
                text: GlobalShortcut.startStopShortcut + qsTr(" Start/Stop") + "  |  "
                    + GlobalShortcut.pauseShortcut + qsTr(" Pause/Resume")
                color: "#888888"
                font.pixelSize: 18
            }

            Button {
                Layout.alignment: Qt.AlignHCenter
                text: qsTr("Cancel")
                flat: true
                font.pixelSize: 16
                Material.foreground: "white"
                onClicked: {
                    countdownTimer.stop()
                    countdownOverlay.visible = false
                    root.show()
                }
            }
        }
    }

    Rectangle {
        id: toast
        z: 999
        color: root.isDark ? "#333333" : "#333333"
        radius: 6
        width: Math.min(parent.width - 80, toastLabel.implicitWidth + 36)
        height: 36
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 60
        opacity: 0
        Behavior on opacity { NumberAnimation { duration: 200 } }

        Label {
            id: toastLabel
            anchors.centerIn: parent
            color: "white"
            font.pixelSize: 12
        }

        Timer {
            id: toastHide
            interval: 1800
            onTriggered: toast.opacity = 0
        }
    }

    Item {
        id: windowContainer
        anchors.fill: parent

        Rectangle {
            id: windowSurface
            anchors.fill: parent
            color: root.bodyBg
            radius: root.windowRadius
            clip: true
            layer.enabled: true
        }
    }

    // ── Root column: title bar + page stack + status bar ─────────────────
    ColumnLayout {
        parent: windowSurface
        anchors.fill: parent
        anchors.margins: 0
        spacing: 0

        // ── Custom title bar ─────────────────────────────────────────────
        Rectangle {
            id: titleBar
            Layout.fillWidth: true
            height: 44
            color: root.isDark ? "#141414" : "#ffffff"
            topLeftRadius: root.windowRadius
            topRightRadius: root.windowRadius

            // Drag to move window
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
                anchors.leftMargin: 14
                anchors.rightMargin: 6
                spacing: 12

                // Logo (simple camera glyph) + title
                Rectangle {
                    width: 26; height: 26; radius: 6
                    color: root.startRed

                    Label {
                        anchors.centerIn: parent
                        text: "\u25B6"
                        color: "white"
                        font.pixelSize: 12
                    }
                }

                Label {
                    text: qsTr("FlowRec Screen Recorder")
                    font.pixelSize: 14
                    font.bold: true
                    elide: Text.ElideRight
                    Layout.fillWidth: true
                }

                // Download progress
                RowLayout {
                    spacing: 6
                    visible: UpdateManager.downloadInProgress

                    Label {
                        text: qsTr("Downloading update... %1%")
                            .arg(UpdateManager.downloadProgress)
                        font.pixelSize: 11
                    }

                    ProgressBar {
                        Layout.preferredWidth: 100
                        from: 0; to: 100
                        value: UpdateManager.downloadProgress
                    }
                }

                ToolButton {
                    text: qsTr("Install New Version")
                    visible: UpdateManager.downloadComplete
                    font.pixelSize: 12
                    Material.foreground: Material.Orange
                    onClicked: UpdateManager.installUpdate()
                }

                ToolButton {
                    text: qsTr("New Version Available")
                    visible: UpdateManager.updateAvailable
                             && !UpdateManager.downloadInProgress
                             && !UpdateManager.downloadComplete
                    font.pixelSize: 12
                    Material.foreground: Material.Orange
                    onClicked: UpdateManager.startDownload()
                }

                ToolButton {
                    icon.source: AuthManager.isLoggedIn
                                 ? "resources/login_ok.png"
                                 : "resources/login_no.png"
                    icon.width: 22
                    icon.height: 22
                    display: AbstractButton.IconOnly
                    implicitWidth: 36
                    implicitHeight: 36
                    ToolTip.text: AuthManager.isLoggedIn
                                  ? qsTr("User: %1").arg(AuthManager.displayName)
                                  : qsTr("Login / Register")
                    ToolTip.visible: hovered
                    onClicked: authDialog.open()
                }

                ToolButton {
                    text: qsTr("Settings")
                    font.pixelSize: 13
                    enabled: !RecordingManager.isRecording
                    onClicked: settingsDialog.open()
                }

                // ToolButton {
                //     text: qsTr("Menu")
                //     font.pixelSize: 13
                //     onClicked: root.showToast(qsTr("Coming soon"))
                // }

                // Separator
                Rectangle {
                    width: 1
                    height: 18
                    color: root.dividerCol
                }

                ToolButton {
                    text: "\u2013"
                    font.pixelSize: 16
                    onClicked: root.showMinimized()
                    implicitWidth: 36; implicitHeight: 36
                    ToolTip.text: qsTr("Minimize")
                    ToolTip.visible: hovered
                }

                ToolButton {
                    id: closeBtn
                    text: "\u2715"
                    font.pixelSize: 14
                    onClicked: root.close()
                    implicitWidth: 36; implicitHeight: 36
                    ToolTip.text: qsTr("Close")
                    ToolTip.visible: hovered

                    background: Rectangle {
                        color: closeBtn.hovered ? "#e81123" : "transparent"
                        radius: 2
                    }
                }
            }
        }

        // ── Page stack ───────────────────────────────────────────────────
        StackLayout {
            id: stack
            Layout.fillWidth: true
            Layout.fillHeight: true
            currentIndex: 0
            clip: true

            // ── Home page (mode selection) ─────────────────────────────
            Rectangle {
                color: root.bodyBg

                ColumnLayout {
                    anchors.fill: parent
                    spacing: 0

                    // 4 mode cards + "更多"
                    RowLayout {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        Layout.margins: 32
                        spacing: 16

                        // Fullscreen (enabled)
                        ModeCard {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            iconSource: "resources/full_screen_record.png"
                            label: qsTr("Full Screen")
                            enabled: true
                            onClicked: {
                                root.currentMode = 0
                                stack.currentIndex = 1
                            }
                        }

                        // Area
                        ModeCard {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            iconSource: "resources/area_record.png"
                            label: qsTr("Region")
                            enabled: true
                            onClicked: {
                                root.currentMode = 1
                                root.pendingRegionW = 0
                                root.pendingRegionH = 0
                                stack.currentIndex = 1
                            }
                        }

                        // Game
                        ModeCard {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            iconSource: "resources/game_record.png"
                            label: qsTr("Game")
                            enabled: true
                            onClicked: {
                                root.currentMode = 2
                                stack.currentIndex = 1
                            }
                        }

                        // App window
                        ModeCard {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            iconSource: "resources/app_window_record.png"
                            label: qsTr("App Window")
                            enabled: true
                            onClicked: {
                                root.currentMode = 3
                                root.pendingWindowTitle = ""
                                stack.currentIndex = 1
                            }
                        }

                        // "More" vertical placeholder
                        Rectangle {
                            Layout.preferredWidth: 60
                            Layout.fillHeight: true
                            color: root.subtleBg
                            radius: 6

                            ColumnLayout {
                                anchors.centerIn: parent
                                spacing: 6

                                Label {
                                    Layout.alignment: Qt.AlignHCenter
                                    text: qsTr("More")
                                    font.pixelSize: 12
                                    color: root.textDim
                                }
                                Label {
                                    Layout.alignment: Qt.AlignHCenter
                                    text: "\u25BE"
                                    color: root.textDim
                                }
                            }

                            MouseArea {
                                anchors.fill: parent
                                onClicked: root.showToast(qsTr("Coming soon"))
                            }
                        }
                    }

                    // Bottom "Video list" bar on home page
                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 40
                        color: root.cardBg
                        border.color: root.dividerCol
                        border.width: 1

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 16
                            anchors.rightMargin: 16
                            spacing: 8

                            Label {
                                text: "\u2630"
                                color: root.textDim
                                font.pixelSize: 14
                            }
                            Label {
                                text: qsTr("Video List")
                                font.pixelSize: 13
                            }
                            Label {
                                Layout.fillWidth: true
                                text: VideoLibrary.items.length > 0
                                      ? qsTr("%1 file(s)").arg(VideoLibrary.items.length)
                                      : qsTr("No recordings yet")
                                color: root.textDim
                                font.pixelSize: 11
                                horizontalAlignment: Text.AlignRight
                            }
                            ToolButton {
                                text: qsTr("Open Folder")
                                font.pixelSize: 11
                                onClicked: VideoLibrary.openFolder()
                            }
                        }
                    }
                }
            }

            // ── Record page (full screen recording UI) ─────────────────
            Rectangle {
                color: root.bodyBg

                ColumnLayout {
                    anchors.fill: parent
                    spacing: 0

                    // Top bar: back + mode dropdown + per-mode action
                    RowLayout {
                        Layout.fillWidth: true
                        Layout.margins: 16
                        spacing: 10

                        RoundButton {
                            text: "\u2039"
                            font.pixelSize: 18
                            implicitWidth: 34
                            implicitHeight: 34
                            enabled: !RecordingManager.isRecording
                            onClicked: stack.currentIndex = 0
                        }

                        ComboBox {
                            Layout.preferredWidth: 160
                            model: root.modeLabels
                            currentIndex: root.currentMode
                            enabled: !RecordingManager.isRecording
                            onActivated: (idx) => { root.currentMode = idx }
                        }

                        // Region: re-pick button + current geometry label
                        Button {
                            visible: root.currentMode === 1
                            text: root.hasRegion ? qsTr("Reselect Region") : qsTr("Select Region")
                            flat: true
                            enabled: !RecordingManager.isRecording
                            onClicked: regionSelector.begin()
                        }
                        Label {
                            visible: root.currentMode === 1 && root.hasRegion
                            text: qsTr("%1,%2  %3x%4")
                                    .arg(root.pendingRegionX)
                                    .arg(root.pendingRegionY)
                                    .arg(root.pendingRegionW)
                                    .arg(root.pendingRegionH)
                            color: root.textDim
                            font.pixelSize: 11
                        }

                        // App window: picker button + chosen title
                        Button {
                            visible: root.currentMode === 3
                            text: root.pendingWindowTitle !== ""
                                    ? qsTr("Change Window")
                                    : qsTr("Pick Window")
                            flat: true
                            enabled: !RecordingManager.isRecording
                            onClicked: {
                                windowPickerDialog.refresh()
                                windowPickerDialog.open()
                            }
                        }
                        Label {
                            visible: root.currentMode === 3 && root.pendingWindowTitle !== ""
                            text: root.pendingWindowTitle
                            elide: Text.ElideRight
                            color: root.textDim
                            font.pixelSize: 11
                            Layout.maximumWidth: 260
                        }

                        // Game: short hint
                        Label {
                            visible: root.currentMode === 2
                            text: qsTr("Focus the game window, then click Start. Recording begins after a 3s countdown.")
                            color: root.textDim
                            font.pixelSize: 11
                            elide: Text.ElideRight
                            Layout.fillWidth: true
                        }

                        Item { Layout.fillWidth: root.currentMode !== 2 }

                        // Recording timer + pause button (right side of header)
                        Label {
                            visible: RecordingManager.isRecording
                            text: (RecordingManager.isPaused ? "⏸ " : "⏺ ") + root.recordTimeText
                            color: RecordingManager.isPaused ? "#ff9800" : root.startRed
                            font.pixelSize: 20
                            font.bold: true
                            font.family: "Courier New"
                        }
                        Button {
                            visible: RecordingManager.isRecording
                            flat: true
                            text: RecordingManager.isPaused
                                  ? qsTr("Resume")
                                  : qsTr("Pause")
                            font.pixelSize: 13
                            Material.foreground: RecordingManager.isPaused
                                                 ? "#4caf50" : root.startRed
                            onClicked: {
                                if (RecordingManager.isPaused)
                                    RecordingManager.resumeRecording()
                                else
                                    RecordingManager.pauseRecording()
                            }
                        }
                    }

                    // Middle row: 3 toggles + big red record button
                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 200
                        color: "transparent"

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 40
                            anchors.rightMargin: 40
                            spacing: 24

                            // System audio
                            AudioToggle {
                                Layout.fillWidth: true
                                iconOn: "resources/speaker_record.png"
                                iconOff: "resources/speaker_mute.png"
                                labelOn: qsTr("System Audio")
                                labelOff: qsTr("No System Audio")
                                active: SettingsManager.captureSystemAudio
                                onToggled: {
                                    if (RecordingManager.isRecording) return
                                    SettingsManager.captureSystemAudio = !SettingsManager.captureSystemAudio
                                }
                            }

                            // Microphone
                            AudioToggle {
                                Layout.fillWidth: true
                                iconOn: "resources/microphone_record.png"
                                iconOff: "resources/microphone_mute.png"
                                labelOn: SettingsManager.microphoneDevice !== ""
                                         ? SettingsManager.microphoneDevice
                                         : qsTr("Microphone")
                                labelOff: qsTr("No Microphone")
                                active: SettingsManager.captureMicrophone
                                       && SettingsManager.microphoneDevice !== ""
                                hasMenu: true
                                menuItems: SettingsManager.availableMicrophones()
                                onToggled: {
                                    if (RecordingManager.isRecording) return
                                    if (SettingsManager.microphoneDevice === ""
                                            && SettingsManager.availableMicrophones().length > 0) {
                                        SettingsManager.microphoneDevice =
                                            SettingsManager.availableMicrophones()[0]
                                    }
                                    SettingsManager.captureMicrophone =
                                        !SettingsManager.captureMicrophone
                                }
                                onMenuPicked: (item) => {
                                    SettingsManager.microphoneDevice = item
                                    if (!SettingsManager.captureMicrophone) {
                                        SettingsManager.captureMicrophone = true
                                    }
                                }
                            }

                            // Camera (no icon png; draw with glyph + slash)
                            AudioToggle {
                                Layout.fillWidth: true
                                useGlyph: true
                                glyph: "\u{1F4F7}"
                                labelOn: SettingsManager.cameraDevice !== ""
                                         ? SettingsManager.cameraDevice
                                         : qsTr("Camera")
                                labelOff: qsTr("No Camera")
                                active: SettingsManager.captureCamera
                                       && SettingsManager.cameraDevice !== ""
                                hasMenu: true
                                menuItems: SettingsManager.availableCameras()
                                onToggled: {
                                    if (RecordingManager.isRecording) return
                                    if (SettingsManager.cameraDevice === ""
                                            && SettingsManager.availableCameras().length > 0) {
                                        SettingsManager.cameraDevice =
                                            SettingsManager.availableCameras()[0]
                                    }
                                    SettingsManager.captureCamera =
                                        !SettingsManager.captureCamera
                                }
                                onMenuPicked: (item) => {
                                    SettingsManager.cameraDevice = item
                                    if (!SettingsManager.captureCamera) {
                                        SettingsManager.captureCamera = true
                                    }
                                }
                            }

                            // Vertical separator
                            Rectangle {
                                Layout.fillHeight: true
                                Layout.preferredWidth: 1
                                Layout.topMargin: 20
                                Layout.bottomMargin: 20
                                color: root.dividerCol
                            }

                            // Start/Stop/Pause circular button
                            Item {
                                Layout.preferredWidth: 140
                                Layout.preferredHeight: 140

                                Rectangle {
                                    id: startRing
                                    anchors.centerIn: parent
                                    width: 130; height: 130
                                    radius: width / 2
                                    color: RecordingManager.isRecording ? "#8a2a24" : root.startRed
                                    border.color: Qt.darker(color, 1.3)
                                    border.width: 2

                                    Label {
                                        anchors.centerIn: parent
                                        text: RecordingManager.isRecording
                                              ? qsTr("Stop")
                                              : qsTr("Start")
                                        color: "white"
                                        font.pixelSize: 22
                                        font.bold: true
                                    }

                                    MouseArea {
                                        anchors.fill: parent
                                        cursorShape: Qt.PointingHandCursor
                                        enabled: !RecordingManager.isBusy
                                        hoverEnabled: true
                                        onEntered: parent.scale = 1.03
                                        onExited: parent.scale = 1.0
                                        onPressed: parent.scale = 0.97
                                        onReleased: parent.scale = 1.03
                                        onClicked: {
                                            if (RecordingManager.isRecording) {
                                                RecordingManager.stopRecording()
                                                return
                                            }
                                            root.beginRecordingForCurrentMode()
                                        }
                                    }

                                    Behavior on scale { NumberAnimation { duration: 90 } }
                                }
                            }
                        }
                    }

                    // Divider
                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 1
                        color: root.dividerCol
                    }

                    // Tab bar: Video List / Recording Tasks(VIP)
                    RowLayout {
                        Layout.fillWidth: true
                        Layout.leftMargin: 20
                        Layout.topMargin: 12
                        Layout.rightMargin: 20
                        spacing: 18

                        property int currentTab: 0

                        id: tabRow

                        // Tab 1
                        Label {
                            text: "\u2261  " + qsTr("Video List")
                            font.pixelSize: 13
                            font.bold: tabRow.currentTab === 0
                            opacity: tabRow.currentTab === 0 ? 1.0 : 0.55
                            MouseArea {
                                anchors.fill: parent
                                cursorShape: Qt.PointingHandCursor
                                onClicked: tabRow.currentTab = 0
                            }
                        }

                        // Tab 2 + VIP badge
                        RowLayout {
                            spacing: 6

                            Label {
                                text: "\u29D6  " + qsTr("Recording Tasks")
                                font.pixelSize: 13
                                font.bold: tabRow.currentTab === 1
                                opacity: tabRow.currentTab === 1 ? 1.0 : 0.55

                                MouseArea {
                                    anchors.fill: parent
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: tabRow.currentTab = 1
                                }
                            }

                            Rectangle {
                                width: 32; height: 16; radius: 3
                                color: "#f2b02b"
                                Label {
                                    anchors.centerIn: parent
                                    text: "VIP"
                                    color: "white"
                                    font.pixelSize: 10
                                    font.bold: true
                                }
                            }
                        }

                        Item { Layout.fillWidth: true }
                    }

                    // Tab content
                    StackLayout {
                        id: tabStack
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        Layout.margins: 12
                        currentIndex: tabRow.currentTab

                        VideoListView {
                            id: videoListView
                        }

                        // Recording tasks placeholder
                        Rectangle {
                            color: "transparent"
                            Label {
                                anchors.centerIn: parent
                                text: qsTr("Recording Tasks (VIP feature coming soon)")
                                color: root.textDim
                                font.pixelSize: 12
                            }
                        }
                    }

                    // Bottom action bar
                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 48
                        color: root.cardBg
                        border.color: root.dividerCol
                        border.width: 1

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 20
                            anchors.rightMargin: 20
                            spacing: 12

                            Button {
                                text: qsTr("Merge Videos")
                                flat: true
                                enabled: false
                                onClicked: root.showToast(qsTr("Coming soon"))
                            }
                            Button {
                                text: qsTr("Batch Delete")
                                flat: true
                                enabled: videoListView.selectedCount > 0
                                onClicked: videoListView.deleteSelected()
                            }
                            Button {
                                text: qsTr("Batch Upload")
                                flat: true
                                enabled: false
                                onClicked: root.showToast(qsTr("Coming soon"))
                            }

                            Item { Layout.fillWidth: true }

                            ToolButton {
                                text: "\u{1F4BE}"
                                ToolTip.text: qsTr("Coming soon")
                                ToolTip.visible: hovered
                                onClicked: root.showToast(qsTr("Coming soon"))
                            }
                            ToolButton {
                                text: "\u{1F4C1}"
                                ToolTip.text: qsTr("Reveal selected in Explorer")
                                ToolTip.visible: hovered
                                onClicked: {
                                    if (videoListView.firstSelectedPath !== "") {
                                        VideoLibrary.revealInExplorer(videoListView.firstSelectedPath)
                                    } else {
                                        VideoLibrary.openFolder()
                                    }
                                }
                            }
                            ToolButton {
                                text: "\u{1F5C2}"
                                ToolTip.text: qsTr("Open output folder")
                                ToolTip.visible: hovered
                                onClicked: VideoLibrary.openFolder()
                            }
                        }
                    }
                }
            }
        }

        // ── Status bar ────────────────────────────────────────────────────
        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 22
            color: root.isDark ? "#141414" : "#ffffff"
            bottomLeftRadius: root.windowRadius
            bottomRightRadius: root.windowRadius

            Label {
                id: statusLabel
                anchors.verticalCenter: parent.verticalCenter
                anchors.left: parent.left
                anchors.leftMargin: 12

                property string overrideText: ""

                text: overrideText !== ""
                      ? overrideText
                      : RecordingManager.isRecording
                          ? qsTr("Recording  %1 x %2  @  %3 fps  -  %4")
                              .arg(SettingsManager.captureWidth)
                              .arg(SettingsManager.captureHeight)
                              .arg(SettingsManager.fps)
                              .arg(root.recordTimeText)
                          : qsTr("Ready")
                font.pixelSize: 11
                opacity: 0.6
            }
        }
    }

    // ── Update signal handler ─────────────────────────────────────────────
    Connections {
        target: UpdateManager
        function onUpdateCheckFinished(hasUpdate) {
            if (!hasUpdate) {
                statusLabel.overrideText = qsTr("You are up to date. (V%1)").arg(UpdateManager.appVersion)
            }
        }
    }

    // ── Recording signal handler ──────────────────────────────────────────
    Connections {
        target: RecordingManager

        function onRecordingStarted() {
            statusLabel.overrideText = ""
            TrayManager.setRecordingState(1)
        }

        function onRecordingStopped() {
            statusLabel.overrideText =
                qsTr("Saved to: %1").arg(RecordingManager.lastOutputFile)
            root.recordSeconds = 0
            VideoLibrary.refresh()
            // Restore window from tray.
            TrayManager.setRecordingState(0)
            root.show()
            root.raise()
            root.requestActivate()
        }

        function onRecordingError(msg) {
            errorDialog.message = msg
            errorDialog.open()
            statusLabel.overrideText = qsTr("Recording failed.")
            root.recordSeconds = 0
            TrayManager.setRecordingState(0)
            root.show()
            root.raise()
        }

        function onRecordingWarning(msg) {
            warningDialog.message = msg
            warningDialog.open()
        }

        function onIsPausedChanged() {
            TrayManager.setRecordingState(
                RecordingManager.isPaused ? 2 : (RecordingManager.isRecording ? 1 : 0))
        }
    }

    // Refresh when output dir changes.
    Connections {
        target: SettingsManager
        function onOutputDirChanged() { VideoLibrary.refresh() }
    }

    // ── Tray signal handler ──────────────────────────────────────────────
    Connections {
        target: TrayManager
        function onShowWindowRequested() {
            root.show()
            root.raise()
            root.requestActivate()
        }
        function onStartRequested() {
            if (!RecordingManager.isRecording)
                root.beginRecordingForCurrentMode()
        }
        function onPauseRequested() {
            if (RecordingManager.isPaused)
                RecordingManager.resumeRecording()
            else if (RecordingManager.isRecording)
                RecordingManager.pauseRecording()
        }
        function onStopRequested() {
            if (RecordingManager.isRecording)
                RecordingManager.stopRecording()
        }
        function onQuitRequested() {
            if (RecordingManager.isRecording)
                RecordingManager.stopRecording()
            Qt.quit()
        }
    }

    // ── Global shortcut handler ───────────────────────────────────────────
    Connections {
        target: GlobalShortcut
        function onToggleRecordTriggered() {
            if (RecordingManager.isRecording) {
                RecordingManager.stopRecording()
            } else {
                root.beginRecordingForCurrentMode()
            }
        }
        function onTogglePauseTriggered() {
            if (!RecordingManager.isRecording) return
            if (RecordingManager.isPaused)
                RecordingManager.resumeRecording()
            else
                RecordingManager.pauseRecording()
        }
    }

    // ── Settings shortcut → GlobalShortcut sync ──────────────────────────
    Connections {
        target: SettingsManager
        function onStartStopShortcutChanged() {
            GlobalShortcut.updateStartStopShortcut(SettingsManager.startStopShortcut)
        }
        function onPauseShortcutChanged() {
            GlobalShortcut.updatePauseShortcut(SettingsManager.pauseShortcut)
        }
    }

    // ── Startup: show tray icon immediately ───────────────────────────────
    Component.onCompleted: {
        TrayManager.show()
        GlobalShortcut.updateStartStopShortcut(SettingsManager.startStopShortcut)
        GlobalShortcut.updatePauseShortcut(SettingsManager.pauseShortcut)
    }

    // ── Dialogs ──────────────────────────────────────────────────────────
    Dialog {
        id: errorDialog
        anchors.centerIn: parent
        modal: true
        title: qsTr("Recording Error")
        standardButtons: Dialog.Ok
        property string message: ""
        Label {
            text: errorDialog.message
            wrapMode: Text.WordWrap
            width: 320
        }
    }

    Dialog {
        id: warningDialog
        anchors.centerIn: parent
        modal: true
        title: qsTr("Audio Warning")
        standardButtons: Dialog.Ok
        property string message: ""
        Label {
            text: warningDialog.message
            wrapMode: Text.WordWrap
            width: 360
        }
    }

    SettingsDialog {
        id: settingsDialog
    }

    AuthDialog {
        id: authDialog
    }

    // App window picker. Populated with top-level visible windows via the
    // WindowPicker C++ singleton. Pressing OK fills pendingWindowTitle and,
    // if the caller was the Start button, kicks off recording immediately.
    Dialog {
        id: windowPickerDialog
        anchors.centerIn: parent
        modal: true
        title: qsTr("Pick a Window")
        standardButtons: Dialog.Ok | Dialog.Cancel
        // Render as a standalone popup window so it keeps its own content height.
        popupType: Popup.Window
        width: 460

        property bool autoStartOnAccept: false
        property var windows: []
        property int selectedIndex: -1

        function refresh() {
            windows = WindowPicker.listWindows()
            selectedIndex = -1
        }

        onAccepted: {
            if (windowPickerDialog.selectedIndex < 0
                || windowPickerDialog.selectedIndex >= windowPickerDialog.windows.length) {
                return
            }
            var entry = windowPickerDialog.windows[windowPickerDialog.selectedIndex]
            root.pendingWindowTitle = entry.title
            if (windowPickerDialog.autoStartOnAccept) {
                windowPickerDialog.autoStartOnAccept = false
                root.startCountdown()
            }
        }
        onRejected: { windowPickerDialog.autoStartOnAccept = false }

        ColumnLayout {
            width: 420
            spacing: 8

            Label {
                text: qsTr("Select the window you want to record:")
                font.pixelSize: 12
            }

            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 260
                color: root.subtleBg
                border.color: root.dividerCol
                border.width: 1
                radius: 3

                ListView {
                    id: windowListView
                    anchors.fill: parent
                    anchors.margins: 2
                    clip: true
                    model: windowPickerDialog.windows
                    spacing: 1

                    delegate: Rectangle {
                        width: ListView.view.width
                        height: 30
                        color: index === windowPickerDialog.selectedIndex
                               ? (root.isDark ? "#3a3a3a" : "#d7e2f0")
                               : (hover.hovered
                                    ? (root.isDark ? "#2e2e2e" : "#eef1f4")
                                    : "transparent")
                        HoverHandler { id: hover }

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 10
                            anchors.rightMargin: 10
                            spacing: 8

                            Label {
                                Layout.fillWidth: true
                                text: modelData.title
                                elide: Text.ElideRight
                                font.pixelSize: 12
                            }
                            Label {
                                text: modelData.className
                                color: root.textDim
                                font.pixelSize: 10
                                elide: Text.ElideRight
                                Layout.maximumWidth: 120
                            }
                        }

                        MouseArea {
                            anchors.fill: parent
                            cursorShape: Qt.PointingHandCursor
                            onClicked: windowPickerDialog.selectedIndex = index
                            onDoubleClicked: {
                                windowPickerDialog.selectedIndex = index
                                windowPickerDialog.accept()
                            }
                        }
                    }

                    Label {
                        anchors.centerIn: parent
                        visible: windowListView.count === 0
                        text: qsTr("No windows found.")
                        color: root.textDim
                        font.pixelSize: 12
                    }
                }
            }

            Label {
                Layout.fillWidth: true
                text: qsTr("Note: fullscreen DirectX games may not be captured by window mode.")
                color: root.textDim
                font.pixelSize: 10
                wrapMode: Text.WordWrap
            }
        }
    }

    // ── Inline components ─────────────────────────────────────────────────

    // A single mode card on the home page.
    component ModeCard: Rectangle {
        id: modeCard
        signal clicked()
        property alias iconSource: modeIcon.source
        property alias label: modeLabel.text

        color: mouseArea.containsMouse ? Qt.lighter(root.cardBg, root.isDark ? 1.15 : 0.96)
                                       : root.cardBg
        radius: 8
        border.width: 1
        border.color: root.dividerCol
        opacity: enabled ? 1.0 : 0.55

        Behavior on color { ColorAnimation { duration: 120 } }

        ColumnLayout {
            anchors.centerIn: parent
            spacing: 16

            Image {
                id: modeIcon
                Layout.alignment: Qt.AlignHCenter
                Layout.preferredWidth: 64
                Layout.preferredHeight: 64
                fillMode: Image.PreserveAspectFit
                smooth: true
            }

            Label {
                id: modeLabel
                Layout.alignment: Qt.AlignHCenter
                font.pixelSize: 14
            }
        }

        MouseArea {
            id: mouseArea
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: modeCard.clicked()
        }
    }

    // A toggleable icon with label and optional device dropdown.
    component AudioToggle: Item {
        id: toggle
        signal toggled()
        signal menuPicked(string item)

        property string iconOn: ""
        property string iconOff: ""
        property bool useGlyph: false
        property string glyph: ""
        property string labelOn: ""
        property string labelOff: ""
        property bool active: false
        property bool hasMenu: false
        property var menuItems: []

        implicitHeight: 150

        ColumnLayout {
            anchors.centerIn: parent
            spacing: 8

            // Icon area
            Item {
                Layout.alignment: Qt.AlignHCenter
                Layout.preferredWidth: 64
                Layout.preferredHeight: 64

                // PNG icon path
                Image {
                    anchors.fill: parent
                    visible: !toggle.useGlyph
                    source: toggle.active ? toggle.iconOn : toggle.iconOff
                    fillMode: Image.PreserveAspectFit
                    smooth: true
                    opacity: toggle.active ? 1.0 : 0.75
                }

                // Glyph fallback (for camera)
                Label {
                    anchors.centerIn: parent
                    visible: toggle.useGlyph
                    text: toggle.glyph
                    font.pixelSize: 44
                    color: toggle.active ? root.startRed : root.textDim
                }
                // Slash overlay when inactive (glyph mode only)
                Rectangle {
                    visible: toggle.useGlyph && !toggle.active
                    anchors.centerIn: parent
                    width: 60; height: 3
                    rotation: -30
                    color: root.textDim
                    radius: 2
                }

                MouseArea {
                    anchors.fill: parent
                    cursorShape: Qt.PointingHandCursor
                    onClicked: toggle.toggled()
                }
            }

            // Label + dropdown arrow
            RowLayout {
                Layout.alignment: Qt.AlignHCenter
                spacing: 4

                Label {
                    text: toggle.active ? toggle.labelOn : toggle.labelOff
                    font.pixelSize: 12
                    elide: Text.ElideRight
                    Layout.maximumWidth: 150
                }

                ToolButton {
                    visible: toggle.hasMenu
                    text: "\u25BE"
                    font.pixelSize: 10
                    implicitWidth: 22
                    implicitHeight: 22
                    onClicked: deviceMenu.popup()

                    Menu {
                        id: deviceMenu
                        Repeater {
                            model: toggle.menuItems
                            MenuItem {
                                text: modelData
                                onTriggered: toggle.menuPicked(modelData)
                            }
                        }
                        MenuItem {
                            enabled: toggle.menuItems.length === 0
                            text: qsTr("(no devices)")
                        }
                    }
                }
            }
        }
    }

    // Reusable video list view for the Record page.
    component VideoListView: Rectangle {
        id: vlist
        color: "transparent"
        property var selection: ({})
        property int selectedCount: 0
        property string firstSelectedPath: ""

        function toggleSelection(path, checked) {
            var s = selection
            if (checked) s[path] = true
            else delete s[path]
            selection = s
            updateSelectionSummary()
        }

        function updateSelectionSummary() {
            var keys = Object.keys(selection)
            selectedCount = keys.length
            firstSelectedPath = keys.length > 0 ? keys[0] : ""
        }

        function deleteSelected() {
            var keys = Object.keys(selection)
            for (var i = 0; i < keys.length; ++i) {
                VideoLibrary.remove(keys[i])
            }
            selection = ({})
            updateSelectionSummary()
        }

        Connections {
            target: VideoLibrary
            function onItemsChanged() {
                // prune stale selection entries
                var existing = {}
                for (var i = 0; i < VideoLibrary.items.length; ++i) {
                    existing[VideoLibrary.items[i].path] = true
                }
                var ns = {}
                for (var k in vlist.selection) {
                    if (existing[k]) ns[k] = true
                }
                vlist.selection = ns
                vlist.updateSelectionSummary()
            }
        }

        ListView {
            id: lv
            anchors.fill: parent
            clip: true
            model: VideoLibrary.items
            spacing: 2

            delegate: Rectangle {
                width: ListView.view.width
                height: 40
                color: hover.hovered ? Qt.lighter(root.bodyBg, root.isDark ? 1.2 : 0.96)
                                      : "transparent"

                HoverHandler { id: hover }

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 8
                    anchors.rightMargin: 8
                    spacing: 10

                    CheckBox {
                        checked: !!vlist.selection[modelData.path]
                        onToggled: vlist.toggleSelection(modelData.path, checked)
                    }

                    Label {
                        Layout.preferredWidth: 260
                        text: nameField.editing ? "" : modelData.name
                        elide: Text.ElideRight
                        font.pixelSize: 12
                    }

                    // Inline rename field (hidden until editing)
                    TextField {
                        id: nameField
                        visible: editing
                        Layout.preferredWidth: 220
                        property bool editing: false
                        text: modelData.name
                        onEditingFinished: {
                            if (editing) {
                                VideoLibrary.rename(modelData.path, text)
                                editing = false
                            }
                        }
                    }

                    ToolButton {
                        text: "\u270E"
                        font.pixelSize: 12
                        implicitWidth: 26
                        implicitHeight: 26
                        onClicked: {
                            nameField.text = modelData.name
                            nameField.editing = true
                            nameField.forceActiveFocus()
                            nameField.selectAll()
                        }
                    }

                    Label {
                        Layout.preferredWidth: 80
                        text: modelData.durationText
                        color: root.textDim
                        font.pixelSize: 12
                    }
                    Label {
                        Layout.preferredWidth: 100
                        text: modelData.sizeText
                        color: root.textDim
                        font.pixelSize: 12
                    }
                    Label {
                        Layout.fillWidth: true
                        text: modelData.mtimeText
                        color: root.textDim
                        font.pixelSize: 12
                    }
                    ToolButton {
                        text: qsTr("Open")
                        font.pixelSize: 11
                        onClicked: VideoLibrary.openFile(modelData.path)
                    }
                }
            }

            // Empty state
            Label {
                anchors.centerIn: parent
                visible: lv.count === 0
                text: qsTr("No recordings yet. Click the red button to start.")
                color: root.textDim
                font.pixelSize: 12
            }
        }
    }
}
