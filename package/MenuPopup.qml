import QtQuick 2.15
import org.deepin.ds 1.0

PanelPopup {
    id: root

    signal requestSettings()
    signal requestAbout()
    signal requestPower()

    readonly property bool darkTheme: Applet.foregroundColor === "#ffffff"
    readonly property color primaryText: Applet.foregroundColor
    readonly property color hoverColor: darkTheme ? Qt.rgba(1, 1, 1, 0.11)
                                                  : Qt.rgba(0, 0, 0, 0.07)
    readonly property color pressedColor: darkTheme ? Qt.rgba(1, 1, 1, 0.18)
                                                    : Qt.rgba(0, 0, 0, 0.12)
    readonly property color dividerColor: darkTheme ? Qt.rgba(1, 1, 1, 0.10)
                                                    : Qt.rgba(0, 0, 0, 0.08)

    width: 288
    height: 284
    windowTitle: "dde-shell/topbar-menu"

    PopupSurface {
        anchors.fill: parent
    }

    Column {
        anchors.fill: parent
        anchors.margins: 8
        spacing: 2

        ActionButton {
            width: parent.width
            height: 34
            text: "关于 Deepin 顶栏"
            fontSize: 12
            foregroundColor: root.primaryText
            accentColor: "#3b82f6"
            hoverColor: root.hoverColor
            pressedColor: root.pressedColor
            onClicked: root.requestAbout()
        }

        ActionButton {
            width: parent.width
            height: 34
            text: "打开系统控制中心"
            fontSize: 12
            foregroundColor: root.primaryText
            accentColor: "#3b82f6"
            hoverColor: root.hoverColor
            pressedColor: root.pressedColor
            onClicked: {
                Applet.systemStatus.toggleControlCenter()
                root.close()
            }
        }

        ActionButton {
            width: parent.width
            height: 34
            text: "顶栏设置…"
            fontSize: 12
            foregroundColor: root.primaryText
            accentColor: "#3b82f6"
            hoverColor: root.hoverColor
            pressedColor: root.pressedColor
            onClicked: root.requestSettings()
        }

        Rectangle {
            width: parent.width
            height: 1
            color: root.dividerColor
        }

        ActionButton {
            width: parent.width
            height: 34
            text: "自动隐藏"
            checked: Applet.autoHide
            fontSize: 12
            foregroundColor: root.primaryText
            accentColor: "#3b82f6"
            hoverColor: root.hoverColor
            pressedColor: root.pressedColor
            onClicked: Applet.autoHide = !Applet.autoHide
        }

        ActionButton {
            width: parent.width
            height: 34
            text: "预留屏幕工作区"
            checked: Applet.reserveSpace
            fontSize: 12
            foregroundColor: root.primaryText
            accentColor: "#3b82f6"
            hoverColor: root.hoverColor
            pressedColor: root.pressedColor
            onClicked: Applet.reserveSpace = !Applet.reserveSpace
        }

        Rectangle {
            width: parent.width
            height: 1
            color: root.dividerColor
        }

        ActionButton {
            width: parent.width
            height: 34
            text: "锁屏"
            fontSize: 12
            foregroundColor: root.primaryText
            accentColor: "#3b82f6"
            hoverColor: root.hoverColor
            pressedColor: root.pressedColor
            onClicked: {
                Applet.performPowerAction("lock")
                root.close()
            }
        }

        ActionButton {
            width: parent.width
            height: 34
            text: "电源菜单…"
            danger: true
            fontSize: 12
            foregroundColor: root.primaryText
            accentColor: "#3b82f6"
            hoverColor: root.hoverColor
            pressedColor: root.pressedColor
            onClicked: root.requestPower()
        }
    }
}
