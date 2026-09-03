// CommandPalette — the modal command palette. A search field up top, a filtered
// + categorized list of commands below. Mirrors the original's command palette:
// fuzzy text match, keyboard navigation (↑/↓/Enter/Esc), grouped by category.
// Routes each command's `action` string to the engine on selection.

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

    // --- local state ---
    property string query: ""
    property int selected: 0
    property var matches: []   // filtered command list; recomputed below

    // Recompute matches whenever the query or the command catalog changes.
    function recompute() {
        var out = [];
        for (var i = 0; i < Engine.commands.length; ++i) {
            var cmd = Engine.commands[i];
            if (query.length === 0) { out.push(cmd); continue; }
            var q = query.toLowerCase();
            if (cmd.name.toLowerCase().indexOf(q) >= 0
                || cmd.category.toLowerCase().indexOf(q) >= 0)
                out.push(cmd);
        }
        matches = out;
        selected = 0;
    }

    onQueryChanged: recompute()
    Connections {
        target: Engine
        function onCommandsChanged() { root.recompute(); }
    }

    function runAction(action) {
        if (action === "song") Engine.songMode = !Engine.songMode;
        else if (action === "read") Engine.readMode = !Engine.readMode;
        else if (action === "typewriter") Engine.typewriterMode = !Engine.typewriterMode;
        else if (action === "code") Engine.codeMode = !Engine.codeMode;
        else if (action === "unstylized") Engine.unstylizedMode = !Engine.unstylizedMode;
        else if (action === "cycleFocus") Engine.cycleFocusMode();
        else if (action === "focusNone") Engine.focusMode = "none";
        else if (action === "focusWord") Engine.focusMode = "word";
        else if (action === "focusSentence") Engine.focusMode = "sentence";
        else if (action === "focusParagraph") Engine.focusMode = "paragraph";
        else if (action === "workWrite") Engine.selectWorkstation("write");
        else if (action === "workJournal") Engine.selectWorkstation("journal");
        else if (action === "workNovel") Engine.selectWorkstation("novel");
        else if (action === "syntaxPanel") Engine.syntaxPanelOpen = true;
        else if (action === "themeCustomizer") { /* overlay hook */ }
        else if (action === "export") { Engine.exportMarkdown(); }
        Engine.commandPaletteOpen = false;
    }

    ColumnLayout {
        anchors.centerIn: parent
        width: Math.min(parent.width - 64, 560)
        spacing: 0

        // --- search field ---
        Pane {
            Layout.fillWidth: true
            padding: 12
            background: Rectangle {
                color: "transparent"
                border.color: root.t.accent
                border.width: 1
                radius: 12
            }
            RowLayout {
                anchors.fill: parent
                spacing: 8
                Label {
                    text: "⌘"
                    color: root.t.muted
                    font { family: "Space Mono"; pointSize: 14 }
                }
                TextField {
                    id: searchField
                    Layout.fillWidth: true
                    placeholderText: "Type a command…"
                    text: root.query
                    onTextChanged: { root.query = text; }
                    color: root.t.text
                    font { family: "Space Mono"; pointSize: 13 }
                    background: Rectangle { color: "transparent" }
                    focus: true
                    // Navigation + run/escape live here so they reach the focused
                    // field (a sibling focus:true on root would steal nothing, but
                    // the field must own its keystrokes).
                    Keys.onPressed: (event) => {
                        if (event.key === Qt.Key_Down) {
                            if (matches.length) selected = (selected + 1) % matches.length;
                            event.accepted = true;
                        } else if (event.key === Qt.Key_Up) {
                            if (matches.length) selected = (selected - 1 + matches.length) % matches.length;
                            event.accepted = true;
                        } else if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter) {
                            if (matches.length) runAction(matches[selected].action);
                            event.accepted = true;
                        } else if (event.key === Qt.Key_Escape) {
                            Engine.commandPaletteOpen = false;
                            event.accepted = true;
                        }
                    }
                }
            }
        }

        // --- results list ---
        Pane {
            Layout.fillWidth: true
            Layout.preferredHeight: Math.min(parent.height * 0.6, 360)
            padding: 6
            background: Rectangle {
                color: "transparent"
                border.color: root.t.muted
                border.width: 1
                radius: 12
            }
            ListView {
                id: list
                anchors.fill: parent
                clip: true
                model: root.matches
                currentIndex: root.selected
                highlightMoveDuration: 0
                delegate: RowLayout {
                    width: list.width
                    spacing: 10
                    readonly property bool isSel: index === root.selected
                    Rectangle {
                        anchors.fill: parent
                        color: root.t.accent
                        opacity: isSel ? 0.12 : 0
                    }
                    Label {
                        text: modelData.name
                        color: root.t.text
                        font { family: "Space Mono"; pointSize: 12 }
                    }
                    Item { Layout.fillWidth: true }
                    Label {
                        text: modelData.shortcut
                        visible: modelData.shortcut.length > 0
                        color: root.t.muted
                        font { family: "Space Mono"; pointSize: 10 }
                    }
                    Label {
                        text: modelData.category
                        color: root.t.muted
                        font { family: "Space Mono"; pointSize: 10 }
                    }
                    MouseArea {
                        anchors.fill: parent
                        cursorShape: Qt.PointingHandCursor
                        hoverEnabled: true
                        onEntered: root.selected = index
                        onClicked: runAction(modelData.action)
                    }
                }
            }
        }
    }
}
