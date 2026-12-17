import QtQuick 2.15
import org.deepin.ds 1.0

PanelPopup {
    id: root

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
    readonly property color trackColor: darkTheme ? Qt.rgba(1, 1, 1, 0.22)
                                                  : Qt.rgba(0, 0, 0, 0.16)
    readonly property color notesBackground: darkTheme ? Qt.rgba(1, 1, 1, 0.06)
                                                       : Qt.rgba(0, 0, 0, 0.04)

    readonly property var checker: Applet.updateChecker
    readonly property bool checking: !!(checker && checker.checking)
    readonly property bool updateAvailable: !!(checker && checker.updateAvailable)
    readonly property string latestVersion: updateAvailable && checker
                                           ? String(checker.latestVersion || "") : ""
    readonly property string notesText: {
        if (checker && String(checker.releaseNotes || "").trim().length > 0)
            return String(checker.releaseNotes).trim()
        return "暂无更新说明，点击「检查更新」获取最新信息。"
    }
    readonly property string statusText: {
        if (checking)
            return "正在检查更新…"
        if (!checker)
            return "更新服务不可用"
        if (updateAvailable)
            return "发现新版本 v" + latestVersion
        if (checker.lastCheckFailed)
            return "检查更新失败，请稍后重试"
        if (checker.hasChecked)
            return "已是最新版本"
        return "尚未检查更新"
    }

    function markUpdateSeenIfVisible() {
        if (popupVisible && checker && checker.updateAvailable
                && checker.hasUnseenUpdate)
            checker.markUpdateSeen()
    }

    onPopupVisibleChanged: {
        if (popupVisible)
            Qt.callLater(markUpdateSeenIfVisible)
    }

    width: 380
    height: contentColumn.implicitHeight + 32
    windowTitle: "dde-shell/topbar-about"

    PopupSurface {
        anchors.fill: parent

        Connections {
            target: root.checker
            function onStateChanged() {
                Qt.callLater(root.markUpdateSeenIfVisible)
            }
        }
    }

    Column {
        id: contentColumn
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.top: parent.top
        anchors.topMargin: 16
        width: parent.width - 32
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
            color: root.dividerColor
        }

        Text {
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            text: root.statusText
            color: root.updateAvailable ? root.accentColor : root.mutedText
            font.pixelSize: 12
            font.bold: root.updateAvailable
            textFormat: Text.PlainText
        }

        Text {
            text: "更新说明"
            color: root.primaryText
            font.pixelSize: 12
            font.bold: true
            topPadding: 2
        }

        Rectangle {
            width: parent.width
            height: Math.min(142, Math.max(52, notesContent.implicitHeight + 20))
            radius: 8
            color: root.notesBackground

            Flickable {
                id: notesFlick
                anchors.fill: parent
                anchors.margins: 10
                contentWidth: width
                contentHeight: notesContent.implicitHeight
                clip: true
                boundsBehavior: Flickable.StopAtBounds
                interactive: contentHeight > height

                Text {
                    id: notesContent
                    width: notesFlick.width - 8
                    text: root.notesText
                    color: root.mutedText
                    font.pixelSize: 11
                    lineHeight: 1.18
                    wrapMode: Text.Wrap
                    textFormat: Text.PlainText
                }
            }

            Rectangle {
                visible: notesFlick.contentHeight > notesFlick.height
                x: parent.width - 6
                y: 4 + notesFlick.visibleArea.yPosition * Math.max(1, notesFlick.height - 8)
                width: 3
                height: Math.max(20, notesFlick.visibleArea.heightRatio
                                     * Math.max(1, notesFlick.height - 8))
                radius: 1.5
                color: root.darkTheme ? Qt.rgba(1, 1, 1, 0.24) : Qt.rgba(0, 0, 0, 0.18)
            }
        }

        SettingSwitch {
            width: parent.width
            label: "自动检查更新"
            checked: Applet.autoCheckUpdates
            labelColor: root.primaryText
            accentColor: root.accentColor
            trackOffColor: root.trackColor
            hoverColor: root.hoverColor
            onToggled: function(enabled) { Applet.autoCheckUpdates = enabled }
        }

        Row {
            anchors.horizontalCenter: parent.horizontalCenter
            spacing: 8

            ActionButton {
                visible: root.updateAvailable
                width: 96
                height: 30
                text: "下载更新"
                fontSize: 11
                primary: true
                accentColor: root.accentColor
                foregroundColor: root.primaryText
                hoverColor: root.hoverColor
                pressedColor: root.pressedColor
                onClicked: {
                    if (root.checker)
                        root.checker.openDownloadPage()
                }
            }

            ActionButton {
                width: root.updateAvailable ? 88 : 96
                height: 30
                text: root.checking ? "检查中…" : "检查更新"
                fontSize: 11
                primary: !root.updateAvailable
                accentColor: root.accentColor
                foregroundColor: root.updateAvailable ? root.accentColor : root.primaryText
                hoverColor: root.hoverColor
                pressedColor: root.pressedColor
                enabled: !root.checking
                opacity: enabled ? 1 : 0.62
                onClicked: {
                    if (root.checker && !root.checking)
                        root.checker.checkForUpdates()
                }
            }

            TopbarTextButton {
                width: 64
                height: 30
                text: "关闭"
                fontSize: 11
                foregroundColor: root.primaryText
                hoverColor: root.hoverColor
                pressedColor: root.pressedColor
                onClicked: root.close()
            }
        }
    }
}
