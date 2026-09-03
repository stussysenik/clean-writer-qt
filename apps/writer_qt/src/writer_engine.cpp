#include "writer_engine.h"

#include <QColor>

// The 12 syntax categories — order matches the original's highlight priority
// (urls checked first, then hashtags, numbers, then the NLP classes).
const QStringList WriterEngine::s_categories = {
    "urls", "hashtags", "numbers", "articles", "interjections", "prepositions",
    "conjunctions", "pronouns", "adverbs", "verbs", "adjectives", "nouns",
};

WriterEngine::WriterEngine(QObject *parent) : QObject(parent) {
    // Default: every category highlighted (mirrors the original's default
    // HighlightConfig where all 12 keys are true).
    for (const auto &cat : s_categories) m_highlightConfig[cat] = true;

    m_doc.text = R"("It is the time you have wasted for your rose that makes your rose so important." — The Little Prince)";
    m_content = QString::fromStdString(m_doc.text);

    m_journalDate = QDateTime::currentDateTime();
    buildCommands();

    rebuildThemes();
    recompute();
}

// ----------------------------------------------------------------------------
// Command palette model — static command catalog (mirrors the original's
// categorized commands). Each entry: {name, category, shortcut, action}.
// action is a string the CommandPalette routes to the engine.
// ----------------------------------------------------------------------------
void WriterEngine::buildCommands() {
    m_commands.clear();
    auto cmd = [this](const QString &name, const QString &cat,
                      const QString &shortcut, const QString &action) {
        QVariantMap m;
        m["name"] = name;
        m["category"] = cat;
        m["shortcut"] = shortcut;
        m["action"] = action;
        m_commands.append(m);
    };
    cmd("Toggle song mode", "Mode", "Ctrl+S", "song");
    cmd("Toggle read mode", "Mode", "Ctrl+R", "read");
    cmd("Toggle typewriter", "Mode", "Ctrl+T", "typewriter");
    cmd("Toggle code mode", "Mode", "Ctrl+E", "code");
    cmd("Toggle unstylized", "Mode", "Ctrl+U", "unstylized");
    cmd("Cycle focus mode", "Focus", "F2", "cycleFocus");
    cmd("Focus: none", "Focus", "", "focusNone");
    cmd("Focus: word", "Focus", "", "focusWord");
    cmd("Focus: sentence", "Focus", "", "focusSentence");
    cmd("Focus: paragraph", "Focus", "", "focusParagraph");
    cmd("Workstation: write", "Workstation", "Ctrl+1", "workWrite");
    cmd("Workstation: journal", "Workstation", "Ctrl+2", "workJournal");
    cmd("Workstation: novel", "Workstation", "Ctrl+3", "workNovel");
    cmd("Open syntax panel", "Panel", "Ctrl+J", "syntaxPanel");
    cmd("Open theme customizer", "Theme", "Ctrl+K", "themeCustomizer");
    cmd("Export markdown", "File", "Ctrl+Shift+E", "export");
    emit commandsChanged();
}

// ----------------------------------------------------------------------------
// Theme + color helpers
// ----------------------------------------------------------------------------
QString WriterEngine::colorHex(const writer::Rgb &c) const {
    return QString("#%1%2%3")
        .arg(c.r, 2, 16, QChar('0'))
        .arg(c.g, 2, 16, QChar('0'))
        .arg(c.b, 2, 16, QChar('0'));
}

QString WriterEngine::escapeHtml(const QString &s) const {
    QString out;
    out.reserve(s.size());
    for (const QChar &ch : s) {
        switch (ch.unicode()) {
            case '&': out += "&amp;"; break;
            case '<': out += "&lt;"; break;
            case '>': out += "&gt;"; break;
            case '"': out += "&quot;"; break;
            case '\'': out += "&#39;"; break;
            default: out += ch; break;
        }
    }
    return out;
}

