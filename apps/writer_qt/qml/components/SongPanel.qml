// SongPanel — syllable + rhyme analysis overlay (right side).
//
// Mirrors the original's #song panel: one row per line showing syllable count,
// a rhyme-group letter, and the line text. Rhyme groups share a letter (A, B,
// C…); unrhymed lines show a middle dot. Data comes from Engine.songLines.

import QtQuick
import QtQuick.Layouts
import CleanWriter

Pane {
    id: root
    padding: 14
    background: Rectangle {
        color: Engine.activeTheme.bg
        border.color: Engine.activeTheme.muted
        border.width: 1
        radius: 12
        // subtle shadow + translucent wash, no glassmorphism.
        opacity: 0.96
    }

    property var t: Engine.activeTheme
    Connections {
        target: Engine
        function onActiveThemeChanged() { root.t = Engine.activeTheme }
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 8

        Label {
            text: "Syllables & rhyme"
            color: root.t.muted
            font { family: "Space Mono"; pointSize: 10; weight: Font.Bold }
            Layout.alignment: Qt.AlignLeft
        }

        ListView {
            id: lineList
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 2
            clip: true
            model: Engine.songLines
            delegate: RowLayout {
                spacing: 8
                width: lineList.width
                property var groupLabels: ({})
                Label {
                    text: modelData.syllables || ""
                    color: root.t.accent
                    font { family: "Space Mono"; pointSize: 12 }
                    horizontalAlignment: Text.AlignRight
                    Layout.preferredWidth: 22
                }
                Label {
                    // Assign a stable letter per rhyme group (A, B, C…).
                    text: {
                        if (modelData.rhymeGroup < 0) return "·";
                        var labels = root._groupLabels || (root._groupLabels = {});
                        if (labels[modelData.rhymeGroup] === undefined) {
                            labels[modelData.rhymeGroup] = String.fromCharCode(65 + Object.keys(labels).length);
                        }
                        return labels[modelData.rhymeGroup];
                    }
                    color: root.t.muted
                    font { family: "Space Mono"; pointSize: 12; weight: Font.Bold }
                    Layout.preferredWidth: 14
                }
                Label {
                    text: modelData.text
                    color: root.t.text
                    font { family: "Space Mono"; pointSize: 12 }
                    wrapMode: Text.Wrap
                    Layout.fillWidth: true
                }
            }
        }
    }
}
