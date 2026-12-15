import QtQuick 2.15

Rectangle {
    id: root

    property string text: ""
    property color foregroundColor: "#ffffff"
    property color accentColor: "#3b82f6"
    property color hoverColor: Qt.rgba(1, 1, 1, 0.14)
    property color pressedColor: Qt.rgba(1, 1, 1, 0.22)
    property int fontSize: 13
    property bool bold: false
    property bool checked: false
    property real cornerRadius: 7
    property string fontFamily: ""

    signal clicked()

    implicitWidth: 34
    implicitHeight: 28
    radius: root.cornerRadius
    color: mouse.pressed ? pressedColor
                         : (mouse.containsMouse || checked ? hoverColor : "transparent")
    border.width: checked ? 1 : 0
    border.color: accentColor

    Behavior on color {
        ColorAnimation { duration: 100 }
    }

    Text {
        anchors.centerIn: parent
        text: root.text
        color: root.foregroundColor
        font.family: root.fontFamily
        font.pixelSize: root.fontSize
        font.bold: root.bold
    }

    MouseArea {
        id: mouse
        anchors.fill: parent
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        onClicked: root.clicked()
    }
}