// Map a closed-set TokenClass to its syntax category string (or "" if it has no
// highlightable category). Deterministic — exhaustive over the enum.
QString WriterEngine::categoryFor(writer::TokenClass c) const {
    switch (c) {
        case writer::TokenClass::Url:         return "urls";
        case writer::TokenClass::Hashtag:     return "hashtags";
        case writer::TokenClass::Number:      return "numbers";
        case writer::TokenClass::Determiner:  return "articles";
        case writer::TokenClass::Interjection:return "interjections";
        case writer::TokenClass::Preposition: return "prepositions";
        case writer::TokenClass::Conjunction: return "conjunctions";
        case writer::TokenClass::Pronoun:     return "pronouns";
        case writer::TokenClass::Adverb:      return "adverbs";
        case writer::TokenClass::Verb:        return "verbs";
        case writer::TokenClass::Adjective:   return "adjectives";
        case writer::TokenClass::Noun:        return "nouns";
        // Email folds into url; everything else is unhighlighted base text.
        case writer::TokenClass::Email:       return "urls";
        default: return "";
    }
}

bool WriterEngine::isHighlighted(writer::TokenClass c) const {
    QString cat = categoryFor(c);
    if (cat.isEmpty()) return false;
    return m_highlightConfig.value(cat, true).toBool();
}

// Look up the theme ink for a token class, falling back to base text color.
QString WriterEngine::inkColor(writer::TokenClass c) const {
    if (m_themeIndex < 0 || m_themeIndex >= static_cast<int>(m_themeCache.size()))
        return QString();
    const auto &ink = m_themeCache[m_themeIndex].ink;
    auto it = ink.find(c);
    const writer::Rgb &col = (it != ink.end()) ? it->second : m_themeCache[m_themeIndex].text;
    return colorHex(col);
}

// ----------------------------------------------------------------------------
// Theme table — emitted from engine data, one source of truth.
// ----------------------------------------------------------------------------
void WriterEngine::rebuildThemes() {
    m_themeCache = writer::all_themes();
    m_themes.clear();
    m_rhymeColors.clear();

    for (const auto &t : m_themeCache) {
        QVariantMap p;
        p["name"] = QString::fromStdString(t.name);
        p["bg"] = colorHex(t.bg);
        p["text"] = colorHex(t.text);
        p["muted"] = colorHex(t.muted);
        p["accent"] = colorHex(t.accent);
        p["selection"] = colorHex(t.selection);

        // Per-category ink as a sub-map so QML reads theme.ink.noun etc.
        QVariantMap inkMap;
        const std::vector<std::pair<QString, writer::TokenClass>> map = {
            {"noun", writer::TokenClass::Noun},
            {"verb", writer::TokenClass::Verb},
            {"adjective", writer::TokenClass::Adjective},
            {"adverb", writer::TokenClass::Adverb},
            {"pronoun", writer::TokenClass::Pronoun},
            {"preposition", writer::TokenClass::Preposition},
            {"conjunction", writer::TokenClass::Conjunction},
            {"interjection", writer::TokenClass::Interjection},
            {"article", writer::TokenClass::Determiner},
            {"url", writer::TokenClass::Url},
            {"number", writer::TokenClass::Number},
            {"hashtag", writer::TokenClass::Hashtag},
        };
        for (auto &[key, tc] : map) {
            auto it = t.ink.find(tc);
            inkMap[key] = colorHex(it != t.ink.end() ? it->second : t.text);
        }
        p["ink"] = inkMap;
        m_themes.append(p);
    }

    // Deterministic 8-color rhyme palette per theme (OKLCH-inspired warm ramp),
    // generated from each theme's accent so it stays harmonious. Mirrors the
    // original's per-theme rhymeColors without pulling in an OKLCH dependency.
    for (const auto &t : m_themeCache) {
        QVariantList palette;
        QColor base(t.accent.r, t.accent.g, t.accent.b);
        for (int i = 0; i < 8; ++i) {
            double hue = (base.hueF() + i * 0.12);
            if (hue > 1.0) hue -= 1.0;
            QColor c = QColor::fromHsvF(hue, 0.45, 0.72);
            palette.append(QString("#%1%2%3")
                .arg(c.red(), 2, 16, QChar('0'))
                .arg(c.green(), 2, 16, QChar('0'))
                .arg(c.blue(), 2, 16, QChar('0')));
        }
        m_rhymeColors.append(palette);
    }

    if (m_themeIndex >= 0 && m_themeIndex < m_themes.size())
        m_activeTheme = m_themes[m_themeIndex].toMap();

    emit themesChanged();
    emit rhymeColorsChanged();
    emit activeThemeChanged();
}

