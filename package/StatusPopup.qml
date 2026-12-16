import QtQuick 2.15
import org.deepin.ds 1.0

PanelPopup {
    id: root

    property string mode: "network"

    readonly property bool darkTheme: Applet.foregroundColor === "#ffffff"
    readonly property color primaryText: Applet.foregroundColor
    readonly property color mutedText: darkTheme ? "#c8d1df" : "#5d6675"
    readonly property color accentColor: "#3b82f6"
    readonly property color successColor: "#32d583"
    readonly property color dividerColor: darkTheme ? Qt.rgba(1, 1, 1, 0.10)
                                                    : Qt.rgba(0, 0, 0, 0.08)
    readonly property color hoverColor: darkTheme ? Qt.rgba(1, 1, 1, 0.11)
                                                  : Qt.rgba(0, 0, 0, 0.07)
    readonly property color pressedColor: darkTheme ? Qt.rgba(1, 1, 1, 0.18)
                                                    : Qt.rgba(0, 0, 0, 0.12)
    readonly property color trackColor: darkTheme ? Qt.rgba(1, 1, 1, 0.22)
                                                  : Qt.rgba(0, 0, 0, 0.16)

    width: 292
    height: mode === "network" ? 196
            : mode === "bluetooth" ? 206
            : mode === "volume" ? 176
            : 170
    windowTitle: "dde-shell/topbar-status-" + mode

    onPopupVisibleChanged: {
        if (popupVisible)
            Applet.systemStatus.refresh()
    }

    function titleFor(mode) {
        if (mode === "network")
            return "网络"
        if (mode === "bluetooth")
            return "蓝牙"
        if (mode === "volume")
            return "音量"
        if (mode === "battery")
            return "电池"
        return ""
    }

    function networkStateText() {
        if (!Applet.systemStatus.networkAvailable)
            return "网络服务不可用"
        const status = Applet.systemStatus.networkStatus
        if (status === "connected")
            return "已连接"
        if (status === "connecting")
            return "正在连接…"
        if (status === "unavailable")
            return "网络硬件不可用"
        return "未连接"
    }

    function networkTypeText() {
        const type = Applet.systemStatus.networkType
        if (type === "wifi")
            return "Wi-Fi"
        if (type === "ethernet")
            return "以太网"
        if (type === "vpn")
            return "VPN"
        if (type === "cellular")
            return "移动网络"
        return type === "other" ? "其他连接" : "无活动连接"
    }

    PopupSurface {
        anchors.fill: parent
    }

    Item {
        id: header
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        height: 38

        Text {
            anchors.left: parent.left
            anchors.leftMargin: 13
            anchors.verticalCenter: parent.verticalCenter
            text: root.titleFor(root.mode)
            color: root.primaryText
            font.pixelSize: 13
            font.bold: true
        }

        TopbarTextButton {
            anchors.right: parent.right
            anchors.rightMargin: 5
            anchors.verticalCenter: parent.verticalCenter
            width: 26
            height: 26
            text: "×"
            fontSize: 15
            foregroundColor: root.mutedText
            hoverColor: root.hoverColor
            pressedColor: root.pressedColor
            onClicked: root.close()
        }
    }

    Rectangle {
        id: headerDivider
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: header.bottom
        height: 1
        color: root.dividerColor
    }

    Column {
        visible: root.mode === "network"
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: headerDivider.bottom
        anchors.margins: 12
        spacing: 7

        Row {
            width: parent.width
            spacing: 8

            Rectangle {
                anchors.verticalCenter: parent.verticalCenter
                width: 8
                height: 8
                radius: 4
                color: Applet.systemStatus.networkOnline ? root.successColor : root.mutedText
            }

            Text {
                anchors.verticalCenter: parent.verticalCenter
                text: root.networkStateText()
                color: Applet.systemStatus.networkOnline ? root.successColor : root.primaryText
                font.pixelSize: 12
                font.bold: true
            }
        }

        Text {
            width: parent.width
            text: Applet.systemStatus.networkName.length > 0
                  ? Applet.systemStatus.networkName : root.networkTypeText()
            color: root.primaryText
            font.pixelSize: 15
            font.bold: true
            elide: Text.ElideRight
        }

        Text {
            width: parent.width
            text: Applet.systemStatus.networkName.length > 0
                  ? root.networkTypeText() : "可在系统控制中心选择网络"
            color: root.mutedText
            font.pixelSize: 10
            elide: Text.ElideRight
        }

        ActionButton {
            width: parent.width
            height: 31
            text: "打开网络设置…"
            primary: true
            fontSize: 12
            foregroundColor: root.primaryText
            accentColor: root.accentColor
            onClicked: {
                Applet.systemStatus.openNetworkSettings()
                root.close()
            }
        }
    }

    Column {
        visible: root.mode === "bluetooth"
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: headerDivider.bottom
        anchors.margins: 12
        spacing: 7

        Text {
            width: parent.width
            text: !Applet.systemStatus.bluetoothAvailable
                  ? "未检测到蓝牙适配器"
                  : (Applet.systemStatus.bluetoothEnabled ? "蓝牙已开启" : "蓝牙已关闭")
            color: Applet.systemStatus.bluetoothEnabled ? root.successColor : root.primaryText
            font.pixelSize: 14
            font.bold: true
        }

        Text {
            width: parent.width
            text: Applet.systemStatus.bluetoothName.length > 0
                  ? Applet.systemStatus.bluetoothName : "没有可用的蓝牙适配器"
            color: root.mutedText
            font.pixelSize: 11
            elide: Text.ElideRight
        }

        ActionButton {
            visible: Applet.systemStatus.bluetoothAvailable
            width: parent.width
            height: 31
            text: Applet.systemStatus.bluetoothEnabled ? "关闭蓝牙" : "开启蓝牙"
            primary: !Applet.systemStatus.bluetoothEnabled
            fontSize: 12
            foregroundColor: root.primaryText
            accentColor: root.accentColor
            hoverColor: root.hoverColor
            pressedColor: root.pressedColor
            onClicked: Applet.systemStatus.toggleBluetooth()
        }

        ActionButton {
            width: parent.width
            height: 31
            text: "蓝牙设置…"
            fontSize: 12
            foregroundColor: root.primaryText
            accentColor: root.accentColor
            hoverColor: root.hoverColor
            pressedColor: root.pressedColor
            onClicked: {
                Applet.systemStatus.openBluetoothSettings()
                root.close()
            }
        }
    }

    Column {
        visible: root.mode === "volume"
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: headerDivider.bottom
        anchors.margins: 12
        spacing: 8

        SettingSlider {
            width: parent.width
            label: "输出音量"
            from: 0
            to: 100
            suffix: "%"
            externalValue: Applet.systemStatus.volume
            labelColor: root.primaryText
            trackColor: root.trackColor
            accentColor: root.accentColor
            handleColor: "#ffffff"
            onValueEdited: function(value) { Applet.systemStatus.setVolume(Math.round(value)) }
        }

        Text {
            width: parent.width
            text: Applet.systemStatus.audioSinkName.length > 0
                  ? Applet.systemStatus.audioSinkName : "未检测到默认音频输出设备"
            color: root.mutedText
            font.pixelSize: 10
            elide: Text.ElideRight
        }

        ActionButton {
            width: parent.width
            height: 31
            text: Applet.systemStatus.muted ? "取消静音" : "静音"
            visible: Applet.systemStatus.audioAvailable
            fontSize: 12
            foregroundColor: root.primaryText
            accentColor: root.accentColor
            hoverColor: root.hoverColor
            pressedColor: root.pressedColor
            onClicked: Applet.systemStatus.toggleMute()
        }
    }

    Column {
        visible: root.mode === "battery"
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: headerDivider.bottom
        anchors.margins: 14
        spacing: 8

        Text {
            width: parent.width
            text: Applet.systemStatus.batteryPercent + "%"
            color: root.primaryText
            font.pixelSize: 26
            font.bold: true
        }

        Rectangle {
            width: parent.width
            height: 6
            radius: 3
            color: root.trackColor

            Rectangle {
                width: parent.width * Math.max(0, Math.min(1, Applet.systemStatus.batteryPercent / 100))
                height: parent.height
                radius: 3
                color: Applet.systemStatus.batteryCharging ? root.successColor
                                                           : (Applet.systemStatus.batteryPercent <= 20
                                                              ? "#ff6b6b" : root.accentColor)
            }
        }

        Text {
            width: parent.width
            text: Applet.systemStatus.batteryDetail.length > 0
                  ? Applet.systemStatus.batteryDetail : "电池状态正常"
            color: root.mutedText
            font.pixelSize: 11
        }
    }
}
