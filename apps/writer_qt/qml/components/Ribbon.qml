// Ribbon — the left rail. Write / Journal / Novel workstation tabs on top,
// a docs bookmark cluster at the bottom. Mirrors the original's #ribbon:
// a slim vertical rail that switches the workstation mode and surfaces saved
// documents. Active tab is filled with the accent; idle tabs are ghosted.

import QtQuick
import QtQuick.Layouts
import CleanWriter

Rectangle {
    id: root
    width: 64
    color: Engine.activeTheme.bg
    border.color: Engine.activeTheme.muted
    border.width: 1
    opacity: 0.98

    property var t: Engine.activeTheme
    Connections {
        target: Engine
        function onActiveThemeChanged() { root.t = Engine.activeTheme }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.topMargin: 12
        anchors.bottomMargin: 12
        spacing: 4

        // --- brand mark (top) ---
        Label {
            text: "cw"
            color: root.t.accent
            font { family: "Space Mono"; pointSize: 14; weight: Font.Bold }
            Layout.alignment: Qt.AlignHCenter
        }

        Item { Layout.preferredHeight: 18 }

        // --- workstation tabs ---
        Repeater {
            model: [
                { mode: "write", label: "Write", glyph: "✎" },
                { mode: "journal", label: "Journal", glyph: "☰" },
                { mode: "novel", label: "Novel", glyph: "❏" }
            ]
            delegate: ColumnLayout {
                spacing: 4
                Layout.alignment: Qt.AlignHCenter
                readonly property bool isActive: Engine.workstationMode === modelData.mode

                Rectangle {
                    width: 40; height: 40
                    radius: 12
                    color: isActive ? root.t.accent : "transparent"
                    border.color: isActive ? root.t.accent : root.t.muted
                    border.width: isActive ? 0 : 1

                    Label {
                        anchors.centerIn: parent
                        text: modelData.glyph
                        color: isActive ? root.t.bg : root.t.muted
                        font { family: "Space Mono"; pointSize: 16 }
                    }

                    MouseArea {
                        anchors.fill: parent
                        cursorShape: Qt.PointingHandCursor
                        hoverEnabled: true
                        onEntered: parent.scale = 1.06
                        onExited: parent.scale = 1.0
                        onClicked: Engine.selectWorkstation(modelData.mode)
                    }
                    Behavior on scale { NumberAnimation { duration: 130 } }
                }
                Label {
                    text: modelData.label
                    color: isActive ? root.t.text : root.t.muted
                    font { family: "Space Mono"; pointSize: 8 }
                    Layout.alignment: Qt.AlignHCenter
                }
            }
        }

        Item { Layout.fillHeight: true }

        // --- docs bookmark cluster (bottom) ---
        ColumnLayout {
            spacing: 8
            Layout.alignment: Qt.AlignHCenter
            Repeater {
                model: 3
                delegate: Rectangle {
                    width: 34; height: 6
                    radius: 3
                    color: index === 0 ? root.t.accent : root.t.muted
                    opacity: index === 0 ? 1.0 : 0.4
                }
            }
        }

        // --- panel toggle (syntax) ---
        Rectangle {
            width: 40; height: 40
            radius: 12
            color: Engine.syntaxPanelOpen ? root.t.accent : "transparent"
            border.color: Engine.syntaxPanelOpen ? root.t.accent : root.t.muted
            border.width: Engine.syntaxPanelOpen ? 0 : 1
            Layout.alignment: Qt.AlignHCenter

            Label {
                anchors.centerIn: parent
                text: "⌘"
                color: Engine.syntaxPanelOpen ? root.t.bg : root.t.muted
                font { family: "Space Mono"; pointSize: 16 }
            }
            MouseArea {
                anchors.fill: parent
                cursorShape: Qt.PointingHandCursor
                onClicked: Engine.syntaxPanelOpen = !Engine.syntaxPanelOpen
            }
        }
    }
}
