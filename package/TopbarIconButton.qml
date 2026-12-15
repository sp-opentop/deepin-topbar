import QtQuick 2.15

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

    Canvas {
        id: iconCanvas
        anchors.centerIn: parent
        width: root.iconSize
        height: root.iconSize
        antialiasing: true

        onPaint: {
            const ctx = getContext("2d")
            ctx.clearRect(0, 0, width, height)
            ctx.save()
            ctx.scale(width / 18, height / 18)
            ctx.fillStyle = root.foregroundColor
            ctx.strokeStyle = root.foregroundColor
            ctx.lineWidth = Math.max(1.25, 18 / root.iconSize * 1.05)
            ctx.lineCap = "round"
            ctx.lineJoin = "round"

            // The vector artwork is authored on an 18 x 18 grid.
            const cx = 9
            const cy = 9

            function drawSlash() {
                ctx.beginPath()
                ctx.moveTo(3.2, 3.2)
                ctx.lineTo(14.8, 14.8)
                ctx.stroke()
            }

            function drawSpeaker() {
                ctx.beginPath()
                ctx.moveTo(2.4, 6.9)
                ctx.lineTo(5.1, 6.9)
                ctx.lineTo(8.4, 4.0)
                ctx.lineTo(8.4, 14.0)
                ctx.lineTo(5.1, 11.1)
                ctx.lineTo(2.4, 11.1)
                ctx.closePath()
                ctx.fill()
            }

            if (root.kind === "launcher") {
                const size = 5.2
                const gap = 2.4
                const startX = (18 - (size * 2 + gap)) / 2
                const startY = (18 - (size * 2 + gap)) / 2
                for (let row = 0; row < 2; ++row) {
                    for (let col = 0; col < 2; ++col) {
                        const x = startX + col * (size + gap)
                        const y = startY + row * (size + gap)
                        ctx.beginPath()
                        ctx.moveTo(x + 1.4, y)
                        ctx.lineTo(x + size - 1.4, y)
                        ctx.quadraticCurveTo(x + size, y, x + size, y + 1.4)
                        ctx.lineTo(x + size, y + size - 1.4)
                        ctx.quadraticCurveTo(x + size, y + size, x + size - 1.4, y + size)
                        ctx.lineTo(x + 1.4, y + size)
                        ctx.quadraticCurveTo(x, y + size, x, y + size - 1.4)
                        ctx.lineTo(x, y + 1.4)
                        ctx.quadraticCurveTo(x, y, x + 1.4, y)
                        ctx.closePath()
                        ctx.fill()
                    }
                }
            } else if (root.kind === "menu") {
                for (let i = 0; i < 3; ++i) {
                    ctx.beginPath()
                    ctx.arc(cx, 4.2 + i * 4.8, 1.55, 0, Math.PI * 2)
                    ctx.fill()
                }
            } else if (root.kind === "chevron-left" || root.kind === "chevron-right") {
                const direction = root.kind === "chevron-right" ? 1 : -1
                ctx.beginPath()
                ctx.moveTo(cx - direction * 2.6, 4.2)
                ctx.lineTo(cx + direction * 2.6, 9.0)
                ctx.lineTo(cx - direction * 2.6, 13.8)
                ctx.stroke()
            } else if (root.kind === "power") {
                const radius = 5.6
                ctx.beginPath()
                ctx.arc(cx, cy + 1.0, radius, -Math.PI / 3, Math.PI * 4 / 3, false)
                ctx.stroke()
                ctx.beginPath()
                ctx.moveTo(cx, 2.2)
                ctx.lineTo(cx, cy + 0.6)
                ctx.stroke()
            } else if (root.kind === "wifi" || root.kind === "wifi-off") {
                ctx.beginPath()
                ctx.arc(cx, 13.2, 1.1, 0, Math.PI * 2)
                ctx.fill()
                for (let i = 1; i <= 3; ++i) {
                    const r = i * 3.35
                    ctx.beginPath()
                    ctx.arc(cx, 13.2, r, Math.PI * 1.24, Math.PI * 1.76, false)
                    ctx.stroke()
                }
                if (root.kind === "wifi-off")
                    drawSlash()
            } else if (root.kind === "ethernet") {
                ctx.strokeRect(2.5, 3.4, 13, 8.2)
                ctx.beginPath()
                ctx.moveTo(cx, 11.6)
                ctx.lineTo(cx, 14.7)
                ctx.moveTo(6.2, 14.7)
                ctx.lineTo(11.8, 14.7)
                ctx.stroke()
            } else if (root.kind === "bluetooth" || root.kind === "bluetooth-off") {
                ctx.beginPath()
                ctx.moveTo(cx, 1.8)
                ctx.lineTo(cx, 16.2)
                ctx.moveTo(cx, 2.1)
                ctx.lineTo(cx + 4.2, 5.7)
                ctx.lineTo(cx - 3.8, 11.2)
                ctx.moveTo(cx, 15.9)
                ctx.lineTo(cx + 4.2, 12.3)
                ctx.lineTo(cx - 3.8, 6.8)
                ctx.stroke()
                if (root.kind === "bluetooth-off")
                    drawSlash()
            } else if (root.kind === "volume-high" || root.kind === "volume-low"
                       || root.kind === "volume-mute") {
                drawSpeaker()
                if (root.kind === "volume-mute") {
                    ctx.beginPath()
                    ctx.moveTo(11.3, 6.9)
                    ctx.lineTo(15.1, 10.7)
                    ctx.moveTo(15.1, 6.9)
                    ctx.lineTo(11.3, 10.7)
                    ctx.stroke()
                } else {
                    ctx.beginPath()
                    ctx.arc(8.5, 9, 4.1, -Math.PI / 3.2, Math.PI / 3.2, false)
                    ctx.stroke()
                    if (root.kind === "volume-high") {
                        ctx.beginPath()
                        ctx.arc(8.5, 9, 7.0, -Math.PI / 3.2, Math.PI / 3.2, false)
                        ctx.stroke()
                    }
                }
            } else if (root.kind === "search") {
                ctx.beginPath()
                ctx.arc(7.4, 7.4, 4.6, 0, Math.PI * 2, false)
                ctx.stroke()
                ctx.beginPath()
                ctx.moveTo(10.9, 10.9)
                ctx.lineTo(15.2, 15.2)
                ctx.stroke()
            } else if (root.kind === "notification") {
                ctx.beginPath()
                ctx.moveTo(3.8, 13.1)
                ctx.quadraticCurveTo(5.9, 11.5, 5.9, 8.1)
                ctx.quadraticCurveTo(5.9, 4.1, 9.0, 4.1)
                ctx.quadraticCurveTo(12.1, 4.1, 12.1, 8.1)
                ctx.quadraticCurveTo(12.1, 11.5, 14.2, 13.1)
                ctx.closePath()
                ctx.stroke()
                ctx.beginPath()
                ctx.arc(9.0, 14.6, 1.05, 0, Math.PI * 2)
                ctx.fill()
            } else if (root.kind === "control") {
                ctx.beginPath()
                ctx.moveTo(2.6, 5.7)
                ctx.lineTo(15.4, 5.7)
                ctx.moveTo(2.6, 12.3)
                ctx.lineTo(15.4, 12.3)
                ctx.stroke()
                ctx.beginPath()
                ctx.arc(6.5, 5.7, 1.75, 0, Math.PI * 2)
                ctx.fill()
                ctx.beginPath()
                ctx.arc(11.7, 12.3, 1.75, 0, Math.PI * 2)
                ctx.fill()
            } else if (root.kind === "battery") {
                ctx.beginPath()
                ctx.moveTo(3.2, 5.1)
                ctx.lineTo(13.7, 5.1)
                ctx.quadraticCurveTo(14.8, 5.1, 14.8, 6.2)
                ctx.lineTo(14.8, 11.8)
                ctx.quadraticCurveTo(14.8, 12.9, 13.7, 12.9)
                ctx.lineTo(3.2, 12.9)
                ctx.quadraticCurveTo(2.1, 12.9, 2.1, 11.8)
                ctx.lineTo(2.1, 6.2)
                ctx.quadraticCurveTo(2.1, 5.1, 3.2, 5.1)
                ctx.closePath()
                ctx.stroke()
                ctx.fillRect(15.45, 7.55, 1.05, 2.9)
                const fillWidth = Math.max(0, Math.min(9.85, 9.85 * root.level))
                if (fillWidth > 0.2)
                    ctx.fillRect(3.55, 6.65, fillWidth, 4.7)
                if (root.charging) {
                    ctx.fillStyle = "#ffffff"
                    ctx.beginPath()
                    ctx.moveTo(9.8, 4.8)
                    ctx.lineTo(6.8, 9.5)
                    ctx.lineTo(8.9, 9.5)
                    ctx.lineTo(7.8, 13.2)
                    ctx.lineTo(11.4, 8.2)
                    ctx.lineTo(9.3, 8.2)
                    ctx.closePath()
                    ctx.fill()
                }
            } else {
                for (let row = 0; row < 3; ++row) {
                    for (let col = 0; col < 3; ++col) {
                        ctx.beginPath()
                        ctx.arc(3.2 + col * 5.8, 3.2 + row * 5.8, 1.35, 0, Math.PI * 2)
                        ctx.fill()
                    }
                }
            }
            ctx.restore()
        }

        Connections {
            target: root
            function onKindChanged() { iconCanvas.requestPaint() }
            function onIconSizeChanged() { iconCanvas.requestPaint() }
            function onForegroundColorChanged() { iconCanvas.requestPaint() }
            function onLevelChanged() { iconCanvas.requestPaint() }
            function onChargingChanged() { iconCanvas.requestPaint() }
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
