// Editor — the syntax-highlighting writing surface.
//
// Faithful port of the original Typewriter: a transparent TextArea (the input
// + caret layer) stacked over a Text "backdrop" that renders the engine's
// per-token colored HTML. Both layers share identical font metrics so the
// colored text sits exactly under the caret. Responsive width with a symmetric
// ribbon-safe gutter; empty-state placeholder; block caret; song panel overlay.

import QtQuick
import QtQuick.Controls
import CleanWriter

Pane {
    id: root
    padding: 0
    background: Rectangle { color: "transparent" }

    // Mirror the engine's active theme as local property bindings.
    property var t: Engine.activeTheme
    Connections {
        target: Engine
        function onActiveThemeChanged() { root.t = Engine.activeTheme }
    }

    // Responsive horizontal padding: 24% on desktop (original), 8% under 820px.
    readonly property real hPad: isMobile ? width * 0.08 : width * 0.24
    readonly property bool isMobile: root.width < 820

    // Read mode: show rendered markdown preview instead of the editor.
    readonly property bool readMode: Engine.readMode

    // --- Read-mode markdown preview (mirrors original renderRead) ---
    ScrollView {
        id: readView
        anchors.fill: parent
        visible: readMode
        leftPadding: hPad
        rightPadding: hPad
        topPadding: 48
        bottomPadding: 120
        clip: true
        ScrollBar.horizontal.policy: ScrollBar.AlwaysOff

        Label {
            width: readView.width - readView.leftPadding - readView.rightPadding
            wrapMode: Text.Wrap
            text: Engine.content
            color: root.t.text
            font { family: Engine.fontFamily; pointSize: Engine.fontSize }
            lineHeight: Engine.lineHeight
        }
    }

    // --- Write mode: layered textarea + highlight backdrop ---
    Item {
        id: editorClip
        anchors.fill: parent
        visible: !readMode
        clip: true

        // Centered measure: width = calc(100% - 2*gutter), maxWidth cap.
        readonly property real measureWidth: Math.min(root.width - gutter * 2, editorMaxWidth)
        readonly property real gutter: 34
        readonly property real editorMaxWidth: root.isMobile ? 700 : 800
        readonly property bool codeMode: Engine.codeMode

        Item {
            width: editorClip.measureWidth
            height: parent.height
            anchors.horizontalCenter: parent.horizontalCenter

            // Backdrop (Visual Layer) — renders the engine's colored HTML.
            Flickable {
                id: backdrop
                anchors.fill: parent
                contentWidth: layer.width
                contentHeight: layer.height
                boundsMovement: Flickable.StopAtBounds
                interactive: false  // scroll is driven by the textarea
                clip: true
                topPadding: 48
                leftPadding: 0
                rightPadding: 0
                bottomPadding: isMobile ? parent.height * 0.5 : 120

                Text {
                    id: layer
                    width: backdrop.width
                    text: Engine.highlightHtml
                    textFormat: Text.RichText
                    wrapMode: Text.Wrap
                    color: root.t.text
                    font {
                        family: codeMode ? "ui-monospace, SF Mono, Menlo, monospace" : Engine.fontFamily
                        pointSize: Engine.fontSize
                    }
                    lineHeight: Engine.lineHeight
                    textDirection: Qt.LeftToRight

                    // Empty-state placeholder — sits where the caret blinks.
                    Text {
                        visible: Engine.content.length === 0
                        text: "Type here…"
                        color: root.t.text
                        opacity: 0.32
                        font { family: Engine.fontFamily; pointSize: Engine.fontSize }
                    }
                }
            }

            // Actual Input (Logic Layer) — transparent text, visible caret.
            TextArea {
                id: textarea
                anchors.fill: parent
                background: Rectangle { color: "transparent" }
                color: "transparent"
                selectionColor: root.t.selection
                selectedTextColor: root.t.text
                placeholderText: ""
                text: Engine.content
                font {
                    family: codeMode ? "ui-monospace, SF Mono, Menlo, monospace" : Engine.fontFamily
                    pointSize: Engine.fontSize
                }
                lineHeight: Engine.lineHeight
                wrapMode: TextArea.Wrap
                selectByMouse: true
                persistentSelection: true
                topPadding: 48
                bottomPadding: isMobile ? parent.height * 0.5 : 120
                leftPadding: 0
                rightPadding: 0

                // Block caret at the insertion point.
                cursorDelegate: Rectangle {
                    width: 2
                    color: Engine.content.length === 0 ? root.t.accent : root.t.accent
                    visible: textarea.activeFocus
                }

                onTextChanged: { Engine.content = text; }
                onCursorPositionChanged: { backdrop.contentY = textarea.contentY; }

                // Keep the backdrop scrolled in lockstep with the textarea.
                onContentYChanged: { backdrop.contentY = contentY; }
                onContentXChanged: { backdrop.contentX = contentX; }

                // Typewriter mode: block backspace / left / up.
                Keys.onPressed: (event) => {
                    if (Engine.typewriterMode) {
                        if (event.key === Qt.Key_Backspace || event.key === Qt.Key_Delete) {
                            event.accepted = true; return;
                        }
                        if (event.key === Qt.Key_Left || event.key === Qt.Key_Up) {
                            event.accepted = true; return;
                        }
                    }
                    if (event.key === Qt.Key_Tab) {
                        // insert tab, don't focus-next
                        event.accepted = true;
                        insert(cursorPosition, "    ");
                    }
                }
            }
        }
    }

    // Song panel overlay (right side) — visible in song mode.
    SongPanel {
        visible: Engine.songMode
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.margins: 16
        width: 240
        height: Math.min(parent.height * 0.7, parent.height - 160)
    }
}
