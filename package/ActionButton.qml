import QtQuick 2.15

Rectangle {
    id: root

    property string text: ""
    property bool checked: false
    property bool danger: false
    property bool primary: false
    property color foregroundColor: "#ffffff"
    property color fillColor: "transparent"
    property color accentColor: "#3b82f6"
    property color hoverColor: Qt.rgba(1, 1, 1, 0.12)
    property color pressedColor: Qt.rgba(1, 1, 1, 0.20)
    property int fontSize: 13
    property int horizontalPadding: 12
    property int textAlignment: Text.AlignLeft

    signal clicked()

    implicitWidth: 200
    implicitHeight: 36
    radius: 7
    color: mouse.pressed
           ? (primary ? Qt.darker(accentColor, 1.18) : pressedColor)
           : mouse.containsMouse
             ? (primary ? Qt.lighter(accentColor, 1.08) : hoverColor)
             : (primary ? accentColor : fillColor)

    Behavior on color {
        ColorAnimation { duration: 100 }
    }

    Text {
        anchors.left: parent.left
        anchors.leftMargin: root.horizontalPadding
        anchors.right: parent.right
        anchors.rightMargin: root.checked ? 28 : root.horizontalPadding
        anchors.verticalCenter: parent.verticalCenter
        text: root.text
        horizontalAlignment: root.textAlignment
        color: root.primary ? "#ffffff"
                            : (root.danger ? "#ff6b6b" : root.foregroundColor)
        font.pixelSize: root.fontSize
        elide: Text.ElideRight
    }

    Text {
        visible: root.checked
        anchors.right: parent.right
        anchors.rightMargin: 12
        anchors.verticalCenter: parent.verticalCenter
        text: "✓"
        color: root.primary ? "#ffffff" : root.accentColor
        font.pixelSize: 13
        font.bold: true
    }

    MouseArea {
        id: mouse
        anchors.fill: parent
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        onClicked: root.clicked()
    }
}
