import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import FlowRecClient

// Transparent full-screen overlay that spans the entire virtual desktop and
// lets the user drag-select a rectangle to record. Emits regionSelected()
// with pixel coordinates in virtual-desktop space when the user confirms,
// or cancelled() when they press Esc / click "Cancel".
//
// Usage:
//   RegionSelector {
//       id: selector
//       onRegionSelected: (x, y, w, h) => { /* start recording */ }
//       onCancelled:      { /* do nothing */ }
//   }
//   selector.begin()
Window {
    id: overlay

    // Virtual desktop rect discovered via WindowPicker (Win32).
    property rect virtualRect: Qt.rect(0, 0, 800, 600)
    // Current selection rectangle (in virtual-desktop px, logical).
    property real selX: 0
    property real selY: 0
    property real selW: 0
    property real selH: 0
    // Drag tracking.
    property bool dragging: false
    property real pressX: 0
    property real pressY: 0

    signal regionSelected(int x, int y, int width, int height)
    signal cancelled()

    // Make the overlay truly full-screen borderless + semi-transparent.
    flags: Qt.FramelessWindowHint | Qt.WindowStaysOnTopHint | Qt.Tool
    color: "transparent"
    visible: false

    // Invoked by the caller once the window is configured.
    function begin() {
        var r = WindowPicker.virtualScreenGeometry()
        overlay.virtualRect = r
        overlay.x = r.x
        overlay.y = r.y
        overlay.width = r.width
        overlay.height = r.height
        overlay.selW = 0
        overlay.selH = 0
        overlay.dragging = false
        overlay.show()
        overlay.raise()
        overlay.requestActivate()
    }

    // Dim backdrop.
    Rectangle {
        anchors.fill: parent
        color: "#000000"
        opacity: 0.35
    }

    // Mouse area captures the drag.
    MouseArea {
        id: area
        anchors.fill: parent
        cursorShape: Qt.CrossCursor
        hoverEnabled: true

        onPressed: (mouse) => {
            overlay.pressX = mouse.x
            overlay.pressY = mouse.y
            overlay.selX = mouse.x
            overlay.selY = mouse.y
            overlay.selW = 0
            overlay.selH = 0
            overlay.dragging = true
        }
        onPositionChanged: (mouse) => {
            if (!overlay.dragging) return
            var x1 = Math.min(overlay.pressX, mouse.x)
            var y1 = Math.min(overlay.pressY, mouse.y)
            var x2 = Math.max(overlay.pressX, mouse.x)
            var y2 = Math.max(overlay.pressY, mouse.y)
            overlay.selX = x1
            overlay.selY = y1
            overlay.selW = x2 - x1
            overlay.selH = y2 - y1
        }
        onReleased: {
            overlay.dragging = false
        }
    }

    // Selection rectangle + handles.
    Rectangle {
        id: selRect
        x: overlay.selX
        y: overlay.selY
        width: overlay.selW
        height: overlay.selH
        color: "transparent"
        border.color: "#e94a3f"
        border.width: 2
        visible: overlay.selW > 1 && overlay.selH > 1
    }

    // Size readout above selection.
    Label {
        visible: selRect.visible
        text: Math.round(overlay.selW) + " x " + Math.round(overlay.selH)
        color: "white"
        font.pixelSize: 13
        font.bold: true
        x: selRect.x + 4
        y: selRect.y - 22 > 0 ? selRect.y - 22 : selRect.y + 4

        background: Rectangle { color: "#cc000000"; radius: 3 }
        leftPadding: 6; rightPadding: 6; topPadding: 2; bottomPadding: 2
    }

    // Hint + action buttons, anchored to bottom-center.
    Rectangle {
        visible: !selRect.visible
        color: "#cc000000"
        radius: 4
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 60
        implicitWidth: hintLabel.implicitWidth + 32
        implicitHeight: 36

        Label {
            id: hintLabel
            anchors.centerIn: parent
            color: "white"
            font.pixelSize: 13
            text: qsTr("Drag to select a region. Press Esc to cancel.")
        }
    }

    // Confirm / cancel toolbar when a selection exists.
    Rectangle {
        visible: selRect.visible
        color: "#ee1e1e1e"
        radius: 6
        border.color: "#444"
        border.width: 1
        x: Math.min(Math.max(selRect.x + selRect.width - implicitWidth, 8),
                    overlay.width - implicitWidth - 8)
        y: Math.min(selRect.y + selRect.height + 8,
                    overlay.height - implicitHeight - 8)
        implicitWidth: toolbarRow.implicitWidth + 16
        implicitHeight: 40

        RowLayout {
            id: toolbarRow
            anchors.centerIn: parent
            spacing: 10

            Button {
                text: qsTr("Cancel")
                flat: true
                Material.foreground: "white"
                onClicked: {
                    overlay.close()
                    overlay.cancelled()
                }
            }
            Button {
                text: qsTr("Start Recording")
                Material.background: "#e94a3f"
                Material.foreground: "white"
                enabled: overlay.selW >= 16 && overlay.selH >= 16
                onClicked: {
                    // Round down width/height to even values and translate
                    // overlay-local coords back into virtual-desktop coords.
                    var vx = Math.round(overlay.selX + overlay.virtualRect.x)
                    var vy = Math.round(overlay.selY + overlay.virtualRect.y)
                    var vw = Math.round(overlay.selW) & ~1
                    var vh = Math.round(overlay.selH) & ~1
                    overlay.close()
                    overlay.regionSelected(vx, vy, vw, vh)
                }
            }
        }
    }

    // Esc to cancel.
    Shortcut {
        sequence: "Escape"
        onActivated: {
            overlay.close()
            overlay.cancelled()
        }
    }
}
