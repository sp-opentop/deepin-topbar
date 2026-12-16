import QtQuick 2.15
import org.deepin.ds 1.0

PanelPopup {
    id: root

    property int viewYear: Applet.todayYear
    property int viewMonth: Applet.todayMonth
    property int selectedYear: Applet.todayYear
    property int selectedMonth: Applet.todayMonth
    property int selectedDay: Applet.todayDay
    property var cells: []
    property string todayKey: Applet.todayDateKey

    readonly property int cellWidth: Math.floor((width - 20) / 7)
    readonly property int cellHeight: 41
    readonly property int rowCount: Math.max(1, Math.ceil(cells.length / 7))
    readonly property bool darkTheme: Applet.foregroundColor === "#ffffff"
    readonly property color primaryText: Applet.foregroundColor
    readonly property color mutedText: darkTheme ? "#c8d1df" : "#5d6675"
    readonly property color accentColor: "#3b82f6"
    readonly property color festivalColor: "#ff9d5c"
    readonly property color hoverColor: darkTheme ? Qt.rgba(1, 1, 1, 0.10)
                                                  : Qt.rgba(0, 0, 0, 0.06)

    width: 342
    height: 172 + rowCount * cellHeight
    windowTitle: "dde-shell/topbar-calendar"

    onPopupVisibleChanged: {
        if (popupVisible)
            syncToToday()
    }

    onTodayKeyChanged: {
        if (!popupVisible)
            syncToToday()
    }

    function refreshCells() {
        cells = Applet.calendarCells(viewYear, viewMonth)
    }

    function syncToToday() {
        viewYear = Applet.todayYear
        viewMonth = Applet.todayMonth
        selectedYear = Applet.todayYear
        selectedMonth = Applet.todayMonth
        selectedDay = Applet.todayDay
        refreshCells()
    }

    function shiftMonth(delta) {
        const total = viewYear * 12 + (viewMonth - 1) + delta
        const newYear = Math.floor(total / 12)
        const newMonth = (total % 12) + 1
        if (newYear < 1901 || newYear > 2100)
            return
        viewYear = newYear
        viewMonth = newMonth
        refreshCells()
    }

    function shiftYear(delta) {
        shiftMonth(delta * 12)
    }

    function isSelected(day) {
        return day > 0
            && viewYear === selectedYear
            && viewMonth === selectedMonth
            && day === selectedDay
    }

    Component.onCompleted: syncToToday()

    PopupSurface {
        anchors.fill: parent
    }

    Column {
        anchors.fill: parent
        anchors.margins: 10
        spacing: 5

        Item {
            width: parent.width
            height: 30

            TopbarTextButton {
                anchors.left: parent.left
                anchors.verticalCenter: parent.verticalCenter
                width: 30
                text: "‹‹"
                fontSize: 16
                foregroundColor: root.primaryText
                hoverColor: root.hoverColor
                pressedColor: root.hoverColor
                onClicked: root.shiftYear(-1)
            }

            TopbarTextButton {
                anchors.left: parent.left
                anchors.leftMargin: 30
                anchors.verticalCenter: parent.verticalCenter
                width: 28
                text: "‹"
                fontSize: 17
                foregroundColor: root.primaryText
                hoverColor: root.hoverColor
                pressedColor: root.hoverColor
                onClicked: root.shiftMonth(-1)
            }

            Text {
                anchors.centerIn: parent
                text: root.viewYear + "年" + root.viewMonth + "月"
                color: root.primaryText
                font.pixelSize: 14
                font.bold: true
            }

            TopbarTextButton {
                anchors.right: parent.right
                anchors.rightMargin: 30
                anchors.verticalCenter: parent.verticalCenter
                width: 28
                text: "›"
                fontSize: 17
                foregroundColor: root.primaryText
                hoverColor: root.hoverColor
                pressedColor: root.hoverColor
                onClicked: root.shiftMonth(1)
            }

            TopbarTextButton {
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                width: 30
                text: "››"
                fontSize: 16
                foregroundColor: root.primaryText
                hoverColor: root.hoverColor
                pressedColor: root.hoverColor
                onClicked: root.shiftYear(1)
            }
        }

        Row {
            width: parent.width
            height: 18

            Repeater {
                model: ["日", "一", "二", "三", "四", "五", "六"]

                Text {
                    width: root.cellWidth
                    height: 18
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                    text: modelData
                    color: root.mutedText
                    font.pixelSize: 10
                    font.bold: true
                }
            }
        }

        Grid {
            id: dayGrid
            width: parent.width
            height: root.rowCount * root.cellHeight
            columns: 7

            Repeater {
                model: root.cells

                Item {
                    id: dayCell
                    width: root.cellWidth
                    height: root.cellHeight

                    readonly property int dayNumber: modelData.day
                    readonly property string lunarLabel: modelData.lunarText || ""
                    readonly property string festivalLabel: modelData.festival || ""
                    readonly property bool active: dayNumber > 0
                    readonly property bool today: modelData.isToday === true
                    readonly property bool selected: root.isSelected(dayNumber)

                    Rectangle {
                        anchors.fill: parent
                        anchors.margins: 2
                        radius: 7
                        color: dayCell.selected
                               ? root.accentColor
                               : (dayCell.today
                                  ? Qt.rgba(0.23, 0.51, 0.96, 0.18)
                                  : (cellMouse.containsMouse && dayCell.active
                                     ? root.hoverColor
                                     : "transparent"))
                        border.width: dayCell.today && !dayCell.selected ? 1 : 0
                        border.color: root.accentColor
                    }

                    Column {
                        visible: dayCell.active
                        anchors.centerIn: parent
                        spacing: 0
                        width: parent.width - 4

                        Text {
                            anchors.horizontalCenter: parent.horizontalCenter
                            text: dayCell.dayNumber
                            color: dayCell.selected ? "#ffffff" : root.primaryText
                            font.pixelSize: 12
                            font.bold: true
                        }

                        Text {
                            anchors.horizontalCenter: parent.horizontalCenter
                            width: parent.width
                            horizontalAlignment: Text.AlignHCenter
                            elide: Text.ElideRight
                            text: dayCell.festivalLabel.length > 0
                                  ? dayCell.festivalLabel
                                  : dayCell.lunarLabel
                            color: dayCell.selected
                                   ? "#ffffff"
                                   : (dayCell.festivalLabel.length > 0
                                      ? root.festivalColor
                                      : root.mutedText)
                            font.pixelSize: 9
                        }
                    }

                    MouseArea {
                        id: cellMouse
                        anchors.fill: parent
                        hoverEnabled: true
                        enabled: dayCell.active
                        cursorShape: Qt.PointingHandCursor
                        onClicked: {
                            root.selectedYear = root.viewYear
                            root.selectedMonth = root.viewMonth
                            root.selectedDay = dayCell.dayNumber
                        }
                    }
                }
            }
        }

        Item {
            width: parent.width
            height: 58

            Column {
                width: parent.width
                anchors.centerIn: parent
                spacing: 1

                Text {
                    width: parent.width
                    horizontalAlignment: Text.AlignHCenter
                    text: root.selectedMonth + "月" + root.selectedDay + "日 "
                          + Applet.weekdayName(root.selectedYear, root.selectedMonth, root.selectedDay)
                    color: root.primaryText
                    font.pixelSize: 12
                    font.bold: true
                }

                Text {
                    width: parent.width
                    horizontalAlignment: Text.AlignHCenter
                    elide: Text.ElideRight
                    text: Applet.fullLunar(root.selectedYear, root.selectedMonth, root.selectedDay)
                    color: root.mutedText
                    font.pixelSize: 10
                }

                Text {
                    width: parent.width
                    horizontalAlignment: Text.AlignHCenter
                    visible: text.length > 0
                    text: Applet.festival(root.selectedYear, root.selectedMonth, root.selectedDay)
                    color: root.festivalColor
                    font.pixelSize: 10
                }
            }
        }

        TopbarTextButton {
            anchors.horizontalCenter: parent.horizontalCenter
            width: 88
            height: 26
            text: "回到今天"
            fontSize: 11
            foregroundColor: root.accentColor
            hoverColor: root.hoverColor
            pressedColor: root.hoverColor
            onClicked: root.syncToToday()
        }
    }
}
