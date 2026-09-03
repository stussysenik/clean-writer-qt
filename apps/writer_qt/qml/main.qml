// Clean Writer — root window.
//
// Composition mirrors the original App.tsx: a full-viewport surface with a
// left Ribbon rail, the editor centered in a max-width measure, a top bar, a
// floating syntax panel, and a bottom toolbar. All state lives on the Engine
// singleton; this file is pure composition + responsive layout.
//
// Layout: the Window owns the top bar (header) and bottom toolbar (footer);
// the content area between them holds the Ribbon + Editor. Floating panels and
// modal overlays (syntax panel, command palette, journal) layer on top.

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import CleanWriter
import "components"

Window {
    id: root
    visible: true
    width: 1280
    height: 800
    title: "Clean Writer"
    color: Engine.activeTheme.bg

    // --- Responsive breakpoints (match the original: 768 tablet, 1024 desktop) ---
    readonly property bool isMobile: width < 768
    readonly property bool isTablet: width >= 768 && width < 1024
    readonly property bool isDesktop: width >= 1024

    // Keep the engine's mobile flag in lockstep for bottom-padding logic.
    onIsMobileChanged: Engine.isMobile = isMobile

    // Editor measure: symmetric ribbon-safe gutter each side (34px), capped by
    // maxWidth. Mirrors original: width = calc(100% - 2*gutter), maxWidth.
    readonly property real gutter: 34
    readonly property real editorMaxWidth: isMobile ? 700 : 800

    // Design tokens driven by the active theme (CSS-var equivalent).
    property var t: Engine.activeTheme
    Connections {
        target: Engine
        function onActiveThemeChanged() { root.t = Engine.activeTheme }
    }

    // --- Top bar (header) — theme swatches + mode toggles. Hidden in read mode. ---
    header: ToolBar {
        visible: !Engine.readMode
        background: Rectangle { color: "transparent" }
        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 16
            anchors.rightMargin: 16
            Label {
                text: "clean writer"
                color: root.t.text
                font { family: "Space Mono"; pointSize: 15; weight: Font.DemiBold }
                Layout.alignment: Qt.AlignVCenter
            }
            Label {
                text: "distraction-free"
                color: root.t.muted
                font { family: "Space Mono"; pointSize: 9 }
                Layout.alignment: Qt.AlignVCenter
            }
            Item { Layout.fillWidth: true }
            ThemeSwatches {}
            Item { Layout.preferredWidth: 12 }
            Button {
                text: "Rhyme"
                checked: Engine.songMode
                onClicked: Engine.songMode = !Engine.songMode
                background: Rectangle {
                    radius: 999
                    color: parent.checked ? root.t.accent : "transparent"
                    border.color: parent.checked ? root.t.accent : root.t.muted
                    border.width: 1
                }
                contentItem: Text {
                    text: parent.text
                    color: parent.checked ? root.t.bg : root.t.muted
                    font { family: "Space Mono"; pointSize: 11 }
                    horizontalAlignment: Text.AlignCenter
                }
            }
            Button {
                text: "Read"
                checked: Engine.readMode
                onClicked: Engine.readMode = !Engine.readMode
                background: Rectangle {
                    radius: 999
                    color: parent.checked ? root.t.accent : "transparent"
                    border.color: parent.checked ? root.t.accent : root.t.muted
                    border.width: 1
                }
                contentItem: Text {
                    text: parent.text
                    color: parent.checked ? root.t.bg : root.t.muted
                    font { family: "Space Mono"; pointSize: 11 }
                    horizontalAlignment: Text.AlignCenter
                }
            }
        }
    }

    // --- Bottom toolbar (footer). Hidden in read mode. ---
    footer: ToolBar {
        visible: !Engine.readMode
        background: Rectangle { color: "transparent" }
        Toolbar {}
    }

    // --- Content area: Editor fills it; Ribbon floats on top of the left edge
    // (opaque, higher z) so it covers the editor's gutter instead of shifting it. ---
    Editor {
        anchors.fill: parent
        anchors.topMargin: 80   // clears the top bar (mirrors original pt-[80px])
        z: 1
    }

    Ribbon {
        anchors.left: parent.left
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        visible: !Engine.readMode && !isMobile
        z: 2
    }

    // --- Right: floating syntax panel ---
    SyntaxPanel {
        visible: Engine.syntaxPanelOpen && !Engine.readMode
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        anchors.margins: 16
        width: 280
        z: 2
    }

    // --- Modal overlays (Phase 3) ---
    CommandPalette {
        anchors.fill: parent
        visible: Engine.commandPaletteOpen
        z: 10
    }

    Journal {
        anchors.fill: parent
        visible: Engine.journalMode
        z: 5
    }
}
