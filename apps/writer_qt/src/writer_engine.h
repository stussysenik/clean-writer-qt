// WriterEngine — the C++ engine (src/kernel/muse/writer.h) wrapped as a QML
// singleton. The engine is the single source of truth; this class is a thin
// seam that exposes its analysis as Qt properties so QML can render it.
//
// What this owns: the Document + current Theme + view state.
// What QML owns: all presentation. QML never authors analysis — it reads the
// computed `highlightHtml`, `stats`, `song` properties and renders them.
//
// TokenClass -> syntax category mapping (matches the original's 12 categories):
//   Noun/Pronoun/Verb/Adjective/Adverb/Preposition/Conjunction/Interjection
//   Determiner -> "article", Url/Email -> "url", Number, Hashtag
//   Other/Space/Punctuation/Newline -> no highlight (rendered in base text color)

#ifndef WRITER_ENGINE_H
#define WRITER_ENGINE_H

#include <QDateTime>
#include <QObject>
#include <QString>
#include <QVariant>
#include <QVariantList>
#include <QVariantMap>
#include <muse/writer.h>

class WriterEngine : public QObject {
    Q_OBJECT

    // --- document + view state ---
    Q_PROPERTY(QString content READ content WRITE setContent NOTIFY contentChanged)
    Q_PROPERTY(int themeIndex READ themeIndex WRITE setThemeIndex NOTIFY themeIndexChanged)
    Q_PROPERTY(int maxWidth READ maxWidth WRITE setMaxWidth NOTIFY maxWidthChanged)
    Q_PROPERTY(QString fontFamily READ fontFamily WRITE setFontFamily NOTIFY fontFamilyChanged)
    Q_PROPERTY(qreal fontSize READ fontSize WRITE setFontSize NOTIFY fontSizeChanged)
    Q_PROPERTY(qreal lineHeight READ lineHeight WRITE setLineHeight NOTIFY lineHeightChanged)
    Q_PROPERTY(qreal letterSpacing READ letterSpacing WRITE setLetterSpacing NOTIFY letterSpacingChanged)

    // --- modes ---
    Q_PROPERTY(bool songMode READ songMode WRITE setSongMode NOTIFY songModeChanged)
    Q_PROPERTY(bool readMode READ readMode WRITE setReadMode NOTIFY readModeChanged)
    Q_PROPERTY(bool typewriterMode READ typewriterMode WRITE setTypewriterMode NOTIFY typewriterModeChanged)
    Q_PROPERTY(bool codeMode READ codeMode WRITE setCodeMode NOTIFY codeModeChanged)
    Q_PROPERTY(bool unstylizedMode READ unstylizedMode WRITE setUnstylizedMode NOTIFY unstylizedModeChanged)

    // --- workstation + view modes (drive the Ribbon / Toolbar / panel) ---
    Q_PROPERTY(QString viewMode READ viewMode WRITE setViewMode NOTIFY viewModeChanged)
    Q_PROPERTY(QString workstationMode READ workstationMode WRITE setWorkstationMode NOTIFY workstationModeChanged)
    Q_PROPERTY(QString focusMode READ focusMode WRITE setFocusMode NOTIFY focusModeChanged)
    Q_PROPERTY(bool novelMode READ novelMode NOTIFY novelModeChanged)
    Q_PROPERTY(bool journalMode READ journalMode NOTIFY journalModeChanged)

    // --- responsive ---
    Q_PROPERTY(bool isMobile READ isMobile WRITE setIsMobile NOTIFY isMobileChanged)

    // --- panels + command palette ---
    Q_PROPERTY(bool syntaxPanelOpen READ syntaxPanelOpen WRITE setSyntaxPanelOpen NOTIFY syntaxPanelOpenChanged)
    Q_PROPERTY(bool commandPaletteOpen READ commandPaletteOpen WRITE setCommandPaletteOpen NOTIFY commandPaletteOpenChanged)
    Q_PROPERTY(QVariantList commands READ commands NOTIFY commandsChanged)

    // --- journal (shared date state for header + calendar) ---
    Q_PROPERTY(QDateTime journalDate READ journalDate WRITE setJournalDate NOTIFY journalDateChanged)

    // --- per-category highlight toggles (12 keys, all default true) ---
    Q_PROPERTY(QVariantMap highlightConfig READ highlightConfig WRITE setHighlightConfig NOTIFY highlightConfigChanged)
    Q_PROPERTY(QString hoveredCategory READ hoveredCategory WRITE setHoveredCategory NOTIFY hoveredCategoryChanged)

    // --- computed: pure functions of the above ---
    Q_PROPERTY(QString highlightHtml READ highlightHtml NOTIFY highlightHtmlChanged)
    Q_PROPERTY(QVariantMap stats READ stats NOTIFY statsChanged)
    Q_PROPERTY(QVariantList themes READ themes NOTIFY themesChanged)
    Q_PROPERTY(QVariantList rhymeColors READ rhymeColors NOTIFY rhymeColorsChanged)
    Q_PROPERTY(QVariantList songLines READ songLines NOTIFY songLinesChanged)
    Q_PROPERTY(QVariantMap activeTheme READ activeTheme NOTIFY activeThemeChanged)

public:
    explicit WriterEngine(QObject *parent = nullptr);
    ~WriterEngine() override = default;

