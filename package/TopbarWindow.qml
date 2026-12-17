import QtQuick 2.15
import QtQuick.Window 2.15

import org.deepin.ds 1.0
import org.deepin.dtk 1.0 as D

Window {
    id: root

    property var targetScreen: null
    property var popupCoordinator: null
    readonly property string screenName: targetScreen ? String(targetScreen.name) : ""
    readonly property int horizontalOverscan: targetScreen
            ? Applet.horizontalOverscan(String(targetScreen.name),
                                        targetScreen.width,
                                        targetScreen.devicePixelRatio)
            : 0
    readonly property real devicePixelRatio: targetScreen
            ? Math.max(1, targetScreen.devicePixelRatio)
            : Math.max(1, Screen.devicePixelRatio)
    readonly property real pixelUnit: 1 / devicePixelRatio

    function snap(value) {
        return Math.round(value * devicePixelRatio) / devicePixelRatio
    }

    readonly property var activeWindow: Applet.windowTracker.activeWindow
    readonly property var windowList: Applet.windowTracker.windows
    readonly property var trayItems: Applet.trayClient.trayItems
    readonly property var inputMethod: Applet.trayClient.inputMethod
    readonly property var orderedTrayItems: root.mergeTrayOrder(root.trayItems, Applet.trayOrder)
    readonly property int residentTrayCount: Math.max(
                                                 0, Math.min(Applet.trayResidentCount,
                                                             root.orderedTrayItems.length))
    readonly property var residentTrayItems: root.orderedTrayItems.slice(0, root.residentTrayCount)
    readonly property var collapsibleTrayItems: root.orderedTrayItems.slice(root.residentTrayCount)
    readonly property bool hasCollapsibleTrayItems: collapsibleTrayItems.length > 0
    readonly property bool trayArrowVisible: orderedTrayItems.length > 1
    readonly property bool hasActiveWindow: activeWindow
                                             && activeWindow.id !== undefined
                                             && activeWindow.id !== 0
    readonly property bool hasInputMethod: inputMethod
                                          && inputMethod.key !== undefined
    readonly property string activeAppName: hasActiveWindow
                                            ? String(activeWindow.appName
                                                     || activeWindow.wmClass || "应用")
                                            : "桌面"
    readonly property string activeWindowTitle: hasActiveWindow
                                                ? String(activeWindow.title || activeAppName)
                                                : "当前没有活动窗口"

    objectName: "dde-shell-topbar"
    title: "org.deepin.ds.topbar"
    visible: true
    color: "transparent"
    screen: targetScreen

    readonly property font systemFont: D.DTK.fontManager.t6
    readonly property string systemFontFamily: systemFont.family
    readonly property bool lightForeground: Applet.foregroundColor === "#ffffff"
    readonly property color foreground: Applet.foregroundColor
    // At low opacity, draw a crisp 1-device-pixel shadow copy behind light
    // glyphs instead of rasterizing the whole content layer through a blur
    // effect, which softened text and icons in dark mode.
    readonly property real glyphShadowOpacity: {
        if (!lightForeground)
            return 0
        const alpha = Math.max(0.0, Math.min(1.0, Applet.effectiveOpacity))
        if (alpha >= 0.66)
            return 0
        return Math.min(0.58, (0.66 - alpha) / 0.46 * 0.55)
    }
    readonly property real glyphShadowOffset: pixelUnit
    readonly property color hoverColor: lightForeground
                                       ? Qt.rgba(1, 1, 1, 0.14)
                                       : Qt.rgba(0, 0, 0, 0.09)
    readonly property color pressedColor: lightForeground
                                         ? Qt.rgba(1, 1, 1, 0.22)
                                         : Qt.rgba(0, 0, 0, 0.16)

    // Scale controls and icons proportionally when the configured panel
    // height changes, using the original compact 26 px bar as the reference.
    readonly property real controlHeight: Math.max(18, Math.min(84,
                                                                Applet.panelHeight * 24 / 26))
    readonly property real controlRadius: Math.max(4, Math.min(14,
                                                                controlHeight * 5 / 24))
    readonly property real trayIconSize: snap(Math.max(11, Math.min(55,
                                                                  controlHeight * 16 / 24 - 1)))
    readonly property real systemIconSize: snap(Math.max(12, Math.min(62,
                                                                   controlHeight * 18 / 24 - 1)))
    readonly property real systemControlWidth: Math.max(20, Math.min(90,
                                                                     controlHeight * 26 / 24))
    readonly property real dividerHeight: Math.max(10, Math.min(24,
                                                                 controlHeight * 12 / 24))
    readonly property real textScale: controlHeight / 24
    readonly property real clockFontSize: Math.max(10, Math.min(42,
                                                                 Math.round(Applet.fontSize * textScale)))
    readonly property int clockFontWeight: Font.Normal

    property bool revealOverride: false
    property var lastPopup: null
    property double lastPopupClosedAt: 0
    property var windowMenuAnchor: null
    property var statusAnchor: null
    property string statusMode: "network"
    property string lastStatusMode: ""
    property var trayMenuAnchor: null
    property string lastTrayKey: ""
    property bool trayDragActive: false
    property string trayDragKey: ""
    property real trayDragIndicatorX: 0
    property bool trayDragCollapsible: false

    readonly property bool anyPopupOpen: calendarPopup.popupVisible
                                         || windowMenuPopup.popupVisible
                                         || statusPopup.popupVisible
                                         || trayMenuPopup.popupVisible
                                         || menuPopup.popupVisible
                                         || powerPopup.popupVisible
                                         || settingsPopup.popupVisible
                                         || aboutPopup.popupVisible
    readonly property bool revealed: !Applet.autoHide || revealOverride || anyPopupOpen

    // Every connected QScreen gets its own layer-shell surface. Binding the
    // window screen explicitly makes the compositor place this panel on that
    // output while anchors, layer and exclusive zone are applied per output.
    DLayerShellWindow.anchors: DLayerShellWindow.AnchorTop
                               | DLayerShellWindow.AnchorLeft
                               | DLayerShellWindow.AnchorRight
    DLayerShellWindow.layer: DLayerShellWindow.LayerTop
    DLayerShellWindow.exclusionZone: Applet.reserveSpace && (!Applet.autoHide || root.revealed)
                                     ? root.height : 0
    DLayerShellWindow.keyboardInteractivity: DLayerShellWindow.KeyboardInteractivityNone
    DLayerShellWindow.scope: "dde-shell-topbar"
    // Fractional scaling can round QScreen's logical width below the physical
    // output width. Extend only the right edge by the computed overscan so
    // every display stays flush without hard-coding a resolution or DPR.
    DLayerShellWindow.rightMargin: -root.horizontalOverscan
    // ScreenConfiguration defaults to ScreenFromQWindow; bind each QWindow to its output.

    height: Applet.autoHide && !revealed ? 4 : Applet.panelHeight

    function mergeTrayOrder(items, order) {
        const source = items || []
        const savedOrder = order || []
        if (savedOrder.length === 0)
            return source

        const byKey = Object.create(null)
        for (let i = 0; i < source.length; ++i)
            byKey[String(source[i].key)] = source[i]

        const result = []
        const used = Object.create(null)
        for (let i = 0; i < savedOrder.length; ++i) {
            const key = String(savedOrder[i])
            if (byKey[key] && !used[key]) {
                result.push(byKey[key])
                used[key] = true
            }
        }
        for (let i = 0; i < source.length; ++i) {
            const key = String(source[i].key)
            if (!used[key]) {
                result.push(source[i])
                used[key] = true
            }
        }
        return result
    }

    function popupXFor(anchor, popup, alignRight) {
        if (!anchor || !popup)
            return 0

        const mapped = anchor.mapToItem(panelRoot, 0, 0)
        const anchorLeft = mapped.x
        const anchorWidth = anchor.width
        const popupWidth = popup.width
        if (anchorWidth <= 0 || popupWidth <= 0)
            return 0

        const desired = alignRight
                      ? anchorLeft + anchorWidth - popupWidth
                      : anchorLeft + (anchorWidth - popupWidth) / 2
        const maxX = Math.max(6, root.width - popupWidth - 6)
        return Math.round(Math.max(6, Math.min(maxX, desired)))
    }

    function popupYFor(popup) {
        if (!popup)
            return 0
        return Math.round(root.height + 6)
    }

    function notePopupClosed(popup) {
        root.lastPopup = popup
        root.lastPopupClosedAt = Date.now()
    }

    function togglePopup(popup) {
        if (!popup)
            return

        const now = Date.now()
        if (popup.popupVisible) {
            popup.close()
            return
        }

        // On X11 a click on the panel button first makes the popup inactive and
        // closes it. Treat that click as "toggle off" instead of reopening.
        if (root.lastPopup === popup && now - root.lastPopupClosedAt < 350) {
            root.lastPopup = null
            root.lastPopupClosedAt = 0
            return
        }

        root.lastPopup = popup
        if (root.popupCoordinator)
            root.popupCoordinator.popupRequested(root)
        popup.open()
    }

    function openWindowMenu(anchor) {
        root.windowMenuAnchor = anchor
        root.togglePopup(windowMenuPopup)
    }

    function toggleStatusPopup(mode, anchor) {
        const now = Date.now()
        if (statusPopup.popupVisible) {
            if (root.statusMode === mode) {
                statusPopup.close()
                return
            }
            statusPopup.close()
        }

        if (root.lastPopup === statusPopup
            && root.lastStatusMode === mode
            && now - root.lastPopupClosedAt < 350) {
            root.lastPopup = null
            root.lastPopupClosedAt = 0
            return
        }

        root.statusMode = mode
        root.lastStatusMode = mode
        root.statusAnchor = anchor
        root.lastPopup = statusPopup
        if (root.popupCoordinator)
            root.popupCoordinator.popupRequested(root)
        statusPopup.open()
    }

    function globalPoint(anchor) {
        const point = anchor.mapToGlobal(anchor.width / 2, anchor.height / 2)
        return { x: Math.round(point.x), y: Math.round(point.y) }
    }

    function activateTrayItem(item, anchor) {
        if (!item || !item.service || !item.path)
            return
        const point = root.globalPoint(anchor)
        Applet.trayClient.activateItem(item.service, item.path, point.x, point.y)
    }

    function contextTrayItem(item, anchor) {
        if (!item || !item.service || !item.path)
            return
        const point = root.globalPoint(anchor)
        Applet.trayClient.contextMenu(item.service, item.path, point.x, point.y)
    }

    function handleTrayLeft(item, anchor) {
        if (item.itemIsMenu && item.hasMenu)
            root.openTrayMenu(item, anchor)
        else
            root.activateTrayItem(item, anchor)
    }

    function handleTrayRight(item, anchor) {
        if (item.hasMenu)
            root.openTrayMenu(item, anchor)
        else
            root.contextTrayItem(item, anchor)
    }

    function handleTrayMiddle(item, anchor) {
        const point = root.globalPoint(anchor)
        Applet.trayClient.secondaryActivate(item.service, item.path, point.x, point.y)
    }

    function handleTrayWheel(item, delta) {
        Applet.trayClient.scrollItem(item.service, item.path, delta, "Vertical")
    }

    function updateTrayDragIndicator(key, globalX) {
        if (!root.trayDragActive || key !== root.trayDragKey)
            return
        const localX = panelRoot.mapFromGlobal(globalX, 0).x
        root.trayDragIndicatorX = Math.max(0, Math.min(contentLayer.width, localX))
        const arrowCenter = trayToggleButton.mapToItem(panelRoot,
                                                       trayToggleButton.width / 2, 0).x
        root.trayDragCollapsible = root.trayArrowVisible && localX >= arrowCenter
    }

    function beginTrayDrag(key, globalX) {
        if (!key)
            return
        root.trayDragKey = key
        root.trayDragActive = true
        root.updateTrayDragIndicator(key, globalX)
    }

    function moveTrayDrag(key, globalX) {
        root.updateTrayDragIndicator(key, globalX)
    }

    function endTrayDrag(key, globalX, cancelled) {
        if (!root.trayDragActive || key !== root.trayDragKey) {
            root.resetTrayDrag()
            return
        }
        root.updateTrayDragIndicator(key, globalX)
        if (!cancelled)
            root.applyTrayDrop(key, globalX)
        root.resetTrayDrag()
    }

    function resetTrayDrag() {
        root.trayDragActive = false
        root.trayDragKey = ""
        root.trayDragCollapsible = false
    }

    function commitTrayLayout(keys, residentCount) {
        const order = keys.slice()
        const count = residentCount
        Qt.callLater(function() {
            Applet.setTrayLayout(order, count)
        })
    }

    function applyTrayDrop(draggedKey, globalX) {
        const items = root.orderedTrayItems
        if (!items || items.length < 2)
            return

        let draggedIndex = -1
        for (let i = 0; i < items.length; ++i) {
            if (items[i].key === draggedKey) {
                draggedIndex = i
                break
            }
        }
        if (draggedIndex < 0)
            return

        const oldResidentCount = root.residentTrayCount
        const wasResident = draggedIndex < oldResidentCount
        const existingResidentCount = oldResidentCount - (wasResident ? 1 : 0)

        const keys = []
        for (let i = 0; i < items.length; ++i) {
            if (items[i].key !== draggedKey)
                keys.push(items[i].key)
        }

        const dropX = panelRoot.mapFromGlobal(globalX, 0).x
        const arrowCenter = trayToggleButton.mapToItem(panelRoot,
                                                       trayToggleButton.width / 2, 0).x
        const targetCollapsible = root.trayArrowVisible && dropX >= arrowCenter

        let insertionIndex = -1
        if (!targetCollapsible) {
            for (let i = 0; i < residentRepeater.count; ++i) {
                const button = residentRepeater.itemAt(i)
                if (!button || button.trayKey === draggedKey)
                    continue
                const center = button.mapToItem(panelRoot, button.width / 2, 0).x
                if (dropX < center) {
                    insertionIndex = keys.indexOf(button.trayKey)
                    break
                }
            }
            if (insertionIndex < 0)
                insertionIndex = existingResidentCount
            keys.splice(insertionIndex, 0, draggedKey)
            root.commitTrayLayout(keys, existingResidentCount + 1)
            return
        }

        for (let i = 0; i < collapsibleRepeater.count; ++i) {
            const button = collapsibleRepeater.itemAt(i)
            if (!button || button.trayKey === draggedKey)
                continue
            const center = button.mapToItem(panelRoot, button.width / 2, 0).x
            if (dropX < center) {
                insertionIndex = keys.indexOf(button.trayKey)
                break
            }
        }
        if (insertionIndex >= 0 && insertionIndex < existingResidentCount)
            insertionIndex = existingResidentCount
        if (insertionIndex < 0)
            insertionIndex = keys.length
        keys.splice(insertionIndex, 0, draggedKey)
        root.commitTrayLayout(keys, existingResidentCount)
    }

    function openTrayMenu(item, anchor) {
        if (!item || !item.service || !item.hasMenu)
            return
        const key = item.service + item.menu
        if (trayMenuPopup.popupVisible) {
            if (root.lastTrayKey === key) {
                trayMenuPopup.close()
                return
            }
            trayMenuPopup.close()
        }

        const now = Date.now()
        if (root.lastPopup === trayMenuPopup
            && root.lastTrayKey === key
            && now - root.lastPopupClosedAt < 350) {
            root.lastPopup = null
            root.lastPopupClosedAt = 0
            return
        }

        root.trayMenuAnchor = anchor
        if (!trayMenuPopup.prepare(item.service, item.menu, item.title)) {
            root.contextTrayItem(item, anchor)
            return
        }

        root.lastTrayKey = key
        root.lastPopup = trayMenuPopup
        if (root.popupCoordinator)
            root.popupCoordinator.popupRequested(root)
        trayMenuPopup.open()
    }

    function closePopups() {
        if (calendarPopup.popupVisible)
            calendarPopup.close()
        if (windowMenuPopup.popupVisible)
            windowMenuPopup.close()
        if (statusPopup.popupVisible)
            statusPopup.close()
        if (trayMenuPopup.popupVisible)
            trayMenuPopup.close()
        if (menuPopup.popupVisible)
            menuPopup.close()
        if (powerPopup.popupVisible)
            powerPopup.close()
        if (settingsPopup.popupVisible)
            settingsPopup.close()
        if (aboutPopup.popupVisible)
            aboutPopup.close()
    }

    function closePopupsFor(source) {
        if (source !== root)
            closePopups()
    }

    function scheduleCollapse() {
        if (Applet.autoHide && !rootHover.hovered && !root.anyPopupOpen)
            collapseTimer.restart()
    }

    function syncBackdropBlur() {
        if (!Applet.windowTracker)
            return
        const enabled = Applet.glassEffect && Applet.effectiveOpacity < 0.995
        Applet.windowTracker.setWindowBlur(root, enabled, 0)
        Applet.windowTracker.setWindowBlur(screenPopupWindow,
                                           enabled && screenPopupWindow.visible, 12)
    }

    Component.onCompleted: Qt.callLater(root.syncBackdropBlur)
    onWidthChanged: Qt.callLater(root.syncBackdropBlur)
    onHeightChanged: Qt.callLater(root.syncBackdropBlur)
    onVisibleChanged: Qt.callLater(root.syncBackdropBlur)

    Connections {
        target: Applet
        function onEffectiveOpacityChanged() { Qt.callLater(root.syncBackdropBlur) }
        function onGlassEffectChanged() { Qt.callLater(root.syncBackdropBlur) }
    }

    Connections {
        target: screenPopupWindow
        function onVisibleChanged() { Qt.callLater(root.syncBackdropBlur) }
        function onWidthChanged() { Qt.callLater(root.syncBackdropBlur) }
        function onHeightChanged() { Qt.callLater(root.syncBackdropBlur) }
    }

    onAnyPopupOpenChanged: {
        if (root.anyPopupOpen) {
            revealOverride = true
            collapseTimer.stop()
        } else {
            scheduleCollapse()
        }
    }

    Timer {
        id: collapseTimer
        interval: 280
        repeat: false
        onTriggered: {
            if (!rootHover.hovered && !root.anyPopupOpen)
                root.revealOverride = false
        }
    }

    Connections {
        target: root.popupCoordinator
        function onPopupRequested(source) {
            root.closePopupsFor(source)
        }
    }

    // Each display owns its popup surface so a calendar/menu opened from the
    // second monitor is positioned relative to that monitor's topbar.
    PanelPopupWindow {
        id: screenPopupWindow
        transientParent: root
        // The popup content paints its own glass surface. Disable DDE Shell's
        // built-in blurred background so it cannot darken the configured
        // opacity; backdrop blur is applied directly through the compositor.
        enableDWindow: false
    }

    Connections { target: calendarPopup; function onPopupVisibleChanged() { if (!calendarPopup.popupVisible) root.notePopupClosed(calendarPopup) } }
    Connections { target: windowMenuPopup; function onPopupVisibleChanged() { if (!windowMenuPopup.popupVisible) root.notePopupClosed(windowMenuPopup) } }
    Connections { target: statusPopup; function onPopupVisibleChanged() { if (!statusPopup.popupVisible) root.notePopupClosed(statusPopup) } }
    Connections { target: trayMenuPopup; function onPopupVisibleChanged() { if (!trayMenuPopup.popupVisible) root.notePopupClosed(trayMenuPopup) } }
    Connections { target: menuPopup; function onPopupVisibleChanged() { if (!menuPopup.popupVisible) root.notePopupClosed(menuPopup) } }
    Connections { target: powerPopup; function onPopupVisibleChanged() { if (!powerPopup.popupVisible) root.notePopupClosed(powerPopup) } }
    Connections { target: settingsPopup; function onPopupVisibleChanged() { if (!settingsPopup.popupVisible) root.notePopupClosed(settingsPopup) } }
    Connections { target: aboutPopup; function onPopupVisibleChanged() { if (!aboutPopup.popupVisible) root.notePopupClosed(aboutPopup) } }

    Item {
        id: panelRoot
        anchors.fill: parent

        HoverHandler {
            id: rootHover
            onHoveredChanged: {
                if (hovered) {
                    root.revealOverride = true
                    collapseTimer.stop()
                } else {
                    root.scheduleCollapse()
                }
            }
        }

        TopbarBackground {
            anchors.fill: parent
            fillColor: Applet.effectiveBackgroundColor
            fillOpacity: Applet.effectiveOpacity
            darkTheme: root.lightForeground
        }

        Item {
            id: contentLayer
            anchors.fill: parent
            visible: root.revealed

            Row {
                id: leftRow
                anchors.left: parent.left
                anchors.leftMargin: 4
                anchors.right: rightRow.left
                anchors.rightMargin: 8
                anchors.verticalCenter: parent.verticalCenter
                height: parent.height
                spacing: Math.max(2, Math.min(7, Math.round(root.controlHeight * 2 / 24)))
                clip: true

                TopbarIconButton {
                    id: launcherButton
                    anchors.verticalCenter: parent.verticalCenter
                    controlWidth: Math.round(root.controlHeight * 28 / 24)
                    controlHeight: root.controlHeight
                    iconSize: root.systemIconSize
                    shadowOpacity: root.glyphShadowOpacity
                    shadowOffset: root.glyphShadowOffset
                    kind: "launcher"
                    checked: menuPopup.popupVisible
                    foregroundColor: root.foreground
                    hoverColor: root.hoverColor
                    pressedColor: root.pressedColor
                    accessibleName: "顶栏菜单"
                    onClicked: root.togglePopup(menuPopup)
                }

                Rectangle {
                    anchors.verticalCenter: parent.verticalCenter
                    width: 1
                    height: root.dividerHeight
                    color: root.foreground
                    opacity: 0.16
                }

                Rectangle {
                    id: appButton
                    anchors.verticalCenter: parent.verticalCenter
                    width: Math.min(260, Math.max(74, appButtonRow.implicitWidth + 18))
                    height: root.controlHeight
                    radius: root.controlRadius
                    color: appButtonMouse.pressed
                           ? root.pressedColor
                           : (appButtonMouse.containsMouse || windowMenuPopup.popupVisible
                              ? root.hoverColor : "transparent")

                    Behavior on color {
                        ColorAnimation { duration: 90 }
                    }

                    Row {
                        id: appButtonRow
                        anchors.centerIn: parent
                        spacing: Math.max(5, Math.min(12, root.controlHeight * 5 / 24))

                        Image {
                            id: activeAppIcon
                            anchors.verticalCenter: parent.verticalCenter
                            width: root.trayIconSize
                            height: root.trayIconSize
                            source: root.hasActiveWindow && root.activeWindow.icon
                                    ? root.activeWindow.icon : ""
                            visible: root.hasActiveWindow && !!root.activeWindow.icon
                                     && root.activeWindow.icon.length > 0
                                     && status === Image.Ready
                            fillMode: Image.PreserveAspectFit
                            smooth: true
                            mipmap: true
                        }

                        Rectangle {
                            visible: !activeAppIcon.visible
                            anchors.verticalCenter: parent.verticalCenter
                            width: root.trayIconSize
                            height: root.trayIconSize
                            radius: Math.max(4, Math.min(12,
                                                         Math.round(root.trayIconSize * 4 / 16)))
                            color: root.foreground
                            opacity: 0.18

                            Text {
                                anchors.centerIn: parent
                                text: root.activeAppName.length > 0
                                      ? root.activeAppName.charAt(0).toUpperCase() : "桌"
                                color: root.foreground
                                font.family: root.systemFontFamily
                                font.pixelSize: Math.max(9, Math.min(30,
                                                                      root.trayIconSize * 9 / 16))
                                font.bold: true
                            }
                        }

                        TopbarPaintedText {
                            anchors.verticalCenter: parent.verticalCenter
                            text: root.activeAppName
                            color: root.foreground
                            fontFamily: root.systemFontFamily
                            pixelSize: Math.max(10, Applet.fontSize)
                            fontWeight: Font.Medium
                            maximumWidth: 200
                            shadowColor: "#000000"
                            shadowOpacity: root.glyphShadowOpacity
                            shadowOffset: root.glyphShadowOffset
                        }

                        TopbarPaintedText {
                            anchors.verticalCenter: parent.verticalCenter
                            text: "▾"
                            color: root.foreground
                            opacity: 0.62
                            fontFamily: root.systemFontFamily
                            pixelSize: Math.max(9, Math.min(22,
                                                           Math.round(root.controlHeight * 9 / 24)))
                            fontWeight: Font.Normal
                            shadowColor: "#000000"
                            shadowOpacity: root.glyphShadowOpacity
                            shadowOffset: root.glyphShadowOffset
                        }
                    }

                    MouseArea {
                        id: appButtonMouse
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        Accessible.name: root.activeAppName + " · " + root.activeWindowTitle
                        onClicked: root.openWindowMenu(appButton)
                    }
                }
            }

            Row {
                id: rightRow
                anchors.right: parent.right
                anchors.rightMargin: 4
                anchors.verticalCenter: parent.verticalCenter
                height: parent.height
                spacing: Math.max(1, Math.min(4, Math.round(root.controlHeight / 24)))

                Repeater {
                    id: residentRepeater
                    model: root.residentTrayItems

                    delegate: TopbarTrayButton {
                        required property var modelData
                        anchors.verticalCenter: parent.verticalCenter
                        item: modelData
                        controlSize: root.controlHeight
                        iconSize: root.trayIconSize
                        cornerRadius: root.controlRadius
                        fontFamily: root.systemFontFamily
                        draggable: true
                        trayKey: modelData.key
                        dragActive: root.trayDragActive && root.trayDragKey === modelData.key
                        foregroundColor: root.foreground
                        hoverColor: root.hoverColor
                        pressedColor: root.pressedColor
                        onLeftClicked: function(anchor) { root.handleTrayLeft(modelData, anchor) }
                        onRightClicked: function(anchor) { root.handleTrayRight(modelData, anchor) }
                        onMiddleClicked: function(anchor) { root.handleTrayMiddle(modelData, anchor) }
                        onWheeled: function(delta) { root.handleTrayWheel(modelData, delta) }
                        onDragStarted: function(key, globalX) { root.beginTrayDrag(key, globalX) }
                        onDragMoved: function(key, globalX) { root.moveTrayDrag(key, globalX) }
                        onDragEnded: function(key, globalX, cancelled) {
                            root.endTrayDrag(key, globalX, cancelled)
                        }
                    }
                }

                TopbarIconButton {
                    id: trayToggleButton
                    visible: root.trayArrowVisible
                    enabled: root.hasCollapsibleTrayItems
                    opacity: root.hasCollapsibleTrayItems ? 1.0 : 0.45
                    anchors.verticalCenter: parent.verticalCenter
                    controlWidth: Math.max(18, Math.round(root.controlHeight * 20 / 24))
                    controlHeight: root.controlHeight
                    iconSize: root.systemIconSize
                    shadowOpacity: root.glyphShadowOpacity
                    shadowOffset: root.glyphShadowOffset
                    kind: Applet.trayCollapsed ? "chevron-left" : "chevron-right"
                    checked: root.hasCollapsibleTrayItems && root.trayDragActive
                             && root.trayDragCollapsible
                    foregroundColor: root.foreground
                    hoverColor: root.hoverColor
                    pressedColor: root.pressedColor
                    accessibleName: Applet.trayCollapsed ? "展开右侧应用图标" : "收起右侧应用图标"
                    onClicked: Applet.trayCollapsed = !Applet.trayCollapsed
                }

                Repeater {
                    id: collapsibleRepeater
                    model: Applet.trayCollapsed ? [] : root.collapsibleTrayItems

                    delegate: TopbarTrayButton {
                        required property var modelData
                        anchors.verticalCenter: parent.verticalCenter
                        item: modelData
                        controlSize: root.controlHeight
                        iconSize: root.trayIconSize
                        cornerRadius: root.controlRadius
                        fontFamily: root.systemFontFamily
                        draggable: true
                        trayKey: modelData.key
                        dragActive: root.trayDragActive && root.trayDragKey === modelData.key
                        foregroundColor: root.foreground
                        hoverColor: root.hoverColor
                        pressedColor: root.pressedColor
                        onLeftClicked: function(anchor) { root.handleTrayLeft(modelData, anchor) }
                        onRightClicked: function(anchor) { root.handleTrayRight(modelData, anchor) }
                        onMiddleClicked: function(anchor) { root.handleTrayMiddle(modelData, anchor) }
                        onWheeled: function(delta) { root.handleTrayWheel(modelData, delta) }
                        onDragStarted: function(key, globalX) { root.beginTrayDrag(key, globalX) }
                        onDragMoved: function(key, globalX) { root.moveTrayDrag(key, globalX) }
                        onDragEnded: function(key, globalX, cancelled) {
                            root.endTrayDrag(key, globalX, cancelled)
                        }
                    }
                }

                TopbarTrayButton {
                    id: inputMethodButton
                    visible: root.hasInputMethod
                    anchors.verticalCenter: parent.verticalCenter
                    item: root.inputMethod
                    controlSize: root.controlHeight
                    iconSize: root.trayIconSize
                    cornerRadius: root.controlRadius
                    fontFamily: root.systemFontFamily
                    preferText: !root.inputMethod.icon
                    foregroundColor: root.foreground
                    hoverColor: root.hoverColor
                    pressedColor: root.pressedColor
                    onLeftClicked: function(anchor) {
                        if (root.inputMethod.hasMenu)
                            root.openTrayMenu(root.inputMethod, anchor)
                        else
                            root.activateTrayItem(root.inputMethod, anchor)
                    }
                    onRightClicked: function(anchor) {
                        if (root.inputMethod.hasMenu)
                            root.openTrayMenu(root.inputMethod, anchor)
                        else
                            root.contextTrayItem(root.inputMethod, anchor)
                    }
                    onWheeled: function(delta) {
                        Applet.trayClient.scrollItem(root.inputMethod.service, root.inputMethod.path,
                                                     delta, "Vertical")
                    }
                }

                Rectangle {
                    visible: root.trayItems.length > 0 || root.hasInputMethod
                    anchors.verticalCenter: parent.verticalCenter
                    width: 1
                    height: root.dividerHeight
                    color: root.foreground
                    opacity: 0.16
                }

                TopbarIconButton {
                    id: networkButton
                    controlWidth: root.systemControlWidth
                    controlHeight: root.controlHeight
                    iconSize: root.systemIconSize
                    shadowOpacity: root.glyphShadowOpacity
                    shadowOffset: root.glyphShadowOffset
                    anchors.verticalCenter: parent.verticalCenter
                    kind: Applet.systemStatus.networkOnline
                          ? (Applet.systemStatus.networkType === "ethernet" ? "ethernet" : "wifi")
                          : "wifi-off"
                    foregroundColor: root.foreground
                    hoverColor: root.hoverColor
                    pressedColor: root.pressedColor
                    checked: statusPopup.popupVisible && root.statusMode === "network"
                    accessibleName: "网络"
                    onClicked: root.toggleStatusPopup("network", networkButton)
                }

                TopbarIconButton {
                    id: bluetoothButton
                    controlWidth: root.systemControlWidth
                    controlHeight: root.controlHeight
                    iconSize: root.systemIconSize
                    shadowOpacity: root.glyphShadowOpacity
                    shadowOffset: root.glyphShadowOffset
                    visible: Applet.systemStatus.bluetoothAvailable
                    anchors.verticalCenter: parent.verticalCenter
                    kind: Applet.systemStatus.bluetoothEnabled ? "bluetooth" : "bluetooth-off"
                    foregroundColor: root.foreground
                    hoverColor: root.hoverColor
                    pressedColor: root.pressedColor
                    checked: statusPopup.popupVisible && root.statusMode === "bluetooth"
                    accessibleName: "蓝牙"
                    onClicked: root.toggleStatusPopup("bluetooth", bluetoothButton)
                }

                TopbarIconButton {
                    id: volumeButton
                    controlWidth: root.systemControlWidth
                    controlHeight: root.controlHeight
                    iconSize: root.systemIconSize
                    shadowOpacity: root.glyphShadowOpacity
                    shadowOffset: root.glyphShadowOffset
                    anchors.verticalCenter: parent.verticalCenter
                    kind: (Applet.systemStatus.muted || Applet.systemStatus.volume === 0)
                          ? "volume-mute"
                          : (Applet.systemStatus.volume < 50 ? "volume-low" : "volume-high")
                    foregroundColor: root.foreground
                    hoverColor: root.hoverColor
                    pressedColor: root.pressedColor
                    checked: statusPopup.popupVisible && root.statusMode === "volume"
                    accessibleName: "音量 " + Applet.systemStatus.volume + "%"
                    onClicked: root.toggleStatusPopup("volume", volumeButton)
                    onWheeled: function(delta) { Applet.systemStatus.adjustVolume(delta) }
                }

                TopbarIconButton {
                    id: batteryButton
                    controlWidth: root.systemControlWidth
                    controlHeight: root.controlHeight
                    iconSize: root.systemIconSize
                    shadowOpacity: root.glyphShadowOpacity
                    shadowOffset: root.glyphShadowOffset
                    visible: Applet.systemStatus.batteryAvailable
                    anchors.verticalCenter: parent.verticalCenter
                    kind: "battery"
                    level: Applet.systemStatus.batteryPercent / 100.0
                    charging: Applet.systemStatus.batteryCharging
                    foregroundColor: root.foreground
                    hoverColor: root.hoverColor
                    pressedColor: root.pressedColor
                    checked: statusPopup.popupVisible && root.statusMode === "battery"
                    accessibleName: "电池 " + Applet.systemStatus.batteryPercent + "%"
                    onClicked: root.toggleStatusPopup("battery", batteryButton)
                }

                Rectangle {
                    anchors.verticalCenter: parent.verticalCenter
                    width: 1
                    height: root.dividerHeight
                    color: root.foreground
                    opacity: 0.16
                }

                TopbarIconButton {
                    anchors.verticalCenter: parent.verticalCenter
                    controlWidth: root.systemControlWidth
                    controlHeight: root.controlHeight
                    iconSize: root.systemIconSize
                    shadowOpacity: root.glyphShadowOpacity
                    shadowOffset: root.glyphShadowOffset
                    kind: "search"
                    foregroundColor: root.foreground
                    hoverColor: root.hoverColor
                    pressedColor: root.pressedColor
                    accessibleName: "搜索"
                    onClicked: Applet.systemStatus.openSearch()
                }

                TopbarIconButton {
                    anchors.verticalCenter: parent.verticalCenter
                    controlWidth: root.systemControlWidth
                    controlHeight: root.controlHeight
                    iconSize: root.systemIconSize
                    shadowOpacity: root.glyphShadowOpacity
                    shadowOffset: root.glyphShadowOffset
                    kind: "notification"
                    foregroundColor: root.foreground
                    hoverColor: root.hoverColor
                    pressedColor: root.pressedColor
                    accessibleName: "通知中心"
                    onClicked: Applet.systemStatus.toggleNotificationCenter()
                }

                TopbarIconButton {
                    anchors.verticalCenter: parent.verticalCenter
                    controlWidth: root.systemControlWidth
                    controlHeight: root.controlHeight
                    iconSize: root.systemIconSize
                    shadowOpacity: root.glyphShadowOpacity
                    shadowOffset: root.glyphShadowOffset
                    kind: "control"
                    foregroundColor: root.foreground
                    hoverColor: root.hoverColor
                    pressedColor: root.pressedColor
                    accessibleName: "控制中心"
                    onClicked: Applet.systemStatus.toggleControlCenter()
                }

                Rectangle {
                    anchors.verticalCenter: parent.verticalCenter
                    width: 1
                    height: root.dividerHeight
                    color: root.foreground
                    opacity: 0.16
                }

                Rectangle {
                    id: clockButton
                    anchors.verticalCenter: parent.verticalCenter
                    width: clockRow.implicitWidth
                           + Math.max(14, Math.round(root.controlHeight * 14 / 24))
                    height: root.controlHeight
                    radius: root.controlRadius
                    color: clockMouse.pressed
                           ? root.pressedColor
                           : (clockMouse.containsMouse || calendarPopup.popupVisible
                              ? root.hoverColor : "transparent")

                    Behavior on color {
                        ColorAnimation { duration: 90 }
                    }

                    Row {
                        id: clockRow
                        anchors.centerIn: parent
                        // Native hinted rasterization matches the Dock's QLabel
                        // crispness, avoiding the soft edges of CurveRendering.
                        spacing: Math.max(5, Math.min(10, Math.round(root.controlHeight * 5 / 24)))

                        TopbarPaintedText {
                            visible: Applet.dateText.length > 0
                            anchors.verticalCenter: parent.verticalCenter
                            text: Applet.dateText
                            color: root.foreground
                            opacity: 0.84
                            fontFamily: root.systemFontFamily
                            pixelSize: root.clockFontSize
                            fontWeight: root.clockFontWeight
                            shadowColor: "#000000"
                            shadowOpacity: root.glyphShadowOpacity
                            shadowOffset: root.glyphShadowOffset
                        }

                        TopbarPaintedText {
                            anchors.verticalCenter: parent.verticalCenter
                            text: Applet.timeText
                            color: root.foreground
                            fontFamily: root.systemFontFamily
                            pixelSize: root.clockFontSize
                            fontWeight: root.clockFontWeight
                            shadowColor: "#000000"
                            shadowOpacity: root.glyphShadowOpacity
                            shadowOffset: root.glyphShadowOffset
                        }
                    }

                    MouseArea {
                        id: clockMouse
                        anchors.fill: parent
                        hoverEnabled: true
                        acceptedButtons: Qt.LeftButton
                        cursorShape: Qt.PointingHandCursor
                        Accessible.name: Applet.tooltipText
                        onClicked: root.togglePopup(calendarPopup)
                    }
                }
            }

            Rectangle {
                id: trayDragIndicator
                visible: root.trayDragActive
                z: 30
                width: 2
                height: Math.max(14, contentLayer.height - 12)
                radius: 1
                color: root.foreground
                opacity: 0.9
                x: Math.max(2, Math.min(contentLayer.width - width - 2,
                                         root.trayDragIndicatorX - width / 2))
                anchors.verticalCenter: parent.verticalCenter
            }
        }
    }

    CalendarPopup {
        id: calendarPopup
        popupWindow: screenPopupWindow
        popupX: root.popupXFor(clockButton, calendarPopup, true)
        popupY: root.popupYFor(calendarPopup)
    }

    ApplicationMenuPopup {
        id: windowMenuPopup
        popupWindow: screenPopupWindow
        activeWindow: root.activeWindow
        windows: root.windowList
        popupX: root.popupXFor(root.windowMenuAnchor ? root.windowMenuAnchor : appButton,
                              windowMenuPopup, false)
        popupY: root.popupYFor(windowMenuPopup)
    }

    StatusPopup {
        id: statusPopup
        popupWindow: screenPopupWindow
        mode: root.statusMode
        popupX: root.popupXFor(root.statusAnchor ? root.statusAnchor : volumeButton,
                              statusPopup, true)
        popupY: root.popupYFor(statusPopup)
    }

    TrayMenuPopup {
        id: trayMenuPopup
        popupWindow: screenPopupWindow
        popupX: root.popupXFor(root.trayMenuAnchor ? root.trayMenuAnchor : inputMethodButton,
                              trayMenuPopup, true)
        popupY: root.popupYFor(trayMenuPopup)
    }

    MenuPopup {
        id: menuPopup
        popupWindow: screenPopupWindow
        popupX: root.popupXFor(launcherButton, menuPopup, false)
        popupY: root.popupYFor(menuPopup)

        onRequestSettings: {
            close()
            Qt.callLater(function() {
                root.lastPopup = null
                if (root.popupCoordinator)
                    root.popupCoordinator.popupRequested(root)
                settingsPopup.open()
            })
        }

        onRequestAbout: {
            close()
            Qt.callLater(function() {
                root.lastPopup = null
                if (root.popupCoordinator)
                    root.popupCoordinator.popupRequested(root)
                aboutPopup.open()
            })
        }

        onRequestPower: {
            close()
            Qt.callLater(function() {
                root.lastPopup = null
                if (root.popupCoordinator)
                    root.popupCoordinator.popupRequested(root)
                powerPopup.open()
            })
        }
    }

    PowerPopup {
        id: powerPopup
        popupWindow: screenPopupWindow
        popupX: root.popupXFor(launcherButton, powerPopup, false)
        popupY: root.popupYFor(powerPopup)
    }

    SettingsPopup {
        id: settingsPopup
        popupWindow: screenPopupWindow
        popupX: root.popupXFor(launcherButton, settingsPopup, false)
        popupY: root.popupYFor(settingsPopup)
    }

    AboutPopup {
        id: aboutPopup
        popupWindow: screenPopupWindow
        popupX: root.popupXFor(launcherButton, aboutPopup, false)
        popupY: root.popupYFor(aboutPopup)
    }
}