// ----------------------------------------------------------------------------
// Core: tokenize + classify -> colored HTML spans (the highlight backdrop).
// ----------------------------------------------------------------------------
QString WriterEngine::buildHighlightHtml() const {
    if (m_content.isEmpty()) return QString();

    // codeMode / unstylizedMode: render plain, no per-token coloring.
    if (m_codeMode || m_unstylizedMode) {
        return escapeHtml(m_content).replace("\n", "<br>");
    }

    std::string text = m_content.toStdString();
    auto toks = writer::analyze(text);

    QString html;
    html.reserve(m_content.size() * 2);

    for (const auto &t : toks) {
        if (t.cls == writer::TokenClass::Newline) {
            html += "<br>";
            continue;
        }
        QString esc = escapeHtml(QString::fromStdString(t.text));
        if (isHighlighted(t.cls)) {
            QString col = inkColor(t.cls);
            bool glow = (categoryFor(t.cls) == m_hoveredCategory);
            QString style = QString("color:%1;font-weight:700").arg(col);
            if (glow) style += QString(";text-shadow:0 0 8px %1,0 0 16px %180").arg(col).arg(col);
            html += QString("<span style=\"%1\">%2</span>").arg(style, esc);
        } else {
            html += esc;
        }
    }
    return html;
}

// ----------------------------------------------------------------------------
// Recompute all derived state.
// ----------------------------------------------------------------------------
void WriterEngine::recompute() {
    m_doc.text = m_content.toStdString();

    m_highlightHtml = buildHighlightHtml();
    emit highlightHtmlChanged();

    // stats
    auto s = writer::compute_stats(m_doc.text);
    QVariantMap sm;
    sm["words"] = static_cast<int>(s.words);
    sm["characters"] = static_cast<int>(s.characters);
    sm["characters_no_space"] = static_cast<int>(s.characters_no_space);
    sm["sentences"] = static_cast<int>(s.sentences);
    sm["paragraphs"] = static_cast<int>(s.paragraphs);
    sm["reading_minutes"] = s.reading_minutes;
    QVariantMap byClass;
    byClass["nouns"] = static_cast<int>(s.by_class[writer::TokenClass::Noun]);
    byClass["verbs"] = static_cast<int>(s.by_class[writer::TokenClass::Verb]);
    byClass["adjectives"] = static_cast<int>(s.by_class[writer::TokenClass::Adjective]);
    byClass["adverbs"] = static_cast<int>(s.by_class[writer::TokenClass::Adverb]);
    byClass["pronouns"] = static_cast<int>(s.by_class[writer::TokenClass::Pronoun]);
    byClass["urls"] = static_cast<int>(s.by_class[writer::TokenClass::Url]);
    byClass["numbers"] = static_cast<int>(s.by_class[writer::TokenClass::Number]);
    byClass["hashtags"] = static_cast<int>(s.by_class[writer::TokenClass::Hashtag]);
    sm["byClass"] = byClass;
    m_stats = sm;
    emit statsChanged();

    // song lines
    auto song = writer::analyze_song(m_doc.text);
    QVariantList lines;
    for (const auto &l : song.lines) {
        QVariantMap lm;
        lm["text"] = QString::fromStdString(l.text);
        lm["syllables"] = l.syllables;
        lm["rhymeGroup"] = l.rhyme_group;
        lines.append(lm);
    }
    m_songLines = lines;
    emit songLinesChanged();
}

// ----------------------------------------------------------------------------
// Mutators — each updates engine state, then recomputes derived properties.
// ----------------------------------------------------------------------------
void WriterEngine::setContent(const QString &v) {
    if (m_content == v) return;
    m_content = v;
    m_doc.text = v.toStdString();
    emit contentChanged();
    recompute();
}

void WriterEngine::setThemeIndex(int v) {
    if (m_themeIndex == v) return;
    m_themeIndex = v;
    if (v >= 0 && v < m_themes.size()) m_activeTheme = m_themes[v].toMap();
    emit themeIndexChanged();
    emit activeThemeChanged();
    recompute();
}