    // --- accessors ---
    QString content() const { return m_content; }
    int themeIndex() const { return m_themeIndex; }
    int maxWidth() const { return m_maxWidth; }
    QString fontFamily() const { return m_fontFamily; }
    qreal fontSize() const { return m_fontSize; }
    qreal lineHeight() const { return m_lineHeight; }
    qreal letterSpacing() const { return m_letterSpacing; }

    bool songMode() const { return m_songMode; }
    bool readMode() const { return m_readMode; }
    bool typewriterMode() const { return m_typewriterMode; }
    bool codeMode() const { return m_codeMode; }
    bool unstylizedMode() const { return m_unstylizedMode; }
    bool isMobile() const { return m_isMobile; }

    QString viewMode() const { return m_viewMode; }
    QString workstationMode() const { return m_workstationMode; }
    QString focusMode() const { return m_focusMode; }
    bool novelMode() const { return m_workstationMode == "novel"; }
    bool journalMode() const { return m_workstationMode == "journal"; }
    bool syntaxPanelOpen() const { return m_syntaxPanelOpen; }
    bool commandPaletteOpen() const { return m_commandPaletteOpen; }
    QVariantList commands() const { return m_commands; }

    QDateTime journalDate() const { return m_journalDate; }

    QVariantMap highlightConfig() const { return m_highlightConfig; }
    QString hoveredCategory() const { return m_hoveredCategory; }

    QString highlightHtml() const { return m_highlightHtml; }
    QVariantMap stats() const { return m_stats; }
    QVariantList themes() const { return m_themes; }
    QVariantList rhymeColors() const { return m_rhymeColors; }
    QVariantList songLines() const { return m_songLines; }
    QVariantMap activeTheme() const { return m_activeTheme; }

    // --- mutators (QML calls these) ---
    void setContent(const QString &v);
    void setThemeIndex(int v);
    void setMaxWidth(int v);
    void setFontFamily(const QString &v);
    void setFontSize(qreal v);
    void setLineHeight(qreal v);
    void setLetterSpacing(qreal v);

    void setSongMode(bool v);
    void setReadMode(bool v);
    void setTypewriterMode(bool v);
    void setCodeMode(bool v);
    void setUnstylizedMode(bool v);
    void setIsMobile(bool v);

    void setHighlightConfig(const QVariantMap &v);
    void setHoveredCategory(const QString &v);
    void setViewMode(const QString &v);
    void setWorkstationMode(const QString &v);
    void setFocusMode(const QString &v);
    void setSyntaxPanelOpen(bool v);
    void setCommandPaletteOpen(bool v);
    void setJournalDate(const QDateTime &v);

    Q_INVOKABLE void toggleCategory(const QString &category);
    Q_INVOKABLE void selectTheme(int index);
    Q_INVOKABLE void cycleFocusMode();
    Q_INVOKABLE void selectWorkstation(const QString &mode);
    Q_INVOKABLE QString exportMarkdown() const { return m_content; }

signals:
    void contentChanged();
    void themeIndexChanged();
    void maxWidthChanged();
    void fontFamilyChanged();
    void fontSizeChanged();
    void lineHeightChanged();
    void letterSpacingChanged();
    void songModeChanged();
    void readModeChanged();
    void typewriterModeChanged();
    void codeModeChanged();
    void unstylizedModeChanged();
    void isMobileChanged();
    void highlightConfigChanged();
    void hoveredCategoryChanged();
    void highlightHtmlChanged();
    void statsChanged();
    void themesChanged();
    void rhymeColorsChanged();
    void songLinesChanged();
    void activeThemeChanged();
    void viewModeChanged();
    void workstationModeChanged();
    void focusModeChanged();
    void novelModeChanged();
    void journalModeChanged();
    void syntaxPanelOpenChanged();
    void commandPaletteOpenChanged();
    void commandsChanged();
    void journalDateChanged();

private:
    // The 12 syntax categories, in original priority order (urls first).
    static const QStringList s_categories;

    void rebuildThemes();
    void recompute();
    void buildCommands();
    QString buildHighlightHtml() const;
    QString colorHex(const writer::Rgb &c) const;
    QString escapeHtml(const QString &s) const;
    QString categoryFor(writer::TokenClass c) const;
    bool isHighlighted(writer::TokenClass c) const;
    QString inkColor(writer::TokenClass c) const;

    // engine state
    writer::Document m_doc;
    QString m_content;
    int m_themeIndex = 0;
    int m_maxWidth = 800;
    QString m_fontFamily = "Courier Prime";
    qreal m_fontSize = 19.0;
    qreal m_lineHeight = 1.625;
    qreal m_letterSpacing = 0.0;

    bool m_songMode = false;
    bool m_readMode = false;
    bool m_typewriterMode = false;
    bool m_codeMode = false;
    bool m_unstylizedMode = false;
    bool m_isMobile = false;

    QString m_viewMode = "write";          // "write" | "preview"
    QString m_workstationMode = "write";   // "write" | "journal" | "novel"
    QString m_focusMode = "none";          // "none" | "word" | "sentence" | "paragraph"
    bool m_syntaxPanelOpen = false;
    bool m_commandPaletteOpen = false;
    QVariantList m_commands;
    QDateTime m_journalDate;

    QVariantMap m_highlightConfig;
    QString m_hoveredCategory;

    // computed cache
    QString m_highlightHtml;
    QVariantMap m_stats;
    QVariantList m_themes;
    QVariantList m_rhymeColors;
    QVariantList m_songLines;
    QVariantMap m_activeTheme;
    std::vector<writer::Theme> m_themeCache;
};

#endif // WRITER_ENGINE_H
