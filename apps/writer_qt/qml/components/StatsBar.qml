// StatsBar — the footer stats + syntax legend.
//
// Mirrors the original's footer: word/char/sentence/paragraph/read-time stats
// on the left, a per-category color legend on the right. Stats and legend are
// pure functions of Engine.stats / Engine.activeTheme (read from the engine).

import QtQuick
import QtQuick.Layouts
import CleanWriter

RowLayout {
    anchors.fill: parent
    anchors.leftMargin: 24
    anchors.rightMargin: 24
    spacing: 18

    property var t: Engine.activeTheme
    Connections {
        target: Engine
        function onActiveThemeChanged() { parent.t = Engine.activeTheme }
    }

    // --- Left: reading stats ---
    RowLayout {
        spacing: 16
        Layout.alignment: Qt.AlignVCenter
        Label {
            text: '<b>' + Engine.stats.words + '</b> words'
            textFormat: Text.RichText
            color: Engine.activeTheme.muted
            font { family: "Space Mono"; pointSize: 12 }
        }
        Label {
            text: '<b>' + Engine.stats.characters_no_space + '</b> chars'
            textFormat: Text.RichText
            color: Engine.activeTheme.muted
            font { family: "Space Mono"; pointSize: 12 }
        }
        Label {
            text: '<b>' + Engine.stats.sentences + '</b> sentences'
            textFormat: Text.RichText
            color: Engine.activeTheme.muted
            font { family: "Space Mono"; pointSize: 12 }
        }
        Label {
            text: '<b>' + Engine.stats.paragraphs + '</b> paragraphs'
            textFormat: Text.RichText
            color: Engine.activeTheme.muted
            font { family: "Space Mono"; pointSize: 12 }
        }
        Label {
            text: '<b>' + Engine.stats.reading_minutes + '</b> min read'
            textFormat: Text.RichText
            color: Engine.activeTheme.muted
            font { family: "Space Mono"; pointSize: 12 }
        }
    }

    Item { Layout.fillWidth: true }

    // --- Right: syntax legend (one dot per category that has matches) ---
    RowLayout {
        spacing: 12
        Layout.alignment: Qt.AlignVCenter
        Repeater {
            // Category order mirrors the original legend order.
            model: [
                { key: "nouns", label: "noun" },
                { key: "verbs", label: "verb" },
                { key: "adjectives", label: "adjective" },
                { key: "adverbs", label: "adverb" },
                { key: "urls", label: "url" },
                { key: "numbers", label: "number" },
                { key: "hashtags", label: "hashtag" }
            ]
            RowLayout {
                spacing: 4
                readonly property int count: Engine.stats.byClass[modelData.key] || 0
                visible: count > 0
                Rectangle {
                    width: 8; height: 8; radius: 4
                    color: Engine.activeTheme.ink[modelData.key] || Engine.activeTheme.text
                }
                Label {
                    text: modelData.label + ' ' + count
                    color: Engine.activeTheme.muted
                    font { family: "Space Mono"; pointSize: 11 }
                }
            }
        }
    }
}
