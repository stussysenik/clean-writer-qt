// ThemeSwatches — the 9-theme selector row in the top bar.
//
// Mirrors the original's #themes swatch row: one circle per theme (filled with
// its background color), accent border on the active theme, click to select.
// Themes come from Engine.themes (emitted from engine data).

import QtQuick
import CleanWriter

Row {
    spacing: 6

    Repeater {
        model: Engine.themes
        delegate: Rectangle {
            readonly property bool isSelected: index === Engine.themeIndex
            width: 16; height: 16
            radius: 8
            color: modelData.bg
            border.color: isSelected ? Engine.activeTheme.accent : "transparent"
            border.width: 2

            MouseArea {
                anchors.fill: parent
                cursorShape: Qt.PointingHandCursor
                hoverEnabled: true
                onEntered: scale = 1.18
                onExited: scale = 1.0
                onClicked: Engine.selectTheme(index)
            }
            Behavior on scale { NumberAnimation { duration: 150 } }
        }
    }
}
