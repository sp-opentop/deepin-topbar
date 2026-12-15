import QtQuick 2.15
import org.deepin.ds 1.0

PanelPopup {
    id: root

    property string service: ""
    property string menuPath: ""
    property string menuTitle: ""
    property int currentParentId: 0
    property var menuItems: []
    property var backStack: []

    readonly property bool darkTheme: Applet.foregroundColor === "#ffffff"
    readonly property color primaryText: Applet.foregroundColor
    readonly property color mutedText: darkTheme ? "#aeb8ca" : "#5d6675"
    readonly property color accentColor: "#3b82f6"
    readonly property color dividerColor: darkTheme ? Qt.rgba(1, 1, 1, 0.10)
                                                    : Qt.rgba(0, 0, 0, 0.08)
    readonly property color hoverColor: darkTheme ? Qt.rgba(1, 1, 1, 0.11)
                                                  : Qt.rgba(0, 0, 0, 0.07)
    readonly property color pressedColor: darkTheme ? Qt.rgba(1, 1, 1, 0.18)
                                                    : Qt.rgba(0, 0, 0, 0.12)
    readonly property real listHeight: {
        let total = 0
        for (let i = 0; i < menuItems.length; ++i)
            total += menuItems[i].separator ? 9 : 30
        return total
    }

    width: 272
    height: Math.min(440, 47 + (backStack.length > 0 ? 34 : 0)
                            + Math.max(38, listHeight) + 8)
    windowTitle: "dde-shell/topbar-tray-menu"

    function prepare(targetService, targetMenuPath, title) {
        root.service = targetService
        root.menuPath = targetMenuPath
        root.menuTitle = title || "菜单"
        root.currentParentId = 0
        root.backStack = []
        root.menuItems = Applet.trayClient.fetchMenu(root.service, root.menuPath, 0)
        return root.menuItems.length > 0
    }

    function enterSubmenu(item) {
        const children = Applet.trayClient.fetchMenu(root.service, root.menuPath, item.id)
        if (!children || children.length === 0)
            return
        const stack = root.backStack.slice()
        stack.push({
            title: root.menuTitle,
            items: root.menuItems,
            parentId: root.currentParentId
        })
        root.backStack = stack
        root.menuTitle = item.label
        root.currentParentId = item.id
        root.menuItems = children
    }

    function goBack() {
        if (!root.backStack || root.backStack.length === 0)
            return
        const stack = root.backStack.slice()
        const state = stack.pop()
        root.backStack = stack
        root.menuTitle = state.title
        root.menuItems = state.items
        root.currentParentId = state.parentId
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
            anchors.leftMargin: 12
            anchors.right: closeButton.left
            anchors.rightMargin: 6
            anchors.verticalCenter: parent.verticalCenter
            text: root.menuTitle
            color: root.primaryText
            font.pixelSize: 12
            font.bold: true
            elide: Text.ElideRight
        }

        TopbarTextButton {
            id: closeButton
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

    Rectangle {
        id: backRow
        visible: root.backStack.length > 0
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: headerDivider.bottom
        height: root.backStack.length > 0 ? 34 : 0
        color: backMouse.containsMouse ? root.hoverColor : "transparent"

        Text {
            anchors.left: parent.left
            anchors.leftMargin: 11
            anchors.verticalCenter: parent.verticalCenter
            text: "‹  返回"
            color: root.accentColor
            font.pixelSize: 12
        }

        MouseArea {
            id: backMouse
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: root.goBack()
        }
    }

    ListView {
        id: menuList
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: backRow.bottom
        anchors.bottom: parent.bottom
        anchors.margins: 4
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        model: root.menuItems

        delegate: Rectangle {
            id: menuRow
            required property var modelData
            width: menuList.width
            height: modelData.separator ? 9 : 30
            radius: modelData.separator ? 0 : 5
            color: !modelData.separator && modelData.enabled && rowMouse.containsMouse
                   ? root.hoverColor : "transparent"

            Behavior on color {
                ColorAnimation { duration: 80 }
            }

            Rectangle {
                visible: menuRow.modelData.separator
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                anchors.leftMargin: 8
                anchors.rightMargin: 8
                height: 1
                color: root.dividerColor
            }

            Text {
                visible: !menuRow.modelData.separator && !!menuRow.modelData.toggleType
                anchors.left: parent.left
                anchors.leftMargin: 9
                anchors.verticalCenter: parent.verticalCenter
                width: 14
                text: menuRow.modelData.checked
                      ? "✓"
                      : (menuRow.modelData.toggleType === "radio" ? "○" : "")
                color: menuRow.modelData.enabled ? root.accentColor : root.mutedText
                font.pixelSize: 11
                font.bold: true
            }

            Text {
                visible: !menuRow.modelData.separator
                anchors.left: parent.left
                anchors.leftMargin: menuRow.modelData.toggleType ? 26 : 10
                anchors.right: submenuArrow.left
                anchors.rightMargin: 6
                anchors.verticalCenter: parent.verticalCenter
                text: menuRow.modelData.label
                color: menuRow.modelData.enabled ? root.primaryText : root.mutedText
                opacity: menuRow.modelData.enabled ? 1.0 : 0.58
                font.pixelSize: 12
                elide: Text.ElideRight
            }

            Text {
                id: submenuArrow
                visible: !menuRow.modelData.separator && menuRow.modelData.hasChildren
                anchors.right: parent.right
                anchors.rightMargin: 9
                anchors.verticalCenter: parent.verticalCenter
                text: "›"
                color: root.mutedText
                font.pixelSize: 16
            }

            MouseArea {
                id: rowMouse
                anchors.fill: parent
                enabled: !menuRow.modelData.separator && menuRow.modelData.enabled
                hoverEnabled: true
                cursorShape: Qt.PointingHandCursor
                onClicked: {
                    if (menuRow.modelData.hasChildren) {
                        root.enterSubmenu(menuRow.modelData)
                    } else {
                        Applet.trayClient.triggerMenuItem(root.service, root.menuPath,
                                                          menuRow.modelData.id)
                        root.close()
                    }
                }
            }
        }
    }

    Text {
        visible: root.menuItems.length === 0
        anchors.centerIn: parent
        text: "没有可用的菜单项"
        color: root.mutedText
        font.pixelSize: 11
    }
}
