import QtQuick 2.15

Item {
    id: root

    property color fillColor: "#111318"
    property real fillOpacity: 0.82
    property bool darkTheme: true

    clip: true

    GlassSurface {
        anchors.fill: parent
        tintColor: root.fillColor
        tintOpacity: root.fillOpacity
        darkTheme: root.darkTheme
        cornerRadius: 0
    }

    // The top edge sits flush against the monitor. Keep only a quiet dark
    // hairline on the inner edge, matching the Dock border, instead of the
    // bright highlight line that made the bar look beveled.
    Rectangle {
        anchors.bottom: parent.bottom
        width: parent.width
        height: 1
        color: root.darkTheme ? Qt.rgba(0, 0, 0, 0.28)
                              : Qt.rgba(0, 0, 0, 0.12)
    }
}
