import QtQuick 2.15
import org.deepin.ds 1.0

Rectangle {
    id: root

    readonly property bool lightForeground: Applet.foregroundColor === "#ffffff"
    readonly property color fillColor: Applet.backgroundColor
    readonly property real surfaceOpacity: Math.max(0.15, Math.min(1.0, Applet.opacity))
    radius: 10
    color: Qt.rgba(fillColor.r, fillColor.g, fillColor.b, surfaceOpacity)
    border.width: 1
    border.color: lightForeground ? Qt.rgba(1, 1, 1, 0.14)
                                  : Qt.rgba(0, 0, 0, 0.12)
}
