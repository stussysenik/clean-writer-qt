// Toolbar — the bottom action bar. Reading stats on the left (words, chars,
// sentences, paragraphs, read-time — mirrors the original footer), the mode
// toggles (song / read / code / typewriter / unstylized) and focus-mode cycle
// in the middle, and the command-palette launcher on the right. Mirrors the
// original's #toolbar + footer: one horizontal row that surfaces state and
// drives engine mode flags.

import QtQuick
import QtQuick.Layouts
import CleanWriter

Rectangle {
    id: root
    height: 52
    color: Engine.activeTheme.bg
    border.color: Engine.activeTheme.muted
    border.width: 1
    opacity: 0.98

    property var t: Engine.activeTheme
    Connections {
        target: Engine
        function onActiveThemeChanged() { root.t = Engine.activeTheme }
    }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 16
        anchors.rightMargin: 16
        spacing: 14

        // --- left: reading stats ---
        RowLayout {
            spacing: 14
            Layout.alignment: Qt.AlignVCenter
            Label {
                text: '<b>' + Engine.stats.words + '</b> words'
                textFormat: Text.RichText
                color: root.t.muted
                font { family: "Space Mono"; pointSize: 11 }
            }
            Label {
                text: '<b>' + Engine.stats.characters_no_space + '</b> chars'
                textFormat: Text.RichText
                color: root.t.muted
                font { family: "Space Mono"; pointSize: 11 }
            }
            Label {
                text: '<b>' + Engine.stats.sentences + '</b> sentences'
                textFormat: Text.RichText
                color: root.t.muted
                font { family: "Space Mono"; pointSize: 11 }
            }
            Label {
                text: '<b>' + Engine.stats.paragraphs + '</b> paragraphs'
                textFormat: Text.RichText
                color: root.t.muted
                font { family: "Space Mono"; pointSize: 11 }
            }
            Label {
                text: '<b>' + Engine.stats.reading_minutes + '</b> min'
                textFormat: Text.RichText
                color: root.t.muted
                font { family: "Space Mono"; pointSize: 11 }
            }
        }

        Rectangle { width: 1; height: 24; color: root.t.muted; opacity: 0.3 }

        // --- focus-mode cycle ---
        RowLayout {
            spacing: 6
            Label {
                text: "Focus"
                color: root.t.muted
                font { family: "Space Mono"; pointSize: 10 }
            }
            Button {
                text: Engine.focusMode
                onClicked: Engine.cycleFocusMode()
                background: Rectangle {
                    radius: 999
                    color: Engine.focusMode !== "none" ? root.t.accent : "transparent"
                    border.color: Engine.focusMode !== "none" ? root.t.accent : root.t.muted
                    border.width: 1
                }
                contentItem: Text {
                    text: parent.text
                    color: Engine.focusMode !== "none" ? root.t.bg : root.t.muted
                    font { family: "Space Mono"; pointSize: 10 }
                    horizontalAlignment: Text.AlignCenter
                }
            }
        }

        Rectangle { width: 1; height: 24; color: root.t.muted; opacity: 0.3 }

        // --- mode toggles ---
        RowLayout {
            spacing: 6
            Repeater {
                model: [
                    { flag: "song", label: "Song", prop: "songMode" },
                    { flag: "read", label: "Read", prop: "readMode" },
                    { flag: "code", label: "Code", prop: "codeMode" },
                    { flag: "typewriter", label: "Type", prop: "typewriterMode" },
                    { flag: "unstylized", label: "Plain", prop: "unstylizedMode" }
                ]
                delegate: Button {
                    checked: Engine[modelData.prop] === true
                    onClicked: Engine[modelData.prop] = !Engine[modelData.prop]
                    background: Rectangle {
                        radius: 999
                        color: parent.checked ? root.t.accent : "transparent"
                        border.color: parent.checked ? root.t.accent : root.t.muted
                        border.width: 1
                    }
                    contentItem: Text {
                        text: modelData.label
                        color: parent.checked ? root.t.bg : root.t.muted
                        font { family: "Space Mono"; pointSize: 10 }
                        horizontalAlignment: Text.AlignCenter
                    }
                }
            }
        }

        Item { Layout.fillWidth: true }

        // --- command-palette launcher (right) ---
        Button {
            text: "⌘ K"
            onClicked: Engine.commandPaletteOpen = true
            background: Rectangle {
                radius: 999
                color: "transparent"
                border.color: root.t.muted
                border.width: 1
            }
            contentItem: Text {
                text: parent.text
                color: root.t.muted
                font { family: "Space Mono"; pointSize: 10 }
                horizontalAlignment: Text.AlignCenter
            }
        }
    }
}
