import QtQuick 2.15

Rectangle {
    id: root

    property var item: null
    property bool preferText: false
    property color foregroundColor: "#ffffff"
    property color hoverColor: Qt.rgba(1, 1, 1, 0.12)
    property color pressedColor: Qt.rgba(1, 1, 1, 0.20)
    property bool active: false
    property bool draggable: false
    property string trayKey: ""
    property bool dragActive: false
    property real controlSize: 24
    property real iconSize: 15
    property real cornerRadius: 5
    property string fontFamily: ""

    readonly property bool valid: item !== null && item !== undefined
                                 && (item.service !== undefined || item.key !== undefined)
    readonly property bool hasIcon: valid && !!item.icon && !!item.icon.length
                                    && iconImage.status === Image.Ready
    readonly property string fallbackText: {
        if (!valid)
            return "•"
        if (preferText && item.label)
            return String(item.label)
        const title = item.title ? String(item.title) : (item.id ? String(item.id) : "•")
        return title.length > 0 ? title.charAt(0).toUpperCase() : "•"
    }

    signal leftClicked(var anchor)
    signal rightClicked(var anchor)
    signal middleClicked(var anchor)
    signal wheeled(int delta)
    signal dragStarted(string key, real globalX)
    signal dragMoved(string key, real globalX)
    signal dragEnded(string key, real globalX, bool cancelled)

    implicitWidth: root.controlSize + (preferText && !hasIcon ? 1 : 0)
    implicitHeight: root.controlSize
    radius: root.cornerRadius
    scale: dragActive ? 1.15 : 1.0
    opacity: dragActive ? 0.55 : 1.0
    z: dragActive ? 2 : 0
    color: mouse.pressed ? pressedColor
                         : (mouse.containsMouse || active ? hoverColor : "transparent")

    Behavior on color {
        ColorAnimation { duration: 90 }
    }

    Behavior on scale {
        NumberAnimation { duration: 90; easing.type: Easing.OutCubic }
    }

    Behavior on opacity {
        NumberAnimation { duration: 90 }
    }

    Image {
        id: iconImage
        anchors.centerIn: parent
        width: root.iconSize
        height: root.iconSize
        source: root.valid && root.item.icon ? root.item.icon : ""
        visible: root.valid && !!root.item.icon && root.item.icon.length > 0
                 && status === Image.Ready
        fillMode: Image.PreserveAspectFit
        smooth: true
        cache: true
        mipmap: true
    }

    Text {
        anchors.centerIn: parent
        visible: !root.hasIcon
        text: root.fallbackText
        color: root.foregroundColor
        font.family: root.fontFamily
        font.pixelSize: Math.max(9, Math.min(30,
                                               root.iconSize * (root.preferText ? 0.75 : 0.6875)))
        font.bold: root.preferText
    }

    Accessible.name: root.valid && root.item.title ? String(root.item.title) : ""

    MouseArea {
        id: mouse
        property bool dragPressed: false
        property bool dragging: false
        property real pressGlobalX: 0
        property real lastGlobalX: 0

        anchors.fill: parent
        hoverEnabled: true
        acceptedButtons: Qt.LeftButton | Qt.RightButton | Qt.MiddleButton
        preventStealing: true
        cursorShape: dragging ? Qt.ClosedHandCursor : Qt.PointingHandCursor

        onPressed: function(event) {
            if (event.button !== Qt.LeftButton || !root.draggable)
                return
            const point = mapToGlobal(event.x, event.y)
            dragPressed = true
            dragging = false
            pressGlobalX = point.x
            lastGlobalX = point.x
        }

        onPositionChanged: function(event) {
            if (!dragPressed || !root.draggable)
                return
            const point = mapToGlobal(event.x, event.y)
            lastGlobalX = point.x
            if (!dragging && Math.abs(point.x - pressGlobalX) >= 8) {
                dragging = true
                root.dragStarted(root.trayKey, point.x)
            }
            if (dragging)
                root.dragMoved(root.trayKey, point.x)
        }

        onReleased: function(event) {
            if (event.button !== Qt.LeftButton)
                return
            if (dragging) {
                const point = mapToGlobal(event.x, event.y)
                dragging = false
                dragPressed = false
                root.dragEnded(root.trayKey, point.x, false)
            } else {
                dragPressed = false
                root.leftClicked(root)
            }
        }

        onCanceled: {
            if (dragging)
                root.dragEnded(root.trayKey, lastGlobalX, true)
            dragging = false
            dragPressed = false
        }

        onClicked: function(event) {
            if (event.button === Qt.RightButton)
                root.rightClicked(root)
            else if (event.button === Qt.MiddleButton)
                root.middleClicked(root)
        }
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
