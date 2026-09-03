// Journal — the journal workstation. A date-nav header up top, a weekly
// overview strip, and a month calendar below. Mirrors the original's journal:
// pick a date to write an entry, see the month at a glance, browse the week.
// Visibility is driven by Engine.journalMode; this owns only layout + the
// date-selection intent (which flows back to Engine.journalDate).

import QtQuick
import QtQuick.Layouts
import QtQuick.Controls
import CleanWriter

Rectangle {
    id: root
    color: Engine.activeTheme.bg

    property var t: Engine.activeTheme
    Connections {
        target: Engine
        function onActiveThemeChanged() { root.t = Engine.activeTheme }
    }

    readonly property date currentDate: Engine.journalDate
    property var gridCells: []   // 6x7 month grid; recomputed on date change

    function prevDay()    { Engine.journalDate = new Date(currentDate.getTime() - 86400000); }
    function nextDay()    { Engine.journalDate = new Date(currentDate.getTime() + 86400000); }
    function prevWeek()   { Engine.journalDate = new Date(currentDate.getTime() - 7*86400000); }
    function nextWeek()   { Engine.journalDate = new Date(currentDate.getTime() + 7*86400000); }

    // Rebuild the month grid whenever the selected date changes.
    function rebuildGrid() {
        var first = new Date(currentDate.getFullYear(), currentDate.getMonth(), 1);
        var startOffset = first.getDay();
        var daysInMonth = new Date(currentDate.getFullYear(), currentDate.getMonth() + 1, 0).getDate();
        var cells = [];
        for (var i = 0; i < startOffset; ++i) cells.push(0);
        for (var d = 1; d <= daysInMonth; ++d) cells.push(d);
        while (cells.length < 42) cells.push(0);
        gridCells = cells;
    }

    onCurrentDateChanged: rebuildGrid()

    Component.onCompleted: rebuildGrid()

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 24
        spacing: 20

        // --- header: date nav ---
        RowLayout {
            spacing: 12
            Label {
                text: "Journal"
                color: root.t.text
                font { family: "Space Mono"; pointSize: 18; weight: Font.Bold }
            }
            Item { Layout.fillWidth: true }
            Button { text: "‹"; onClicked: prevDay(); width: 32; height: 32;
                contentItem: Text { text: parent.text; color: root.t.muted; font { family: "Space Mono"; pointSize: 14 } }
                background: Rectangle { radius: 999; border.color: root.t.muted; border.width: 1; color: "transparent" } }
            Label {
                text: Qt.formatDateTime(currentDate, "dddd, MMMM d")
                color: root.t.text
                font { family: "Space Mono"; pointSize: 13; weight: Font.DemiBold }
            }
            Button { text: "›"; onClicked: nextDay(); width: 32; height: 32;
                contentItem: Text { text: parent.text; color: root.t.muted; font { family: "Space Mono"; pointSize: 14 } }
                background: Rectangle { radius: 999; border.color: root.t.muted; border.width: 1; color: "transparent" } }
            Button { text: "Today"; onClicked: Engine.journalDate = new Date();
                contentItem: Text { text: parent.text; color: root.t.bg; font { family: "Space Mono"; pointSize: 10 } }
                background: Rectangle { radius: 999; color: root.t.accent } }
        }

        // --- weekly overview strip ---
        RowLayout {
            spacing: 8
            Repeater {
                model: 7
                delegate: Rectangle {
                    readonly property date day: new Date(currentDate.getTime() + (index - 3) * 86400000)
                    readonly property bool isSelected: Qt.formatDate(day, "yyyyMMdd") === Qt.formatDate(currentDate, "yyyyMMdd")
                    Layout.fillWidth: true
                    height: 64
                    radius: 10
                    color: isSelected ? root.t.accent : "transparent"
                    border.color: isSelected ? root.t.accent : root.t.muted
                    border.width: isSelected ? 0 : 1
                    ColumnLayout {
                        anchors.centerIn: parent
                        Label {
                            text: Qt.formatDateTime(day, "ddd")
                            color: isSelected ? root.t.bg : root.t.muted
                            font { family: "Space Mono"; pointSize: 9 }
                            Layout.alignment: Qt.AlignHCenter
                        }
                        Label {
                            text: Qt.formatDateTime(day, "d")
                            color: isSelected ? root.t.bg : root.t.text
                            font { family: "Space Mono"; pointSize: 14; weight: Font.Bold }
                            Layout.alignment: Qt.AlignHCenter
                        }
                    }
                    MouseArea {
                        anchors.fill: parent
                        cursorShape: Qt.PointingHandCursor
                        onClicked: Engine.journalDate = day
                    }
                }
            }
        }

        // --- month calendar grid ---
        ColumnLayout {
            spacing: 6
            RowLayout {
                spacing: 8
                Button { text: "‹"; onClicked: prevWeek(); width: 28; height: 28;
                    contentItem: Text { text: parent.text; color: root.t.muted; font { family: "Space Mono"; pointSize: 12 } }
                    background: Rectangle { radius: 999; border.color: root.t.muted; border.width: 1; color: "transparent" } }
                Label {
                    text: Qt.formatDateTime(currentDate, "MMMM yyyy")
                    color: root.t.text
                    font { family: "Space Mono"; pointSize: 12; weight: Font.Bold }
                }
                Button { text: "›"; onClicked: nextWeek(); width: 28; height: 28;
                    contentItem: Text { text: parent.text; color: root.t.muted; font { family: "Space Mono"; pointSize: 12 } }
                    background: Rectangle { radius: 999; border.color: root.t.muted; border.width: 1; color: "transparent" } }
                Item { Layout.fillWidth: true }
            }
            GridLayout {
                columns: 7
                columnSpacing: 6
                rowSpacing: 6
                Repeater {
                    model: ["S","M","T","W","T","F","S"]
                    delegate: Label {
                        text: modelData
                        color: root.t.muted
                        font { family: "Space Mono"; pointSize: 9 }
                        Layout.alignment: Qt.AlignHCenter
                        Layout.preferredWidth: 36
                    }
                }
                Repeater {
                    model: gridCells
                    delegate: Rectangle {
                        readonly property bool isToday: modelData > 0
                            && currentDate.getFullYear() === new Date().getFullYear()
                            && currentDate.getMonth() === new Date().getMonth()
                            && modelData === new Date().getDate()
                        readonly property bool isSelected: modelData === currentDate.getDate()
                        Layout.preferredWidth: 36; Layout.preferredHeight: 36
                        radius: 8
                        color: isSelected ? root.t.accent : "transparent"
                        border.color: isToday ? root.t.accent : "transparent"
                        border.width: isToday ? 1 : 0
                        visible: modelData > 0
                        Label {
                            anchors.centerIn: parent
                            text: modelData
                            color: isSelected ? root.t.bg : root.t.text
                            font { family: "Space Mono"; pointSize: 11 }
                        }
                        MouseArea {
                            anchors.fill: parent
                            cursorShape: Qt.PointingHandCursor
                            onClicked: {
                                var nd = new Date(currentDate);
                                nd.setDate(modelData);
                                Engine.journalDate = nd;
                            }
                        }
                    }
                }
            }
        }

        Item { Layout.fillHeight: true }
    }
}
