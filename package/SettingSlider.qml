import QtQuick 2.15

Item {
    id: root

    property string label: ""
    property real externalValue: 0
    property real from: 0
    property real to: 100
    property string suffix: ""
    property color labelColor: "#ffffff"
    property color trackColor: Qt.rgba(0.5, 0.5, 0.5, 0.30)
    property color accentColor: "#3b82f6"
    property color handleColor: "#ffffff"

    property real liveValue: externalValue
    readonly property real normalized: to > from
                                       ? Math.max(0, Math.min(1, (liveValue - from) / (to - from)))
                                       : 0

    signal valueEdited(real value)

    implicitWidth: 320
    implicitHeight: 40

    onExternalValueChanged: {
        if (!mouse.pressed)
            liveValue = externalValue
    }

    function updateFromMouse(mouseX) {
        const ratio = Math.max(0, Math.min(1, mouseX / trackArea.width))
        liveValue = from + ratio * (to - from)
        valueEdited(liveValue)
    }

    Text {
        id: labelText
        anchors.left: parent.left
        anchors.leftMargin: 6
        anchors.verticalCenter: parent.verticalCenter
        width: 82
        text: root.label
        color: root.labelColor
        font.pixelSize: 12
        elide: Text.ElideRight
    }

    Item {
        id: trackArea
        anchors.left: labelText.right
        anchors.leftMargin: 8
        anchors.right: valueText.left
        anchors.rightMargin: 10
        anchors.verticalCenter: parent.verticalCenter
        height: 28

        Rectangle {
            id: track
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            height: 4
            radius: 2
            color: root.trackColor
        }

        Rectangle {
            anchors.left: track.left
            anchors.verticalCenter: track.verticalCenter
            height: 4
            radius: 2
            width: track.width * root.normalized
            color: root.accentColor
        }

        Rectangle {
            width: 14
            height: 14
            radius: 7
            anchors.verticalCenter: track.verticalCenter
            x: Math.max(0, Math.min(track.width - width,
                                   track.width * root.normalized - width / 2))
            color: root.handleColor
            border.width: 2
            border.color: root.accentColor
        }

        MouseArea {
            id: mouse
            anchors.fill: parent
            anchors.topMargin: -6
            anchors.bottomMargin: -6
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onPressed: root.updateFromMouse(mouseX)
            onPositionChanged: {
                if (pressed)
                    root.updateFromMouse(mouseX)
            }
            onReleased: root.liveValue = root.externalValue
        }
    }

    Text {
        id: valueText
        anchors.right: parent.right
        anchors.rightMargin: 6
        anchors.verticalCenter: parent.verticalCenter
        width: 54
        horizontalAlignment: Text.AlignRight
        text: Math.round(root.liveValue) + root.suffix
        color: root.labelColor
        font.pixelSize: 11
    }
}
