import QtQuick 2.15

Rectangle {
    id: root

    property string label: ""
    property bool checked: false
    property color labelColor: "#ffffff"
    property color accentColor: "#3b82f6"
    property color trackOffColor: Qt.rgba(0.5, 0.5, 0.5, 0.35)
    property color hoverColor: Qt.rgba(1, 1, 1, 0.06)

    signal toggled(bool enabled)

    implicitWidth: 180
    implicitHeight: 34
    radius: 6
    color: mouse.containsMouse ? hoverColor : "transparent"

    Behavior on color {
        ColorAnimation { duration: 100 }
    }

    Text {
        anchors.left: parent.left
        anchors.leftMargin: 6
        anchors.right: toggle.left
        anchors.rightMargin: 8
        anchors.verticalCenter: parent.verticalCenter
        text: root.label
        color: root.labelColor
        font.pixelSize: 12
        elide: Text.ElideRight
    }

    Rectangle {
        id: toggle
        anchors.right: parent.right
        anchors.rightMargin: 6
        anchors.verticalCenter: parent.verticalCenter
        width: 38
        height: 21
        radius: 10.5
        color: root.checked ? root.accentColor : root.trackOffColor

        Behavior on color {
            ColorAnimation { duration: 120 }
        }

        Rectangle {
            width: 15
            height: 15
            radius: 7.5
            anchors.verticalCenter: parent.verticalCenter
            x: root.checked ? parent.width - width - 3 : 3
            color: "#ffffff"

            Behavior on x {
                NumberAnimation { duration: 120; easing.type: Easing.OutCubic }
            }
        }
    }

    MouseArea {
        id: mouse
        anchors.fill: parent
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        onClicked: root.toggled(!root.checked)
    }
}