void WriterEngine::setMaxWidth(int v) { if (m_maxWidth != v) { m_maxWidth = v; emit maxWidthChanged(); } }
void WriterEngine::setFontFamily(const QString &v) { if (m_fontFamily != v) { m_fontFamily = v; emit fontFamilyChanged(); } }
void WriterEngine::setFontSize(qreal v) { if (!qFuzzyCompare(m_fontSize, v)) { m_fontSize = v; emit fontSizeChanged(); } }
void WriterEngine::setLineHeight(qreal v) { if (!qFuzzyCompare(m_lineHeight, v)) { m_lineHeight = v; emit lineHeightChanged(); } }
void WriterEngine::setLetterSpacing(qreal v) { if (!qFuzzyCompare(m_letterSpacing, v)) { m_letterSpacing = v; emit letterSpacingChanged(); } }

void WriterEngine::setSongMode(bool v) { if (m_songMode != v) { m_songMode = v; emit songModeChanged(); } }
void WriterEngine::setReadMode(bool v) { if (m_readMode != v) { m_readMode = v; emit readModeChanged(); } }
void WriterEngine::setTypewriterMode(bool v) { if (m_typewriterMode != v) { m_typewriterMode = v; emit typewriterModeChanged(); } }
void WriterEngine::setCodeMode(bool v) { if (m_codeMode != v) { m_codeMode = v; emit codeModeChanged(); recompute(); } }
void WriterEngine::setUnstylizedMode(bool v) { if (m_unstylizedMode != v) { m_unstylizedMode = v; emit unstylizedModeChanged(); recompute(); } }
void WriterEngine::setIsMobile(bool v) { if (m_isMobile != v) { m_isMobile = v; emit isMobileChanged(); } }

void WriterEngine::setHighlightConfig(const QVariantMap &v) {
    m_highlightConfig = v;
    emit highlightConfigChanged();
    recompute();
}

void WriterEngine::setHoveredCategory(const QString &v) {
    if (m_hoveredCategory == v) return;
    m_hoveredCategory = v;
    emit hoveredCategoryChanged();
    recompute();
}

void WriterEngine::toggleCategory(const QString &category) {
    QVariantMap cfg = m_highlightConfig;
    cfg[category] = !cfg.value(category, true).toBool();
    setHighlightConfig(cfg);
}

void WriterEngine::selectTheme(int index) { setThemeIndex(index); }

// ----------------------------------------------------------------------------
// Workstation + view modes (drive the Ribbon / Toolbar / panels).
// ----------------------------------------------------------------------------
void WriterEngine::setViewMode(const QString &v) {
    if (m_viewMode == v) return;
    m_viewMode = v;
    emit viewModeChanged();
}

void WriterEngine::setWorkstationMode(const QString &v) {
    if (m_workstationMode == v) return;
    m_workstationMode = v;
    emit workstationModeChanged();
    // novelMode / journalMode are computed from workstationMode — re-emit so
    // QML bindings on those re-evaluate.
    emit novelModeChanged();
    emit journalModeChanged();
}

void WriterEngine::setFocusMode(const QString &v) {
    if (m_focusMode == v) return;
    m_focusMode = v;
    emit focusModeChanged();
}

void WriterEngine::setSyntaxPanelOpen(bool v) {
    if (m_syntaxPanelOpen == v) return;
    m_syntaxPanelOpen = v;
    emit syntaxPanelOpenChanged();
}

void WriterEngine::setCommandPaletteOpen(bool v) {
    if (m_commandPaletteOpen == v) return;
    m_commandPaletteOpen = v;
    emit commandPaletteOpenChanged();
}

void WriterEngine::setJournalDate(const QDateTime &v) {
    if (m_journalDate == v) return;
    m_journalDate = v;
    emit journalDateChanged();
}

// Cycle none -> word -> sentence -> paragraph -> none. Mirrors the original's
// focus-mode cycling in the Toolbar.
void WriterEngine::cycleFocusMode() {
    if (m_focusMode == "none") setFocusMode("word");
    else if (m_focusMode == "word") setFocusMode("sentence");
    else if (m_focusMode == "sentence") setFocusMode("paragraph");
    else setFocusMode("none");
}

// Select a workstation and keep the derived novelMode/journalMode in lockstep.
void WriterEngine::selectWorkstation(const QString &mode) { setWorkstationMode(mode); }
