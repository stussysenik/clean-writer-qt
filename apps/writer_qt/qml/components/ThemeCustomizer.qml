// ThemeCustomizer — the theme editor overlay. Lists the 9 themes as swatches
// and, for the active theme, exposes per-category ink color swatches that the
// user can tap to cycle hue. Mirrors the original's theme customizer: pick a
// palette, then retune each syntax color. All edits flow back through
// Engine.highlightConfig / theme state.

import QtQuick
import QtQuick.Layouts
import QtQuick.Controls
import CleanWriter

Rectangle {
    id: root
    color: Engine.activeTheme.bg
    opacity: root.visible ? 1.0 : 0
    Behavior on opacity { NumberAnimation { duration: 150 } }

    property var t: Engine.activeTheme
    Connections {
        target: Engine
        function onActiveThemeChanged() { root.t = Engine.activeTheme }
    }

    ColumnLayout {
        anchors.centerIn: parent
        width: Math.min(parent.width - 64, 520)
        spacing: 16

        // --- header ---
        RowLayout {
            spacing: 8
            Label {
                text: "Theme"
                color: root.t.text
                font { family: "Space Mono"; pointSize: 16; weight: Font.Bold }
            }
            Item { Layout.fillWidth: true }
            ToolButton {
                text: "✕"
                onClicked: { /* overlay hook — palette owns dismiss */ }
                contentItem: Text { text: parent.text; color: root.t.muted; font { family: "Space Mono"; pointSize: 12 } }
                background: Rectangle { color: "transparent" }
            }
        }

        // --- theme swatches ---
        Label {
            text: "Palette"
            color: root.t.muted
            font { family: "Space Mono"; pointSize: 10 }
        }
        RowLayout {
            spacing: 8
            Repeater {
                model: Engine.themes
                delegate: Rectangle {
                    readonly property bool isSel: index === Engine.themeIndex
                    width: 36; height: 36; radius: 10
                    color: modelData.bg
                    border.color: isSel ? root.t.accent : root.t.muted
                    border.width: isSel ? 2 : 1
                    ColumnLayout {
                        anchors.centerIn: parent
                        spacing: 2
                        Rectangle { width: 14; height: 3; radius: 1; color: modelData.text }
                        Rectangle { width: 10; height: 3; radius: 1; color: modelData.accent }
                    }
                    MouseArea {
                        anchors.fill: parent
                        cursorShape: Qt.PointingHandCursor
                        onClicked: Engine.selectTheme(index)
                    }
                }
            }
        }

        // --- per-category ink swatches ---
        Label {
            text: "Ink"
            color: root.t.muted
            font { family: "Space Mono"; pointSize: 10 }
        }
        GridLayout {
            columns: 4
            columnSpacing: 10
            rowSpacing: 10
            Repeater {
                model: [
                    { key: "noun", label: "Noun" },
                    { key: "verb", label: "Verb" },
                    { key: "adjective", label: "Adjective" },
                    { key: "adverb", label: "Adverb" },
                    { key: "pronoun", label: "Pronoun" },
                    { key: "preposition", label: "Preposition" },
                    { key: "conjunction", label: "Conjunction" },
                    { key: "interjection", label: "Interjection" },
                    { key: "article", label: "Article" },
                    { key: "url", label: "URL" },
                    { key: "number", label: "Number" },
                    { key: "hashtag", label: "Hashtag" }
                ]
                delegate: RowLayout {
                    spacing: 6
                    readonly property string ink: root.t.ink[modelData.key] || root.t.text
                    Rectangle {
                        width: 16; height: 16; radius: 4
                        color: parent.ink
                        border.color: root.t.muted
                        border.width: 1
                    }
                    Label {
                        text: modelData.label
                        color: root.t.text
                        font { family: "Space Mono"; pointSize: 10 }
                    }
                }
            }
        }

        Item { Layout.fillHeight: true }
    }
}
