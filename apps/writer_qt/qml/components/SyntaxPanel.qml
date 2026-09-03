// SyntaxPanel — the right side panel. A scrollable column of the 12 syntax
// category toggles (each a colored dot + label + count, click to toggle
// highlight), a song-analysis section, and a harmonica drag handle. Mirrors
// the original's #syntax-panel. Visibility is driven by Engine.syntaxPanelOpen;
// this component owns only layout + the toggle intent.

import QtQuick
import QtQuick.Layouts
import QtQuick.Controls
import CleanWriter

Pane {
    id: root
    padding: 16
    background: Rectangle {
        color: Engine.activeTheme.bg
        border.color: Engine.activeTheme.muted
        border.width: 1
        radius: 14
        opacity: 0.97
    }

    property var t: Engine.activeTheme
    Connections {
        target: Engine
        function onActiveThemeChanged() { root.t = Engine.activeTheme }
    }

    // Category metadata: key (engine category), label, ink token.
    // Order mirrors the original's legend priority.
    property var categories: [
        { key: "urls", label: "URLs", ink: "url" },
        { key: "hashtags", label: "Hashtags", ink: "hashtag" },
        { key: "numbers", label: "Numbers", ink: "number" },
        { key: "articles", label: "Articles", ink: "article" },
        { key: "interjections", label: "Interjections", ink: "interjection" },
        { key: "prepositions", label: "Prepositions", ink: "preposition" },
        { key: "conjunctions", label: "Conjunctions", ink: "conjunction" },
        { key: "pronouns", label: "Pronouns", ink: "pronoun" },
        { key: "adverbs", label: "Adverbs", ink: "adverb" },
        { key: "verbs", label: "Verbs", ink: "verb" },
        { key: "adjectives", label: "Adjectives", ink: "adjective" },
        { key: "nouns", label: "Nouns", ink: "noun" }
    ]

    ColumnLayout {
        anchors.fill: parent
        spacing: 14

        // --- header ---
        RowLayout {
            spacing: 8
            Label {
                text: "Syntax"
                color: root.t.text
                font { family: "Space Mono"; pointSize: 12; weight: Font.Bold }
            }
            Item { Layout.fillWidth: true }
            // close handle
            ToolButton {
                text: "✕"
                onClicked: Engine.syntaxPanelOpen = false
                contentItem: Text {
                    text: parent.text
                    color: root.t.muted
                    font { family: "Space Mono"; pointSize: 12 }
                }
                background: Rectangle { color: "transparent" }
            }
        }

        // --- category toggles ---
        ColumnLayout {
            spacing: 6
            Repeater {
                model: root.categories
                delegate: RowLayout {
                    spacing: 8
                    readonly property bool on: Engine.highlightConfig[modelData.key] === true
                    readonly property string ink: root.t.ink[modelData.ink] || root.t.text
                    readonly property int count: Engine.stats.byClass[modelData.key] || 0

                    // colored dot — full when on, dimmed ring when off
                    Rectangle {
                        width: 10; height: 10; radius: 5
                        color: parent.on ? parent.ink : "transparent"
                        border.color: parent.ink
                        border.width: parent.on ? 0 : 1
                    }
                    Label {
                        text: modelData.label
                        color: parent.on ? root.t.text : root.t.muted
                        font { family: "Space Mono"; pointSize: 11 }
                    }
                    Item { Layout.fillWidth: true }
                    Label {
                        text: count
                        visible: count > 0
                        color: root.t.muted
                        font { family: "Space Mono"; pointSize: 10 }
                    }

                    MouseArea {
                        anchors.fill: parent
                        cursorShape: Qt.PointingHandCursor
                        hoverEnabled: true
                        onEntered: Engine.hoveredCategory = modelData.key
                        onExited: Engine.hoveredCategory = ""
                        onClicked: Engine.toggleCategory(modelData.key)
                    }
                }
            }
        }

        // --- divider ---
        Rectangle { height: 1; color: root.t.muted; opacity: 0.3; Layout.fillWidth: true }

        // --- song analysis header ---
        RowLayout {
            spacing: 8
            Label {
                text: "Syllables & rhyme"
                color: root.t.text
                font { family: "Space Mono"; pointSize: 12; weight: Font.Bold }
            }
            Item { Layout.fillWidth: true }
            Switch {
                checked: Engine.songMode
                onCheckedChanged: Engine.songMode = checked
                contentItem: Text {
                    text: parent.checked ? "on" : "off"
                    color: root.t.muted
                    font { family: "Space Mono"; pointSize: 10 }
                }
                background: Rectangle {
                    radius: 999
                    color: parent.checked ? root.t.accent : "transparent"
                    border.color: parent.checked ? root.t.accent : root.t.muted
                    border.width: 1
                }
                indicator: Rectangle {}
            }
        }

        // --- song lines ---
        ScrollView {
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            ScrollBar.horizontal.policy: ScrollBar.AlwaysOff
            ColumnLayout {
                width: root.width - 32
                spacing: 4
                Repeater {
                    model: Engine.songLines
                    delegate: RowLayout {
                        spacing: 6
                        property var groupLabels: ({})
                        Label {
                            text: modelData.syllables || ""
                            color: root.t.accent
                            font { family: "Space Mono"; pointSize: 11 }
                            Layout.preferredWidth: 18
                            horizontalAlignment: Text.AlignRight
                        }
                        Label {
                            text: {
                                if (modelData.rhymeGroup < 0) return "·";
                                var labels = parent.groupLabels;
                                if (labels[modelData.rhymeGroup] === undefined)
                                    labels[modelData.rhymeGroup] = String.fromCharCode(65 + Object.keys(labels).length);
                                return labels[modelData.rhymeGroup];
                            }
                            color: root.t.muted
                            font { family: "Space Mono"; pointSize: 11; weight: Font.Bold }
                            Layout.preferredWidth: 12
                        }
                        Label {
                            text: modelData.text
                            color: root.t.text
                            font { family: "Space Mono"; pointSize: 11 }
                            wrapMode: Text.Wrap
                            Layout.fillWidth: true
                        }
                    }
                }
            }
        }
    }
}
