import QtQuick 2.15
import org.deepin.ds 1.0

Item {
    id: root

    readonly property bool darkTheme: Applet.foregroundColor === "#ffffff"
    readonly property real surfaceOpacity: Math.max(0.15, Math.min(1.0, Applet.effectiveOpacity))
    readonly property real cornerRadius: 12

    GlassSurface {
        anchors.fill: parent
        tintColor: Applet.effectiveBackgroundColor
        tintOpacity: root.surfaceOpacity
        glass: Applet.glassEffect
        darkTheme: root.darkTheme
        cornerRadius: root.cornerRadius
    }
}
