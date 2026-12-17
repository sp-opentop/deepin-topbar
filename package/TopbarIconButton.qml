import QtQuick 2.15
import QtQuick.Shapes 6.6

Rectangle {
    id: root

    property string kind: "search"
    property color foregroundColor: "#ffffff"
    property color hoverColor: Qt.rgba(1, 1, 1, 0.14)
    property color pressedColor: Qt.rgba(1, 1, 1, 0.22)
    property bool checked: false
    property string accessibleName: ""
    property real level: 0.5
    property bool charging: false
    property real controlWidth: 26
    property real controlHeight: 24
    property real iconSize: 17
    property color shadowColor: "#000000"
    property real shadowOpacity: 0
    property real shadowOffset: 0

    signal clicked()
    signal wheeled(int delta)

    implicitWidth: root.controlWidth
    implicitHeight: root.controlHeight
    radius: Math.max(4, Math.min(14, root.controlHeight * 5 / 24))
    color: mouse.pressed ? pressedColor
                         : (mouse.containsMouse || checked ? hoverColor : "transparent")

    Behavior on color {
        ColorAnimation { duration: 90 }
    }

    Accessible.name: root.accessibleName

    // Vector artwork authored on an 18 x 18 grid. Rendering through Qt Quick
    // Shapes keeps curves and strokes resolution-independent at fractional DPI,
    // unlike a rasterized Canvas that gets resampled across device pixels.
    readonly property real strokeWidth: Math.max(1.25, 18 / Math.max(1, root.iconSize) * 1.05)
    readonly property bool foregroundIsLight: (root.foregroundColor.r * 0.299
                                               + root.foregroundColor.g * 0.587
                                               + root.foregroundColor.b * 0.114) > 0.5
    readonly property color chargingColor: root.foregroundIsLight ? "#11151d" : "#ffffff"
    readonly property var iconPaths: root.buildIconPaths(root.kind, root.level, root.charging)

    function fmt(value) {
        return (Math.round(value * 1000) / 1000).toString()
    }

    function circle(cx, cy, r) {
        const k = 0.5522847498307936 * r
        return "M " + fmt(cx) + " " + fmt(cy - r)
             + " C " + fmt(cx + k) + " " + fmt(cy - r) + " " + fmt(cx + r) + " " + fmt(cy - k) + " " + fmt(cx + r) + " " + fmt(cy)
             + " C " + fmt(cx + r) + " " + fmt(cy + k) + " " + fmt(cx + k) + " " + fmt(cy + r) + " " + fmt(cx) + " " + fmt(cy + r)
             + " C " + fmt(cx - k) + " " + fmt(cy + r) + " " + fmt(cx - r) + " " + fmt(cy + k) + " " + fmt(cx - r) + " " + fmt(cy)
             + " C " + fmt(cx - r) + " " + fmt(cy - k) + " " + fmt(cx - k) + " " + fmt(cy - r) + " " + fmt(cx) + " " + fmt(cy - r)
             + " Z"
    }

    function arc(cx, cy, r, a0, a1) {
        let delta = a1 - a0
        if (delta < 0)
            delta += Math.PI * 2
        const sx = cx + r * Math.cos(a0)
        const sy = cy + r * Math.sin(a0)
        const ex = cx + r * Math.cos(a1)
        const ey = cy + r * Math.sin(a1)
        const largeArc = delta > Math.PI ? 1 : 0
        return "M " + fmt(sx) + " " + fmt(sy)
             + " A " + fmt(r) + " " + fmt(r) + " 0 " + largeArc + " 1 "
             + fmt(ex) + " " + fmt(ey)
    }

    function roundRect(x, y, w, h, r) {
        return "M " + fmt(x + r) + " " + fmt(y)
             + " H " + fmt(x + w - r)
             + " Q " + fmt(x + w) + " " + fmt(y) + " " + fmt(x + w) + " " + fmt(y + r)
             + " V " + fmt(y + h - r)
             + " Q " + fmt(x + w) + " " + fmt(y + h) + " " + fmt(x + w - r) + " " + fmt(y + h)
             + " H " + fmt(x + r)
             + " Q " + fmt(x) + " " + fmt(y + h) + " " + fmt(x) + " " + fmt(y + h - r)
             + " V " + fmt(y + r)
             + " Q " + fmt(x) + " " + fmt(y) + " " + fmt(x + r) + " " + fmt(y)
             + " Z"
    }

    function buildIconPaths(kind, level, charging) {
        let fill = ""
        let stroke = ""
        let charge = ""
        const cx = 9
        const cy = 9
        const slash = "M 3.2 3.2 L 14.8 14.8"

        if (kind === "launcher") {
            const size = 5.2
            const gap = 2.4
            const startX = (18 - (size * 2 + gap)) / 2
            const startY = (18 - (size * 2 + gap)) / 2
            for (let row = 0; row < 2; ++row) {
                for (let col = 0; col < 2; ++col) {
                    fill += " " + roundRect(startX + col * (size + gap),
                                            startY + row * (size + gap),
                                            size, size, 1.4)
                }
            }
        } else if (kind === "menu") {
            for (let i = 0; i < 3; ++i)
                fill += " " + circle(cx, 4.2 + i * 4.8, 1.55)
        } else if (kind === "chevron-left" || kind === "chevron-right") {
            const direction = kind === "chevron-right" ? 1 : -1
            stroke = "M " + fmt(cx - direction * 2.6) + " 4.2"
                   + " L " + fmt(cx + direction * 2.6) + " 9"
                   + " L " + fmt(cx - direction * 2.6) + " 13.8"
        } else if (kind === "power") {
            stroke = arc(cx, cy + 1.0, 5.6, -Math.PI / 3, Math.PI * 4 / 3)
                   + " M 9 2.2 L 9 9.6"
        } else if (kind === "wifi" || kind === "wifi-off") {
            fill = circle(cx, 13.2, 1.1)
            for (let i = 1; i <= 3; ++i)
                stroke += " " + arc(cx, 13.2, i * 3.35, Math.PI * 1.24, Math.PI * 1.76)
            if (kind === "wifi-off")
                stroke += " " + slash
        } else if (kind === "ethernet") {
            stroke = "M 2.5 3.4 H 15.5 V 11.6 H 2.5 Z"
                   + " M 9 11.6 V 14.7 M 6.2 14.7 H 11.8"
        } else if (kind === "bluetooth" || kind === "bluetooth-off") {
            stroke = "M 9 1.8 L 9 16.2"
                   + " M 9 2.1 L 13.2 5.7 L 5.2 11.2"
                   + " M 9 15.9 L 13.2 12.3 L 5.2 6.8"
            if (kind === "bluetooth-off")
                stroke += " " + slash
        } else if (kind === "volume-high" || kind === "volume-low" || kind === "volume-mute") {
            fill = "M 2.4 6.9 L 5.1 6.9 L 8.4 4.0 L 8.4 14.0 L 5.1 11.1 L 2.4 11.1 Z"
            if (kind === "volume-mute") {
                stroke = "M 11.3 6.9 L 15.1 10.7 M 15.1 6.9 L 11.3 10.7"
            } else {
                stroke = arc(8.5, 9, 4.1, -Math.PI / 3.2, Math.PI / 3.2)
                if (kind === "volume-high")
                    stroke += " " + arc(8.5, 9, 7.0, -Math.PI / 3.2, Math.PI / 3.2)
            }
        } else if (kind === "search") {
            stroke = circle(7.4, 7.4, 4.6) + " M 10.9 10.9 L 15.2 15.2"
        } else if (kind === "notification") {
            stroke = "M 3.8 13.1 Q 5.9 11.5 5.9 8.1 Q 5.9 4.1 9 4.1"
                   + " Q 12.1 4.1 12.1 8.1 Q 12.1 11.5 14.2 13.1 Z"
            fill = circle(9, 14.6, 1.05)
        } else if (kind === "control") {
            stroke = "M 2.6 5.7 H 15.4 M 2.6 12.3 H 15.4"
            fill = circle(6.5, 5.7, 1.75) + " " + circle(11.7, 12.3, 1.75)
        } else if (kind === "battery") {
            stroke = "M 3.2 5.1 H 13.7 Q 14.8 5.1 14.8 6.2 V 11.8"
                   + " Q 14.8 12.9 13.7 12.9 H 3.2 Q 2.1 12.9 2.1 11.8 V 6.2"
                   + " Q 2.1 5.1 3.2 5.1 Z"
            fill = "M 15.45 7.55 H 16.5 V 10.45 H 15.45 Z"
            const fillWidth = Math.max(0, Math.min(9.85, 9.85 * level))
            if (fillWidth > 0.2) {
                fill += " M 3.55 6.65 H " + fmt(3.55 + fillWidth)
                      + " V 11.35 H 3.55 Z"
            }
            if (charging)
                charge = "M 9.8 4.8 L 6.8 9.5 L 8.9 9.5 L 7.8 13.2 L 11.4 8.2 L 9.3 8.2 Z"
        } else {
            for (let row = 0; row < 3; ++row) {
                for (let col = 0; col < 3; ++col)
                    fill += " " + circle(3.2 + col * 5.8, 3.2 + row * 5.8, 1.35)
            }
        }

        return { fill: fill, stroke: stroke, charge: charge }
    }

    Item {
        id: iconRoot
        anchors.centerIn: parent
        width: 18
        height: 18
        scale: root.iconSize / 18
        transformOrigin: Item.Center

        Repeater {
            model: 2

            delegate: Shape {
                readonly property bool isShadow: index === 0

                visible: !isShadow || root.shadowOpacity > 0.01
                anchors.centerIn: parent
                anchors.verticalCenterOffset: isShadow ? root.shadowOffset : 0
                width: 18
                height: 18
                preferredRendererType: Shape.CurveRenderer
                antialiasing: true

                ShapePath {
                    fillColor: isShadow ? root.shadowColor : root.foregroundColor
                    strokeColor: "transparent"
                    fillRule: ShapePath.OddEvenFill
                    PathSvg { path: root.iconPaths.fill }
                }

                ShapePath {
                    fillColor: "transparent"
                    strokeColor: isShadow ? root.shadowColor : root.foregroundColor
                    strokeWidth: root.strokeWidth
                    capStyle: ShapePath.RoundCap
                    joinStyle: ShapePath.RoundJoin
                    PathSvg { path: root.iconPaths.stroke }
                }

                ShapePath {
                    fillColor: isShadow ? root.shadowColor : root.chargingColor
                    strokeColor: "transparent"
                    PathSvg { path: root.iconPaths.charge }
                }
            }
        }
    }

    MouseArea {
        id: mouse
        anchors.fill: parent
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        onClicked: root.clicked()
    }

    WheelHandler {
        acceptedDevices: PointerDevice.Mouse
        onWheel: function(event) {
            if (event.angleDelta.y !== 0) {
                root.wheeled(event.angleDelta.y > 0 ? 5 : -5)
                event.accepted = true
            }
        }
    }
}
