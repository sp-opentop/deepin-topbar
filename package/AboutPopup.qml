import QtQuick 2.15
import org.deepin.ds 1.0

PanelPopup {
    id: root

    readonly property bool darkTheme: Applet.foregroundColor === "#ffffff"
    readonly property color primaryText: Applet.foregroundColor
    readonly property color mutedText: darkTheme ? "#c8d1df" : "#5d6675"
    readonly property color hoverColor: darkTheme ? Qt.rgba(1, 1, 1, 0.11)
                                                  : Qt.rgba(0, 0, 0, 0.07)

    width: 300
    height: 152
    windowTitle: "dde-shell/topbar-about"

    PopupSurface {
        anchors.fill: parent
    }

    Column {
        anchors.fill: parent
        anchors.margins: 16
        spacing: 10

        Text {
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            text: "Deepin 顶栏"
            color: root.primaryText
            font.pixelSize: 17
            font.bold: true
        }

        Text {
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            text: "版本 " + Applet.version
            color: root.mutedText
            font.pixelSize: 11
        }

        Rectangle {
            width: parent.width
            height: 1
            color: root.darkTheme ? Qt.rgba(1, 1, 1, 0.10) : Qt.rgba(0, 0, 0, 0.08)
        }

        TopbarTextButton {
            anchors.horizontalCenter: parent.horizontalCenter
            width: 80
            height: 30
            text: "关闭"
            foregroundColor: root.primaryText
            hoverColor: root.hoverColor
            pressedColor: root.darkTheme ? Qt.rgba(1, 1, 1, 0.18)
                                         : Qt.rgba(0, 0, 0, 0.12)
            onClicked: root.close()
        }
    }
}
