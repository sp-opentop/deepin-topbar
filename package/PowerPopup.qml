import QtQuick 2.15
import org.deepin.ds 1.0

PanelPopup {
    id: root

    property string pendingAction: ""
    property string errorText: ""
    readonly property bool confirmMode: pendingAction.length > 0

    readonly property bool darkTheme: Applet.foregroundColor === "#ffffff"
    readonly property color primaryText: Applet.foregroundColor
    readonly property color mutedText: darkTheme ? "#aeb8ca" : "#5d6675"
    readonly property color hoverColor: darkTheme ? Qt.rgba(1, 1, 1, 0.11)
                                                  : Qt.rgba(0, 0, 0, 0.07)
    readonly property color pressedColor: darkTheme ? Qt.rgba(1, 1, 1, 0.18)
                                                    : Qt.rgba(0, 0, 0, 0.12)
    readonly property color dividerColor: darkTheme ? Qt.rgba(1, 1, 1, 0.10)
                                                    : Qt.rgba(0, 0, 0, 0.08)

    width: 228
    height: confirmMode ? 194 : (errorText.length > 0 ? 238 : 216)
    windowTitle: "dde-shell/topbar-power"

    onPopupVisibleChanged: {
        if (!popupVisible) {
            pendingAction = ""
            errorText = ""
        }
    }

    function actionTitle(action) {
        if (action === "logout")
            return "注销"
        if (action === "reboot")
            return "重启"
        if (action === "shutdown")
            return "关机"
        return ""
    }

    function actionDetail(action) {
        if (action === "logout")
            return "当前登录会话将结束，未保存的内容可能丢失。"
        if (action === "reboot")
            return "计算机将重新启动。"
        if (action === "shutdown")
            return "计算机将关闭，所有程序都会退出。"
        return ""
    }

    function ask(action) {
        errorText = ""
        pendingAction = action
    }

    function runAction(action) {
        if (Applet.performPowerAction(action)) {
            pendingAction = ""
            errorText = ""
            close()
        } else {
            errorText = "操作未成功，请检查系统服务或权限后重试。"
        }
    }

    PopupSurface {
        anchors.fill: parent
    }

    Column {
        visible: !root.confirmMode
        anchors.fill: parent
        anchors.margins: 8
        spacing: 2

        ActionButton {
            width: parent.width
            text: "锁定屏幕"
            foregroundColor: root.primaryText
            accentColor: "#3b82f6"
            hoverColor: root.hoverColor
            pressedColor: root.pressedColor
            onClicked: root.runAction("lock")
        }

        ActionButton {
            width: parent.width
            text: "注销…"
            foregroundColor: root.primaryText
            accentColor: "#3b82f6"
            hoverColor: root.hoverColor
            pressedColor: root.pressedColor
            onClicked: root.ask("logout")
        }

        Rectangle {
            width: parent.width
            height: 1
            color: root.dividerColor
        }

        ActionButton {
            width: parent.width
            text: "重启…"
            foregroundColor: root.primaryText
            accentColor: "#3b82f6"
            hoverColor: root.hoverColor
            pressedColor: root.pressedColor
            onClicked: root.ask("reboot")
        }

        ActionButton {
            width: parent.width
            text: "关机…"
            foregroundColor: root.primaryText
            accentColor: "#3b82f6"
            hoverColor: root.hoverColor
            pressedColor: root.pressedColor
            onClicked: root.ask("shutdown")
        }

        Rectangle {
            width: parent.width
            height: 1
            color: root.dividerColor
        }

        ActionButton {
            width: parent.width
            text: "睡眠"
            foregroundColor: root.primaryText
            accentColor: "#3b82f6"
            hoverColor: root.hoverColor
            pressedColor: root.pressedColor
            onClicked: root.runAction("suspend")
        }

        Text {
            visible: root.errorText.length > 0
            width: parent.width
            height: 22
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
            text: root.errorText
            color: "#ff7a7a"
            font.pixelSize: 10
            elide: Text.ElideRight
        }
    }

    Column {
        visible: root.confirmMode
        anchors.fill: parent
        anchors.margins: 12
        spacing: 10

        Text {
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            text: "确定要" + root.actionTitle(root.pendingAction) + "吗？"
            color: root.primaryText
            font.pixelSize: 14
            font.bold: true
        }

        Text {
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.WordWrap
            text: root.actionDetail(root.pendingAction)
            color: root.mutedText
            font.pixelSize: 11
        }

        Text {
            visible: root.errorText.length > 0
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.WordWrap
            text: root.errorText
            color: "#ff7a7a"
            font.pixelSize: 10
        }

        Item {
            width: parent.width
            height: 34

            TopbarTextButton {
                anchors.left: parent.left
                width: 76
                height: 32
                text: "取消"
                foregroundColor: root.primaryText
                hoverColor: root.hoverColor
                pressedColor: root.pressedColor
                onClicked: {
                    root.pendingAction = ""
                    root.errorText = ""
                }
            }

            ActionButton {
                anchors.right: parent.right
                width: 86
                height: 32
                text: "确定" + root.actionTitle(root.pendingAction)
                primary: true
                accentColor: "#d94b4b"
                foregroundColor: root.primaryText
                onClicked: root.runAction(root.pendingAction)
            }
        }
    }
}
