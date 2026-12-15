import QtQuick 2.15

Item {
    id: root

    property color fillColor: "#111318"
    property real fillOpacity: 0.82
    property bool squareTop: false
    property bool squareBottom: false
    property color borderColor: "#ffffff"
    property real borderOpacity: 0.1

    readonly property color effectiveFill:
        Qt.rgba(fillColor.r, fillColor.g, fillColor.b, fillOpacity)
    readonly property color effectiveBorder:
        Qt.rgba(borderColor.r, borderColor.g, borderColor.b, borderOpacity)

    clip: true

    // The topbar is always square and flush to every window edge. Keep the
    // fill borderless so fractional-DPI scaling cannot reveal a wallpaper gap.
    Rectangle {
        anchors.fill: parent
        radius: 0
        color: root.effectiveFill
        border.width: 0
    }

    // Draw a subtle divider only on the free (inner) edge. The edges touching
    // the monitor stay completely flush at every resolution and scale factor.
    Rectangle {
        visible: root.borderOpacity > 0 && root.squareTop && !root.squareBottom
        anchors.bottom: parent.bottom
        width: parent.width
        height: 1
        color: root.effectiveBorder
    }

    Rectangle {
        visible: root.borderOpacity > 0 && root.squareBottom && !root.squareTop
        anchors.top: parent.top
        width: parent.width
        height: 1
        color: root.effectiveBorder
    }
}
