import QtQuick 2.15

Item {
    id: root

    property color fillColor: "#111318"
    property real fillOpacity: 0.82
    property bool glassEffect: true
    property bool darkTheme: true
    property color borderColor: "#ffffff"
    property real borderOpacity: 0.1

    readonly property color effectiveBorder:
        Qt.rgba(borderColor.r,
                borderColor.g,
                borderColor.b,
                root.glassEffect ? Math.max(borderOpacity, root.darkTheme ? 0.24 : 0.12)
                                 : borderOpacity)

    clip: true

    GlassSurface {
        anchors.fill: parent
        tintColor: root.fillColor
        tintOpacity: root.fillOpacity
        glass: root.glassEffect
        darkTheme: root.darkTheme
        cornerRadius: 0
    }

    // The top edge sits flush against the monitor; only draw the subtle
    // divider on the inner (bottom) edge.
    Rectangle {
        visible: root.borderOpacity > 0
        anchors.bottom: parent.bottom
        width: parent.width
        height: 1
        color: root.effectiveBorder
    }
}
