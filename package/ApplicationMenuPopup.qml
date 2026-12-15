import QtQuick 2.15
import org.deepin.ds 1.0

PanelPopup {
    id: root

    property var activeWindow: ({})
    property var windows: []
    property var expandedGroups: ({})
    readonly property var browserTabWindows: Applet.chromiumTabProvider
                                             ? Applet.chromiumTabProvider.windows
                                             : []

    readonly property bool hasActiveWindow: activeWindow
                                             && activeWindow.id !== undefined
                                             && activeWindow.id !== 0
    readonly property string appName: hasActiveWindow
                                      ? String(activeWindow.appName || activeWindow.wmClass || "应用")
                                      : "桌面"
    readonly property string activeTitle: hasActiveWindow
                                          ? String(activeWindow.title || appName)
                                          : "当前没有活动窗口"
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
    readonly property color rowActiveColor: darkTheme ? Qt.rgba(0.23, 0.51, 0.96, 0.22)
                                                      : Qt.rgba(0.23, 0.51, 0.96, 0.12)
    readonly property var groupedWindows: root.groupWindows(root.windows,
                                                              root.browserTabWindows)
    readonly property var displayRows: root.buildDisplayRows(root.groupedWindows,
                                                               root.expandedGroups)
    readonly property real windowListHeight: {
        let height = 0
        for (let i = 0; i < displayRows.length; ++i) {
            height += Number(displayRows[i].height
                             || (displayRows[i].type === "group" ? 42 : 34))
            if (i > 0)
                height += 1
        }
        return Math.min(340, Math.max(42, height))
    }

    width: 344
    height: 254 + windowListHeight
    windowTitle: "dde-shell/topbar-application-menu"

    onPopupVisibleChanged: {
        if (popupVisible) {
            if (Applet.chromiumTabProvider)
                Applet.chromiumTabProvider.refresh()
        } else {
            expandedGroups = ({})
            Qt.callLater(function() {
                windowList.contentY = 0
            })
        }
    }

    function groupKeyForWindow(item) {
        if (!item)
            return "unknown"
        const name = String(item.appName || item.wmClass || "未知应用").trim()
        return name.length > 0 ? name.toLowerCase() : "unknown"
    }

    function groupWindows(windowItems, browserWindows) {
        const items = windowItems || []
        const browserItems = browserWindows || []
        const browserByX11 = Object.create(null)
        for (let i = 0; i < browserItems.length; ++i) {
            const browserWindow = browserItems[i]
            if (!browserWindow || !browserWindow.x11WindowId)
                continue
            browserByX11[String(browserWindow.x11WindowId)] = browserWindow
        }

        const groups = []
        const byKey = Object.create(null)
        for (let i = 0; i < items.length; ++i) {
            const item = items[i]
            if (!item)
                continue
            const key = groupKeyForWindow(item)
            let group = byKey[key]
            if (!group) {
                group = {
                    key: key,
                    appName: String(item.appName || item.wmClass || "未知应用"),
                    icon: String(item.icon || ""),
                    windows: [],
                    count: 0,
                    browserTabCount: 0,
                    active: false
                }
                byKey[key] = group
                groups.push(group)
            }

            const browserWindow = browserByX11[String(item.id)] || null
            let windowItem = item
            if (browserWindow) {
                windowItem = {}
                for (const property in item) {
                    if (Object.prototype.hasOwnProperty.call(item, property))
                        windowItem[property] = item[property]
                }
                windowItem.browserWindow = browserWindow
                const tabCount = Number(browserWindow.tabCount
                                        || (browserWindow.tabs ? browserWindow.tabs.length : 0))
                group.browserTabCount += tabCount
            }
            group.windows.push(windowItem)
            group.count += 1
            if (item.active)
                group.active = true
            if (!group.icon && item.icon)
                group.icon = String(item.icon)
        }
        return groups
    }

    function isGroupExpanded(group) {
        if (!group)
            return false
        const state = root.expandedGroups[group.key]
        return state === undefined ? !!group.active : !!state
    }

    function toggleGroup(group) {
        if (!group)
            return
        // Replacing the displayRows array resets ListView.contentY. Keep the
        // viewport fixed so expanding or collapsing a group does not jump the
        // list back toward the top.
        const contentY = windowList.contentY
        const next = {}
        for (const key in root.expandedGroups) {
            if (Object.prototype.hasOwnProperty.call(root.expandedGroups, key))
                next[key] = root.expandedGroups[key]
        }
        next[group.key] = !root.isGroupExpanded(group)
        root.expandedGroups = next
        Qt.callLater(function() {
            windowList.contentY = contentY
        })
    }

    function buildDisplayRows(groups, expandedState) {
        const rows = []
        const source = groups || []
        const state = expandedState || ({})
        for (let i = 0; i < source.length; ++i) {
            const group = source[i]
            const explicitState = state[group.key]
            const expanded = explicitState === undefined ? !!group.active : !!explicitState
            rows.push({
                type: "group",
                key: group.key,
                appName: group.appName,
                icon: group.icon,
                count: group.count,
                browserTabCount: group.browserTabCount,
                active: group.active,
                expanded: expanded,
                height: 42
            })
            if (!expanded)
                continue
            for (let j = 0; j < group.windows.length; ++j) {
                const item = group.windows[j]
                const browserWindow = item.browserWindow || null
                const tabCount = browserWindow ? Number(browserWindow.tabCount || 0) : 0
                const statusParts = []
                if (item.active)
                    statusParts.push("当前窗口")
                if (tabCount > 0)
                    statusParts.push(tabCount + " 个标签页")
                if (item.minimized)
                    statusParts.push("已最小化")
                if (item.demandsAttention)
                    statusParts.push("需要处理")
                rows.push({
                    type: "window",
                    key: group.key,
                    id: item.id,
                    title: item.title && item.title.length > 0 ? item.title : group.appName,
                    appName: group.appName,
                    status: statusParts.join(" · "),
                    active: !!item.active,
                    minimized: !!item.minimized,
                    demandsAttention: !!item.demandsAttention,
                    tabCount: tabCount,
                    height: 34
                })
                if (!browserWindow || !browserWindow.tabs)
                    continue
                const tabs = browserWindow.tabs
                for (let k = 0; k < tabs.length; ++k) {
                    const tab = tabs[k]
                    if (!tab)
                        continue
                    rows.push({
                        type: "tab",
                        key: group.key + ":" + String(item.id),
                        windowId: item.id,
                        windowActive: !!item.active,
                        tabId: tab.id,
                        title: tab.title && String(tab.title).length > 0
                               ? String(tab.title) : "新标签页",
                        appName: group.appName,
                        icon: "",
                        count: 0,
                        browserTabCount: 0,
                        expanded: false,
                        selected: !!tab.selected,
                        pinned: !!tab.pinned,
                        active: !!item.active && !!tab.selected,
                        height: 32
                    })
                }
            }
        }
        return rows
    }

    function activateCurrent() {
        if (!root.hasActiveWindow)
            return
        Applet.windowTracker.activateActiveWindow()
        root.close()
    }

    function minimizeCurrent() {
        if (!root.hasActiveWindow)
            return
        Applet.windowTracker.minimizeActiveWindow()
        root.close()
    }

    function maximizeCurrent() {
        if (!root.hasActiveWindow)
            return
        Applet.windowTracker.toggleMaximizeActiveWindow()
        root.close()
    }

    function closeCurrent() {
        if (!root.hasActiveWindow)
            return
        Applet.windowTracker.closeActiveWindow()
        root.close()
    }

    PopupSurface {
        anchors.fill: parent
    }

    Column {
        anchors.fill: parent
        anchors.margins: 8
        spacing: 3

        Item {
            width: parent.width
            height: 46

            Rectangle {
                id: iconBox
                anchors.left: parent.left
                anchors.leftMargin: 4
                anchors.verticalCenter: parent.verticalCenter
                width: 28
                height: 28
                radius: 7
                color: root.darkTheme ? Qt.rgba(1, 1, 1, 0.08) : Qt.rgba(0, 0, 0, 0.05)

                Image {
                    id: appIcon
                    anchors.centerIn: parent
                    width: 19
                    height: 19
                    source: root.hasActiveWindow && root.activeWindow.icon ? root.activeWindow.icon : ""
                    visible: root.hasActiveWindow && !!root.activeWindow.icon
                             && root.activeWindow.icon.length > 0
                             && status === Image.Ready
                    fillMode: Image.PreserveAspectFit
                    smooth: true
                }

                Text {
                    anchors.centerIn: parent
                    visible: !appIcon.visible
                    text: root.appName.length > 0 ? root.appName.charAt(0).toUpperCase() : "桌"
                    color: root.primaryText
                    font.pixelSize: 13
                    font.bold: true
                }
            }

            Column {
                anchors.left: iconBox.right
                anchors.leftMargin: 9
                anchors.right: parent.right
                anchors.rightMargin: 4
                anchors.verticalCenter: parent.verticalCenter
                spacing: 2

                Text {
                    width: parent.width
                    text: root.appName
                    color: root.primaryText
                    font.pixelSize: 13
                    font.bold: true
                    elide: Text.ElideRight
                }

                Text {
                    width: parent.width
                    text: root.activeTitle
                    color: root.mutedText
                    font.pixelSize: 10
                    elide: Text.ElideRight
                }
            }
        }

        Rectangle {
            width: parent.width
            height: 1
            color: root.dividerColor
        }

        ActionButton {
            width: parent.width
            height: 31
            text: root.hasActiveWindow && root.activeWindow.minimized ? "显示窗口" : "聚焦窗口"
            opacity: root.hasActiveWindow ? 1.0 : 0.42
            fontSize: 12
            foregroundColor: root.primaryText
            accentColor: root.accentColor
            hoverColor: root.hoverColor
            pressedColor: root.pressedColor
            onClicked: root.activateCurrent()
        }

        ActionButton {
            width: parent.width
            height: 31
            text: "最小化"
            opacity: root.hasActiveWindow ? 1.0 : 0.42
            fontSize: 12
            foregroundColor: root.primaryText
            accentColor: root.accentColor
            hoverColor: root.hoverColor
            pressedColor: root.pressedColor
            onClicked: root.minimizeCurrent()
        }

        ActionButton {
            width: parent.width
            height: 31
            text: root.hasActiveWindow && root.activeWindow.maximized ? "还原窗口" : "最大化"
            opacity: root.hasActiveWindow ? 1.0 : 0.42
            fontSize: 12
            foregroundColor: root.primaryText
            accentColor: root.accentColor
            hoverColor: root.hoverColor
            pressedColor: root.pressedColor
            onClicked: root.maximizeCurrent()
        }

        ActionButton {
            width: parent.width
            height: 31
            text: "关闭窗口"
            danger: true
            opacity: root.hasActiveWindow ? 1.0 : 0.42
            fontSize: 12
            foregroundColor: root.primaryText
            accentColor: root.accentColor
            hoverColor: root.hoverColor
            pressedColor: root.pressedColor
            onClicked: root.closeCurrent()
        }

        Rectangle {
            width: parent.width
            height: 1
            color: root.dividerColor
        }

        Item {
            width: parent.width
            height: 24

            Text {
                anchors.left: parent.left
                anchors.leftMargin: 6
                anchors.verticalCenter: parent.verticalCenter
                text: "打开的应用"
                color: root.mutedText
                font.pixelSize: 10
                font.bold: true
            }

            Text {
                anchors.right: parent.right
                anchors.rightMargin: 6
                anchors.verticalCenter: parent.verticalCenter
                text: root.groupedWindows.length + " 个应用 · " + root.windows.length + " 个窗口"
                color: root.mutedText
                font.pixelSize: 10
            }
        }

        Item {
            id: windowSection
            width: parent.width
            height: root.windowListHeight

            ListView {
                id: windowList
                anchors.fill: parent
                clip: true
                boundsBehavior: Flickable.StopAtBounds
                model: root.displayRows
                spacing: 1

                delegate: Item {
                    id: listRow
                    required property var modelData
                    width: windowList.width
                    height: Number(modelData.height
                                   || (modelData.type === "group" ? 42 : 34))

                    Rectangle {
                        id: groupRow
                        visible: listRow.modelData.type === "group"
                        anchors.fill: parent
                        radius: 6
                        color: listRow.modelData.active
                               ? root.rowActiveColor
                               : (groupMouse.containsMouse ? root.hoverColor : "transparent")

                        Behavior on color {
                            ColorAnimation { duration: 80 }
                        }

                        Text {
                            anchors.left: parent.left
                            anchors.leftMargin: 7
                            anchors.verticalCenter: parent.verticalCenter
                            width: 14
                            horizontalAlignment: Text.AlignHCenter
                            text: listRow.modelData.expanded ? "▾" : "▸"
                            color: root.mutedText
                            font.pixelSize: 11
                            font.bold: true
                        }

                        Image {
                            id: groupIcon
                            anchors.left: parent.left
                            anchors.leftMargin: 27
                            anchors.verticalCenter: parent.verticalCenter
                            width: 19
                            height: 19
                            source: listRow.modelData.icon ? listRow.modelData.icon : ""
                            visible: !!listRow.modelData.icon
                                     && listRow.modelData.icon.length > 0
                                     && status === Image.Ready
                            fillMode: Image.PreserveAspectFit
                            smooth: true
                        }

                        Rectangle {
                            visible: !groupIcon.visible
                            anchors.left: parent.left
                            anchors.leftMargin: 27
                            anchors.verticalCenter: parent.verticalCenter
                            width: 19
                            height: 19
                            radius: 5
                            color: root.darkTheme ? Qt.rgba(1, 1, 1, 0.09)
                                                  : Qt.rgba(0, 0, 0, 0.06)

                            Text {
                                anchors.centerIn: parent
                                text: String(listRow.modelData.appName || "应").charAt(0).toUpperCase()
                                color: root.primaryText
                                font.pixelSize: 10
                                font.bold: true
                            }
                        }

                        Column {
                            anchors.left: groupIcon.right
                            anchors.leftMargin: 8
                            anchors.right: parent.right
                            anchors.rightMargin: 10
                            anchors.verticalCenter: parent.verticalCenter
                            spacing: 1

                            Text {
                                width: parent.width
                                text: listRow.modelData.appName
                                color: root.primaryText
                                font.pixelSize: 11
                                font.bold: true
                                elide: Text.ElideRight
                            }

                            Text {
                                width: parent.width
                                text: listRow.modelData.count + " 个窗口"
                                      + (listRow.modelData.browserTabCount > 0
                                         ? " · " + listRow.modelData.browserTabCount + " 个标签页"
                                         : "")
                                      + (listRow.modelData.active ? " · 当前应用" : "")
                                color: root.mutedText
                                font.pixelSize: 9
                                elide: Text.ElideRight
                            }
                        }

                        MouseArea {
                            id: groupMouse
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: root.toggleGroup(listRow.modelData)
                        }
                    }

                    Rectangle {
                        id: windowRow
                        visible: listRow.modelData.type === "window"
                        anchors.fill: parent
                        radius: 6
                        color: listRow.modelData.active
                               ? root.rowActiveColor
                               : (rowMouse.containsMouse ? root.hoverColor : "transparent")

                        Behavior on color {
                            ColorAnimation { duration: 80 }
                        }

                        Rectangle {
                            anchors.left: parent.left
                            anchors.leftMargin: 22
                            anchors.verticalCenter: parent.verticalCenter
                            width: 1
                            height: Math.max(14, parent.height - 10)
                            color: root.dividerColor
                        }

                        Column {
                            anchors.left: parent.left
                            anchors.leftMargin: 32
                            anchors.right: closeButton.left
                            anchors.rightMargin: 6
                            anchors.verticalCenter: parent.verticalCenter
                            spacing: 1

                            Text {
                                width: parent.width
                                text: String(listRow.modelData.title || listRow.modelData.appName || "")
                                color: root.primaryText
                                font.pixelSize: 11
                                elide: Text.ElideRight
                            }

                            Text {
                                visible: String(listRow.modelData.status || "").length > 0
                                width: parent.width
                                text: listRow.modelData.status || ""
                                color: listRow.modelData.demandsAttention ? "#ffb454" : root.mutedText
                                font.pixelSize: 9
                                elide: Text.ElideRight
                            }
                        }

                        TopbarTextButton {
                            id: closeButton
                            anchors.right: parent.right
                            anchors.rightMargin: 3
                            anchors.verticalCenter: parent.verticalCenter
                            width: 24
                            height: 24
                            text: "×"
                            fontSize: 14
                            foregroundColor: root.mutedText
                            hoverColor: root.hoverColor
                            pressedColor: root.pressedColor
                            onClicked: {
                                Applet.windowTracker.closeWindow(listRow.modelData.id)
                                if (listRow.modelData.active)
                                    root.close()
                            }
                        }

                        MouseArea {
                            id: rowMouse
                            anchors.fill: parent
                            anchors.rightMargin: closeButton.width + 2
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: {
                                Applet.windowTracker.activateWindow(listRow.modelData.id)
                                root.close()
                            }
                        }
                    }

                    Rectangle {
                        id: tabRow
                        visible: listRow.modelData.type === "tab"
                        anchors.fill: parent
                        radius: 6
                        color: listRow.modelData.active
                               ? root.rowActiveColor
                               : (tabMouse.containsMouse ? root.hoverColor : "transparent")

                        Behavior on color {
                            ColorAnimation { duration: 80 }
                        }

                        Rectangle {
                            anchors.left: parent.left
                            anchors.leftMargin: 44
                            anchors.verticalCenter: parent.verticalCenter
                            width: listRow.modelData.selected ? 6 : 4
                            height: width
                            radius: width / 2
                            color: listRow.modelData.selected
                                   ? root.accentColor
                                   : (root.darkTheme ? Qt.rgba(1, 1, 1, 0.28)
                                                     : Qt.rgba(0, 0, 0, 0.22))
                        }

                        Text {
                            anchors.left: parent.left
                            anchors.leftMargin: 57
                            anchors.right: parent.right
                            anchors.rightMargin: 10
                            anchors.verticalCenter: parent.verticalCenter
                            text: String(listRow.modelData.title || "新标签页")
                            color: root.primaryText
                            font.pixelSize: 11
                            font.bold: !!listRow.modelData.selected
                            elide: Text.ElideRight
                        }

                        MouseArea {
                            id: tabMouse
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: {
                                if (listRow.modelData.windowId) {
                                    if (Applet.chromiumTabProvider) {
                                        Applet.chromiumTabProvider.activateTab(
                                            listRow.modelData.windowId,
                                            listRow.modelData.tabId)
                                    } else {
                                        Applet.windowTracker.activateWindow(
                                            listRow.modelData.windowId)
                                    }
                                    root.close()
                                }
                            }
                        }
                    }
                }
            }

            Text {
                visible: root.displayRows.length === 0
                anchors.centerIn: parent
                text: "没有打开的窗口"
                color: root.mutedText
                font.pixelSize: 10
            }
        }
    }
}
