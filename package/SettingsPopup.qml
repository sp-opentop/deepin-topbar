import QtQuick 2.15
import QtQuick.Window 2.15
import org.deepin.ds 1.0

PanelPopup {
    id: root

    property bool confirmReset: false

    readonly property bool darkTheme: Applet.foregroundColor === "#ffffff"
    readonly property color primaryText: Applet.foregroundColor
    readonly property color mutedText: darkTheme ? "#c8d1df" : "#5d6675"
    readonly property color accentColor: "#3b82f6"
    readonly property color dividerColor: darkTheme ? Qt.rgba(1, 1, 1, 0.10)
                                                    : Qt.rgba(0, 0, 0, 0.08)
    readonly property color hoverColor: darkTheme ? Qt.rgba(1, 1, 1, 0.11)
                                                  : Qt.rgba(0, 0, 0, 0.07)
    readonly property color pressedColor: darkTheme ? Qt.rgba(1, 1, 1, 0.18)
                                                    : Qt.rgba(0, 0, 0, 0.12)
    readonly property color inputBackground: darkTheme ? Qt.rgba(1, 1, 1, 0.08)
                                                       : Qt.rgba(0, 0, 0, 0.05)
    readonly property color trackColor: darkTheme ? Qt.rgba(1, 1, 1, 0.22)
                                                  : Qt.rgba(0, 0, 0, 0.16)
    readonly property bool dockAppearanceActive: !!Applet.syncDockAppearance
                                                 && Applet.systemOpacityAvailable

    width: 440
    height: Math.max(360, Math.min(620, Screen.desktopAvailableHeight - 48))
    windowTitle: "dde-shell/topbar-settings"

    onPopupVisibleChanged: {
        if (popupVisible)
            confirmReset = false
    }

    PopupSurface {
        anchors.fill: parent
    }

    Item {
        id: header
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        height: 46

        Text {
            anchors.left: parent.left
            anchors.leftMargin: 16
            anchors.verticalCenter: parent.verticalCenter
            text: "顶栏设置"
            color: root.primaryText
            font.pixelSize: 15
            font.bold: true
        }

        TopbarTextButton {
            anchors.right: parent.right
            anchors.rightMargin: 10
            anchors.verticalCenter: parent.verticalCenter
            width: 30
            height: 30
            text: "×"
            fontSize: 17
            foregroundColor: root.mutedText
            hoverColor: root.hoverColor
            pressedColor: root.pressedColor
            onClicked: root.close()
        }
    }

    Rectangle {
        id: headerDivider
        anchors.top: header.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        height: 1
        color: root.dividerColor
    }

    Flickable {
        id: flick
        anchors.top: headerDivider.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: footer.top
        clip: true
        contentWidth: width
        contentHeight: contentColumn.implicitHeight + 24
        boundsBehavior: Flickable.StopAtBounds

        Column {
            id: contentColumn
            x: 16
            y: 10
            width: flick.width - 32
            spacing: 6

            Text {
                text: "外观"
                color: root.primaryText
                font.pixelSize: 13
                font.bold: true
                topPadding: 4
                bottomPadding: 2
            }

            SettingSwitch {
                width: parent.width
                label: "跟随 Dock 透明度与配色（blendColor）"
                checked: !!Applet.syncDockAppearance
                labelColor: root.primaryText
                accentColor: root.accentColor
                trackOffColor: root.trackColor
                hoverColor: root.hoverColor
                onToggled: function(enabled) { Applet.syncDockAppearance = enabled }
            }

            Text {
                visible: !!Applet.syncDockAppearance
                width: parent.width
                leftPadding: 6
                rightPadding: 6
                text: Applet.systemOpacityAvailable
                      ? "Dock 透明度 " + Math.round(Applet.systemOpacity * 100)
                        + "% → 顶栏 " + Math.round(Applet.effectiveOpacity * 100)
                        + "%（低透明度自动保底，保证文字清晰）"
                      : "暂未取得系统外观服务，暂时使用顶栏自己的透明度。"
                color: root.mutedText
                font.pixelSize: 10
                wrapMode: Text.WordWrap
                bottomPadding: 2
            }

            Item {
                visible: !root.dockAppearanceActive
                width: parent.width
                height: 36

                Text {
                    anchors.left: parent.left
                    anchors.leftMargin: 6
                    anchors.verticalCenter: parent.verticalCenter
                    width: 74
                    text: "背景颜色"
                    color: root.primaryText
                    font.pixelSize: 12
                }

                Row {
                    id: swatches
                    anchors.left: parent.left
                    anchors.leftMargin: 84
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: 4

                    Repeater {
                        model: ["#111318", "#1f2937", "#334155", "#0f766e",
                                "#7c2d12", "#7f1d1d", "#f5f5f7", "#ffffff"]

                        Rectangle {
                            width: 20
                            height: 20
                            radius: 10
                            color: modelData
                            border.width: Applet.backgroundColor.toLowerCase() === String(modelData).toLowerCase() ? 2 : 1
                            border.color: Applet.backgroundColor.toLowerCase() === String(modelData).toLowerCase()
                                          ? root.accentColor
                                          : (root.darkTheme ? Qt.rgba(1, 1, 1, 0.25)
                                                            : Qt.rgba(0, 0, 0, 0.20))

                            MouseArea {
                                anchors.fill: parent
                                cursorShape: Qt.PointingHandCursor
                                onClicked: Applet.backgroundColor = modelData
                            }
                        }
                    }
                }

                Rectangle {
                    id: colorInputBg
                    anchors.right: parent.right
                    anchors.rightMargin: 4
                    anchors.verticalCenter: parent.verticalCenter
                    width: 78
                    height: 28
                    radius: 6
                    color: root.inputBackground
                    border.width: 1
                    border.color: colorInput.activeFocus ? root.accentColor : root.dividerColor
                }

                TextInput {
                    id: colorInput
                    anchors.fill: colorInputBg
                    anchors.leftMargin: 6
                    anchors.rightMargin: 6
                    horizontalAlignment: TextInput.AlignHCenter
                    verticalAlignment: TextInput.AlignVCenter
                    maximumLength: 7
                    color: root.primaryText
                    selectionColor: root.accentColor
                    selectedTextColor: "#ffffff"
                    font.pixelSize: 11
                    validator: RegularExpressionValidator {
                        regularExpression: /^#[0-9a-fA-F]{6}$/
                    }
                    onEditingFinished: {
                        if (acceptableInput)
                            Applet.backgroundColor = text.toLowerCase()
                        else
                            text = Applet.backgroundColor
                    }
                }

                Binding {
                    target: colorInput
                    property: "text"
                    value: Applet.backgroundColor
                    when: !colorInput.activeFocus
                }
            }

            SettingSlider {
                width: parent.width
                label: "高度"
                from: 20
                to: 96
                suffix: " px"
                externalValue: Applet.panelHeight
                labelColor: root.primaryText
                trackColor: root.trackColor
                accentColor: root.accentColor
                handleColor: "#ffffff"
                onValueEdited: function(value) { Applet.panelHeight = Math.round(value) }
            }

            SettingSlider {
                visible: !root.dockAppearanceActive
                width: parent.width
                label: "背景不透明度"
                from: 15
                to: 100
                suffix: "%"
                externalValue: Math.round(Applet.opacity * 100)
                labelColor: root.primaryText
                trackColor: root.trackColor
                accentColor: root.accentColor
                handleColor: "#ffffff"
                onValueEdited: function(value) { Applet.opacity = Math.max(0.15, Math.min(1.0, value / 100.0)) }
            }

            Text {
                visible: !root.dockAppearanceActive && Applet.opacity < 0.66
                width: parent.width
                leftPadding: 6
                rightPadding: 6
                text: "低透明度会自动增加玻璃底衬，保证文字清晰。"
                color: root.mutedText
                font.pixelSize: 10
                wrapMode: Text.WordWrap
                bottomPadding: 2
            }

            SettingSwitch {
                width: parent.width
                label: "液态玻璃（背景模糊与玻璃高光）"
                checked: !!Applet.glassEffect
                labelColor: root.primaryText
                accentColor: root.accentColor
                trackOffColor: root.trackColor
                hoverColor: root.hoverColor
                onToggled: function(enabled) { Applet.glassEffect = enabled }
            }

            SettingSlider {
                width: parent.width
                label: "时间字号"
                from: 9
                to: 22
                suffix: " px"
                externalValue: Applet.fontSize
                labelColor: root.primaryText
                trackColor: root.trackColor
                accentColor: root.accentColor
                handleColor: "#ffffff"
                onValueEdited: function(value) { Applet.fontSize = Math.round(value) }
            }

            Rectangle {
                width: parent.width
                height: 1
                color: root.dividerColor
            }

            Text {
                text: "时间与日期"
                color: root.primaryText
                font.pixelSize: 13
                font.bold: true
                topPadding: 4
                bottomPadding: 2
            }

            Grid {
                width: parent.width
                columns: 2
                columnSpacing: 10
                rowSpacing: 0

                SettingSwitch {
                    width: (contentColumn.width - 10) / 2
                    label: "显示日期"
                    checked: Applet.showDate
                    labelColor: root.primaryText
                    accentColor: root.accentColor
                    trackOffColor: root.trackColor
                    hoverColor: root.hoverColor
                    onToggled: function(enabled) { Applet.showDate = enabled }
                }

                SettingSwitch {
                    width: (contentColumn.width - 10) / 2
                    label: "显示星期"
                    checked: Applet.showWeekday
                    labelColor: root.primaryText
                    accentColor: root.accentColor
                    trackOffColor: root.trackColor
                    hoverColor: root.hoverColor
                    onToggled: function(enabled) { Applet.showWeekday = enabled }
                }

                SettingSwitch {
                    width: (contentColumn.width - 10) / 2
                    label: "精确到秒"
                    checked: Applet.showSeconds
                    labelColor: root.primaryText
                    accentColor: root.accentColor
                    trackOffColor: root.trackColor
                    hoverColor: root.hoverColor
                    onToggled: function(enabled) { Applet.showSeconds = enabled }
                }

                SettingSwitch {
                    width: (contentColumn.width - 10) / 2
                    label: "24 小时制"
                    checked: Applet.clock24Hour
                    labelColor: root.primaryText
                    accentColor: root.accentColor
                    trackOffColor: root.trackColor
                    hoverColor: root.hoverColor
                    onToggled: function(enabled) { Applet.clock24Hour = enabled }
                }
            }

            Rectangle {
                width: parent.width
                height: 1
                color: root.dividerColor
            }

            Text {
                text: "顶栏行为"
                color: root.primaryText
                font.pixelSize: 13
                font.bold: true
                topPadding: 4
                bottomPadding: 2
            }

            SettingSwitch {
                width: parent.width
                label: "预留屏幕工作区（阻止最大化窗口覆盖）"
                checked: Applet.reserveSpace
                labelColor: root.primaryText
                accentColor: root.accentColor
                trackOffColor: root.trackColor
                hoverColor: root.hoverColor
                onToggled: function(enabled) { Applet.reserveSpace = enabled }
            }

            SettingSwitch {
                width: parent.width
                label: "自动隐藏（离开后收起为细条）"
                checked: Applet.autoHide
                labelColor: root.primaryText
                accentColor: root.accentColor
                trackOffColor: root.trackColor
                hoverColor: root.hoverColor
                onToggled: function(enabled) { Applet.autoHide = enabled }
            }

            Text {
                visible: !Applet.configAvailable
                width: parent.width
                wrapMode: Text.WordWrap
                text: "未检测到 DConfig 配置服务，当前设置仅在本次运行期间有效。"
                color: "#ffb86b"
                font.pixelSize: 10
                bottomPadding: 4
            }
        }

        Rectangle {
            parent: flick
            visible: flick.contentHeight > flick.height
            x: flick.width - 6
            y: flick.visibleArea.yPosition * flick.height
            width: 3
            height: Math.max(24, flick.visibleArea.heightRatio * flick.height)
            radius: 1.5
            color: root.darkTheme ? Qt.rgba(1, 1, 1, 0.24) : Qt.rgba(0, 0, 0, 0.18)
        }
    }

    Rectangle {
        id: footerDivider
        anchors.bottom: footer.top
        anchors.left: parent.left
        anchors.right: parent.right
        height: 1
        color: root.dividerColor
    }

    Item {
        id: footer
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        height: 54

        TopbarTextButton {
            visible: !root.confirmReset
            anchors.left: parent.left
            anchors.leftMargin: 12
            anchors.verticalCenter: parent.verticalCenter
            width: 88
            height: 32
            text: "恢复默认"
            fontSize: 12
            foregroundColor: "#ff6b6b"
            hoverColor: root.hoverColor
            pressedColor: root.pressedColor
            onClicked: root.confirmReset = true
        }

        Row {
            visible: root.confirmReset
            anchors.left: parent.left
            anchors.leftMargin: 12
            anchors.verticalCenter: parent.verticalCenter
            spacing: 6

            Text {
                anchors.verticalCenter: parent.verticalCenter
                text: "恢复默认设置？"
                color: root.primaryText
                font.pixelSize: 11
            }

            TopbarTextButton {
                width: 50
                height: 30
                text: "取消"
                fontSize: 11
                foregroundColor: root.primaryText
                hoverColor: root.hoverColor
                pressedColor: root.pressedColor
                onClicked: root.confirmReset = false
            }

            ActionButton {
                width: 58
                height: 30
                text: "恢复"
                fontSize: 11
                primary: true
                accentColor: "#d94b4b"
                foregroundColor: root.primaryText
                onClicked: {
                    Applet.restoreDefaults()
                    root.confirmReset = false
                }
            }
        }

        ActionButton {
            anchors.right: parent.right
            anchors.rightMargin: 12
            anchors.verticalCenter: parent.verticalCenter
            width: 78
            height: 32
            text: "完成"
            primary: true
            accentColor: root.accentColor
            foregroundColor: root.primaryText
            onClicked: root.close()
        }
    }
}
