// Clean Writer — the writing engine. The single source of truth.
//
// This engine OWNS every key character and every analysis. UI targets are pure
// functions of engine state — they transpile what this file defines, never
// author it. Laws:
//   - Closed enums ONLY (TokenClass, ThemeId). Exhaustive switches everywhere;
//     the compiler is the gate. An unhandled class is a compile error.
//   - Analysis is a pure function of (Document, Theme). Same input -> same
//     output on every target. No wall clock, no global state.
//   - UTF-8 throughout; grapheme-aware where the caret and word count care.
//   - Zero UI deps: this header is buildable into web, Slint, or a test harness.
#ifndef MUSE_WRITER_H
#define MUSE_WRITER_H

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <map>
#include <regex>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace writer {

// ---------------------------------------------------------------------------
// Color — the engine's own (foundational, no scene-graph dependency).
// ---------------------------------------------------------------------------
struct Rgb {
    uint8_t r = 0, g = 0, b = 0, a = 255;
    bool operator==(const Rgb& o) const {
        return r == o.r && g == o.g && b == o.b && a == o.a;
    }
    bool operator!=(const Rgb& o) const { return !(*this == o); }
};

// ---------------------------------------------------------------------------
// TokenClass — closed enum. Word classes + regex-detected categories +
// structural kinds. Every switch over this set SHALL be exhaustive.
// ---------------------------------------------------------------------------
enum class TokenClass : uint8_t {
    // lexical word classes
    Noun, Verb, Adjective, Adverb,
    Pronoun, Preposition, Conjunction, Interjection, Determiner, Other,
    // regex-detected (deterministic, checked before the lexicon)
    Url, Number, Hashtag, Email,
    // structural
    Space, Punctuation, Newline,
};

// Exhaustive: human label for a class. Surface strings are noun/value/command.
inline const char* class_label(TokenClass c) {
    switch (c) {
        case TokenClass::Noun:        return "noun";
        case TokenClass::Verb:        return "verb";
        case TokenClass::Adjective:   return "adjective";
        case TokenClass::Adverb:      return "adverb";
        case TokenClass::Pronoun:     return "pronoun";
        case TokenClass::Preposition: return "preposition";
        case TokenClass::Conjunction: return "conjunction";
        case TokenClass::Interjection:return "interjection";
        case TokenClass::Determiner:  return "determiner";
        case TokenClass::Other:       return "other";
        case TokenClass::Url:         return "url";
        case TokenClass::Number:      return "number";
        case TokenClass::Hashtag:     return "hashtag";
        case TokenClass::Email:       return "email";
        case TokenClass::Space:       return "space";
        case TokenClass::Punctuation: return "punctuation";
        case TokenClass::Newline:     return "newline";
    }
    return "other"; // unreachable — exhaustive
}

// Is this class a "word" for word-count purposes?
inline bool is_word(TokenClass c) {
    switch (c) {
        case TokenClass::Noun: case TokenClass::Verb: case TokenClass::Adjective:
        case TokenClass::Adverb: case TokenClass::Pronoun: case TokenClass::Preposition:
        case TokenClass::Conjunction: case TokenClass::Interjection:
        case TokenClass::Determiner: case TokenClass::Other:
        case TokenClass::Url: case TokenClass::Number:
        case TokenClass::Hashtag: case TokenClass::Email:
            return true;
        case TokenClass::Space: case TokenClass::Punctuation: case TokenClass::Newline:
            return false;
    }
    return false; // unreachable — exhaustive
}

// ---------------------------------------------------------------------------
// Token — an analyzed slice of the document. Identity by (start, end).
// ---------------------------------------------------------------------------
struct Token {
    std::string text;      // the literal substring
    TokenClass cls;        // exhaustive class
    size_t start = 0;      // byte offset in document text
    size_t end = 0;        // byte offset (exclusive)
};

// ---------------------------------------------------------------------------
// ThemeId — closed enum of the 9 palettes. Exhaustive switches apply.
// ---------------------------------------------------------------------------
enum class ThemeId : uint8_t {
    Classic, Blueprint, Midnight, Paper, Sepia, Terminal, Ocean, Forest, Flexoki,
};

inline const char* theme_name(ThemeId t) {
    switch (t) {
        case ThemeId::Classic:   return "Classic";
        case ThemeId::Blueprint: return "Blueprint";
        case ThemeId::Midnight:  return "Midnight";
        case ThemeId::Paper:     return "Paper";
        case ThemeId::Sepia:     return "Sepia";
        case ThemeId::Terminal:  return "Terminal";
        case ThemeId::Ocean:     return "Ocean";
        case ThemeId::Forest:    return "Forest";
        case ThemeId::Flexoki:   return "Flexoki";
    }
    return "Classic"; // unreachable
}

// ---------------------------------------------------------------------------
// Theme — a palette: surfaces + per-class ink. A Theme is data, not code.
// ---------------------------------------------------------------------------
struct Theme {
    ThemeId id;
    std::string name;
    Rgb bg;          // page background
    Rgb text;        // base text
    Rgb muted;       // secondary text (stats, labels)
    Rgb accent;      // cursor, highlights, interactive
    Rgb selection;   // selection fill
    std::map<TokenClass, Rgb> ink; // per-class syntax color
};

// ---------------------------------------------------------------------------
// Stats — pure function output of a document analysis.
// ---------------------------------------------------------------------------
struct Stats {
    size_t characters = 0;        // all chars
    size_t characters_no_space = 0;
    size_t words = 0;
    size_t sentences = 0;
    size_t paragraphs = 0;
    int    reading_minutes = 0;   // ceil at wpm
    std::map<TokenClass, size_t> by_class;
};

// ---------------------------------------------------------------------------
// Song analysis — syllables + rhyme groups + per-line density.
// ---------------------------------------------------------------------------
struct SongLine {
    std::string text;
    size_t start_byte = 0;
    int syllables = 0;
    int rhyme_group = -1;   // -1 = unrhymed; else shared id with its partners
};

struct Song {
    std::vector<SongLine> lines;
    int groups = 0;         // distinct rhyme groups found
};

// ---------------------------------------------------------------------------
// Markdown structure detection — line-level roles.
// ---------------------------------------------------------------------------
enum class MdRole : uint8_t {
    Blank, Text, Heading1, Heading2, Heading3, Heading4,
    TodoOpen, TodoChecked, CodeFence, Quote, ListItem, Rule, BoldItalic,
};

struct MdLine {
    std::string text;
    size_t start_byte = 0;
    MdRole role = MdRole::Text;
};

// ---------------------------------------------------------------------------
// Document — the model. Text + caret + behavior flags + theme. Immutable-ish:
// editing returns analysis of the resulting text rather than mutating hidden
// state. typewriter = forward-only (backspace disabled).
// ---------------------------------------------------------------------------
struct Document {
    std::string text;
    size_t caret = 0;          // byte offset
    bool typewriter = false;   // forward-only mode
    bool song_mode = false;    // show song analysis
    ThemeId theme = ThemeId::Classic;

    // UTF-8 aware: clamp caret to a codepoint boundary.
    void set_caret(size_t pos) {
        caret = pos > text.size() ? text.size() : pos;
        caret = prev_char_start(text, caret);
    }

    // Snap a byte offset to a valid codepoint boundary at or before `pos`.
    // A boundary is valid at 0, at size(), or wherever s[pos] is NOT a
    // continuation byte (10xxxxxx). If s[pos] is a continuation byte, walk
    // back to that codepoint's lead byte.
    static size_t prev_char_start(const std::string& s, size_t pos) {
        if (pos == 0) return 0;
        if (pos >= s.size()) return s.size();
        size_t i = pos;
        while (i > 0 && (static_cast<uint8_t>(s[i]) & 0xC0) == 0x80) --i;
        return i;
    }
};

// ===========================================================================
// ANALYSIS — pure functions. The whole product reduces to these.
// ===========================================================================

// --- UTF-8 codepoint decode (used by tokenize/caret) ----------------------
inline size_t utf8_len(unsigned char lead) {
    if (lead < 0x80) return 1;
    if ((lead & 0xE0) == 0xC0) return 2;
    if ((lead & 0xF0) == 0xE0) return 3;
    if ((lead & 0xF8) == 0xF0) return 4;
    return 1; // invalid lead -> treat as single byte
}

// Grapheme run of ASCII whitespace starting at i; returns count of bytes.
inline size_t run_ws(const std::string& s, size_t i) {
    size_t n = 0;
    while (i + n < s.size() && std::isspace(static_cast<unsigned char>(s[i + n]))
           && (static_cast<uint8_t>(s[i + n]) & 0xC0) != 0x80) {
        if (s[i + n] == '\n' && n > 0) break; // newline ends a space run
        ++n;
    }
    return n;
}

// Is byte at i a newline?
inline bool is_newline(const std::string& s, size_t i) {
    return i < s.size() && (s[i] == '\n' || s[i] == '\r');
}

// --- Tokenizer -------------------------------------------------------------
// Structural pass: splits into space / newline / word-or-punct runs. The
// word runs are then classified. Deterministic, O(n).
inline std::vector<Token> tokenize(const std::string& text) {
    std::vector<Token> out;
    size_t i = 0;
    while (i < text.size()) {
        // newline (normalize CRLF)
        if (text[i] == '\r') {
            size_t n = (i + 1 < text.size() && text[i + 1] == '\n') ? 2 : 1;
            Token t; t.text = text.substr(i, n); t.cls = TokenClass::Newline;
            t.start = i; t.end = i + n; out.push_back(t);
            i += n; continue;
        }
        if (text[i] == '\n') {
            Token t; t.text = "\n"; t.cls = TokenClass::Newline;
            t.start = i; t.end = i + 1; out.push_back(t);
            i += 1; continue;
        }
        // whitespace run
        if (std::isspace(static_cast<unsigned char>(text[i]))) {
            size_t n = 0;
            while (i + n < text.size() &&
                   std::isspace(static_cast<unsigned char>(text[i + n])) &&
                   text[i + n] != '\n' && text[i + n] != '\r') ++n;
            Token t; t.text = text.substr(i, n); t.cls = TokenClass::Space;
            t.start = i; t.end = i + n; out.push_back(t);
            i += n; continue;
        }
        // word run: letters/digits/apostrophe/hyphen and UTF-8 bodies.
        // A leading punctuation char is NOT a word run — it falls through to
        // the single-punctuation emitter below.
        static const std::string punct = ".,;:!?()[]{}\"'<>/\\|@#$%^&*+=~`";
        bool leading_punct = punct.find(text[i]) != std::string::npos;
        size_t n = 0;
        if (!leading_punct) {
            while (i + n < text.size()) {
                unsigned char c = static_cast<unsigned char>(text[i + n]);
                if (std::isspace(c) || c == '\n' || c == '\r') break;
                if (n > 0 && punct.find(static_cast<char>(c)) != std::string::npos
                    && c != '\'' && c != '-') break;
                if (c == '\'' || c == '-') {
                    // internal apostrophe/hyphen only: require alphanum neighbors
                    unsigned char prev = (n > 0) ? static_cast<unsigned char>(text[i + n - 1]) : 0;
                    bool next_ok = (i + n + 1 < text.size()) &&
                        (std::isalnum(static_cast<unsigned char>(text[i + n + 1])));
                    if (n > 0 && std::isalnum(prev) && next_ok) {
                        ++n; continue;
                    }
                    break;
                }
                n += utf8_len(c);
            }
        }
        if (n > 0) {
            Token t; t.text = text.substr(i, n); t.cls = TokenClass::Other;
            t.start = i; t.end = i + n; out.push_back(t);
            i += n; continue;
        }
        // single punctuation char
        size_t cl = utf8_len(static_cast<unsigned char>(text[i]));
        Token t; t.text = text.substr(i, cl); t.cls = TokenClass::Punctuation;
        t.start = i; t.end = i + cl; out.push_back(t);
        i += cl;
    }
    return out;
}

// --- Regex categories (deterministic; checked before the lexicon) ----------
inline TokenClass regex_category(std::string_view word) {
    // url
    static const std::regex re_url(R"(^(https?://|www\.)[^\s]+$)", std::regex::icase);
    if (std::regex_match(word.begin(), word.end(), re_url)) return TokenClass::Url;
    // email
    static const std::regex re_email(R"(^[^@\s]+@[^@\s]+\.[^\s]+$)");
    if (std::regex_match(word.begin(), word.end(), re_email)) return TokenClass::Email;
    // hashtag  (#word)
    if (word.size() > 1 && word[0] == '#') {
        bool alnum = true;
        for (size_t k = 1; k < word.size(); ++k)
            if (!std::isalnum(static_cast<unsigned char>(word[k]))) { alnum = false; break; }
        if (alnum) return TokenClass::Hashtag;
    }
    // @mention
    if (word.size() > 1 && word[0] == '@') {
        bool alnum = true;
        for (size_t k = 1; k < word.size(); ++k)
            if (!std::isalnum(static_cast<unsigned char>(word[k]))) { alnum = false; break; }
        if (alnum) return TokenClass::Hashtag; // treat mention as hashtag-class
    }
    // number (int, float, ordinal, negative)
    static const std::regex re_num(R"(^-?\d+(\.\d+)?(st|nd|rd|th)?$)");
    if (std::regex_match(word.begin(), word.end(), re_num)) return TokenClass::Number;
    return TokenClass::Other; // not a regex category
}

// --- Compact lexicon: most common English words -> primary class.
// Covers the high-frequency "closed class" words that dominate text and whose
// POS is unambiguous. Unknown words fall through to suffix heuristics.
//
// Exposed as data (lexicon()) so targets can transpile it: the web emitter
// emits this map verbatim as a JS object. One source of truth, two renderings.
inline const std::map<std::string_view, TokenClass, std::less<void>>& lexicon() {
    // Determiners / articles
    static const std::map<std::string_view, TokenClass, std::less<void>> lex = {
        // determiners & articles
        {"the",TokenClass::Determiner},{"a",TokenClass::Determiner},
        {"an",TokenClass::Determiner},{"this",TokenClass::Determiner},
        {"that",TokenClass::Determiner},{"these",TokenClass::Determiner},
        {"those",TokenClass::Determiner},{"my",TokenClass::Determiner},
        {"your",TokenClass::Determiner},{"his",TokenClass::Determiner},
        {"her",TokenClass::Determiner},{"its",TokenClass::Determiner},
        {"our",TokenClass::Determiner},{"their",TokenClass::Determiner},
        {"some",TokenClass::Determiner},{"any",TokenClass::Determiner},
        {"no",TokenClass::Determiner},{"every",TokenClass::Determiner},
        {"each",TokenClass::Determiner},{"all",TokenClass::Determiner},
        {"both",TokenClass::Determiner},{"few",TokenClass::Determiner},
        {"many",TokenClass::Determiner},{"much",TokenClass::Determiner},
        {"several",TokenClass::Determiner},{"most",TokenClass::Determiner},
        {"enough",TokenClass::Determiner},{"other",TokenClass::Determiner},
        {"another",TokenClass::Determiner},{"such",TokenClass::Determiner},
        {"what",TokenClass::Determiner},{"which",TokenClass::Determiner},
        {"whose",TokenClass::Determiner},
        // pronouns
        {"i",TokenClass::Pronoun},{"you",TokenClass::Pronoun},
        {"he",TokenClass::Pronoun},{"she",TokenClass::Pronoun},
        {"it",TokenClass::Pronoun},{"we",TokenClass::Pronoun},
        {"they",TokenClass::Pronoun},{"me",TokenClass::Pronoun},
        {"him",TokenClass::Pronoun},{"us",TokenClass::Pronoun},
        {"them",TokenClass::Pronoun},{"myself",TokenClass::Pronoun},
        {"yourself",TokenClass::Pronoun},{"himself",TokenClass::Pronoun},
        {"herself",TokenClass::Pronoun},{"itself",TokenClass::Pronoun},
        {"ourselves",TokenClass::Pronoun},{"themselves",TokenClass::Pronoun},
        {"who",TokenClass::Pronoun},{"whom",TokenClass::Pronoun},
        {"whoever",TokenClass::Pronoun},{"whatever",TokenClass::Pronoun},
        {"one",TokenClass::Pronoun},{"ones",TokenClass::Pronoun},
        // prepositions
        {"in",TokenClass::Preposition},{"on",TokenClass::Preposition},
        {"at",TokenClass::Preposition},{"to",TokenClass::Preposition},
        {"for",TokenClass::Preposition},{"with",TokenClass::Preposition},
        {"from",TokenClass::Preposition},{"by",TokenClass::Preposition},
        {"about",TokenClass::Preposition},{"between",TokenClass::Preposition},
        {"into",TokenClass::Preposition},{"through",TokenClass::Preposition},
        {"during",TokenClass::Preposition},{"before",TokenClass::Preposition},
        {"after",TokenClass::Preposition},{"above",TokenClass::Preposition},
        {"below",TokenClass::Preposition},{"up",TokenClass::Preposition},
        {"down",TokenClass::Preposition},{"out",TokenClass::Preposition},
        {"off",TokenClass::Preposition},{"over",TokenClass::Preposition},
        {"under",TokenClass::Preposition},{"again",TokenClass::Preposition},
        {"further",TokenClass::Preposition},{"then",TokenClass::Preposition},
        {"once",TokenClass::Preposition},{"of",TokenClass::Preposition},
        {"near",TokenClass::Preposition},{"around",TokenClass::Preposition},
        {"against",TokenClass::Preposition},{"along",TokenClass::Preposition},
        {"across",TokenClass::Preposition},{"behind",TokenClass::Preposition},
        {"beyond",TokenClass::Preposition},{"toward",TokenClass::Preposition},
        {"towards",TokenClass::Preposition},{"upon",TokenClass::Preposition},
        {"within",TokenClass::Preposition},{"without",TokenClass::Preposition},
        {"beside",TokenClass::Preposition},{"besides",TokenClass::Preposition},
        {"until",TokenClass::Preposition},{"via",TokenClass::Preposition},
        {"per",TokenClass::Preposition},{"like",TokenClass::Preposition},
        // conjunctions
        {"and",TokenClass::Conjunction},{"but",TokenClass::Conjunction},
        {"or",TokenClass::Conjunction},{"nor",TokenClass::Conjunction},
        {"so",TokenClass::Conjunction},{"yet",TokenClass::Conjunction},
        {"for",TokenClass::Conjunction},{"because",TokenClass::Conjunction},
        {"although",TokenClass::Conjunction},{"while",TokenClass::Conjunction},
        {"if",TokenClass::Conjunction},{"when",TokenClass::Conjunction},
        {"where",TokenClass::Conjunction},{"unless",TokenClass::Conjunction},
        {"since",TokenClass::Conjunction},{"though",TokenClass::Conjunction},
        {"whether",TokenClass::Conjunction},{"however",TokenClass::Conjunction},
        {"therefore",TokenClass::Conjunction},
        // interjections
        {"oh",TokenClass::Interjection},{"ah",TokenClass::Interjection},
        {"wow",TokenClass::Interjection},{"hey",TokenClass::Interjection},
        {"hi",TokenClass::Interjection},{"hello",TokenClass::Interjection},
        {"oops",TokenClass::Interjection},{"ouch",TokenClass::Interjection},
        {"well",TokenClass::Interjection},{"yes",TokenClass::Interjection},
        {"no",TokenClass::Interjection},{"yeah",TokenClass::Interjection},
        {"uh",TokenClass::Interjection},{"um",TokenClass::Interjection},
        {"alas",TokenClass::Interjection},{"bravo",TokenClass::Interjection},
        {"please",TokenClass::Interjection},{"ok",TokenClass::Interjection},
        {"okay",TokenClass::Interjection},
        // common auxiliary / copular verbs
        {"is",TokenClass::Verb},{"are",TokenClass::Verb},
        {"was",TokenClass::Verb},{"were",TokenClass::Verb},
        {"be",TokenClass::Verb},{"been",TokenClass::Verb},
        {"being",TokenClass::Verb},{"have",TokenClass::Verb},
        {"has",TokenClass::Verb},{"had",TokenClass::Verb},
        {"having",TokenClass::Verb},{"do",TokenClass::Verb},
        {"does",TokenClass::Verb},{"did",TokenClass::Verb},
        {"doing",TokenClass::Verb},{"will",TokenClass::Verb},
        {"would",TokenClass::Verb},{"shall",TokenClass::Verb},
        {"should",TokenClass::Verb},{"can",TokenClass::Verb},
        {"could",TokenClass::Verb},{"may",TokenClass::Verb},
        {"might",TokenClass::Verb},{"must",TokenClass::Verb},
        {"am",TokenClass::Verb},
        // common lexical verbs
        {"go",TokenClass::Verb},{"goes",TokenClass::Verb},
        {"going",TokenClass::Verb},{"went",TokenClass::Verb},
        {"gone",TokenClass::Verb},{"come",TokenClass::Verb},
        {"comes",TokenClass::Verb},{"came",TokenClass::Verb},
        {"coming",TokenClass::Verb},{"get",TokenClass::Verb},
        {"gets",TokenClass::Verb},{"got",TokenClass::Verb},
        {"gotten",TokenClass::Verb},{"getting",TokenClass::Verb},
        {"make",TokenClass::Verb},{"makes",TokenClass::Verb},
        {"made",TokenClass::Verb},{"making",TokenClass::Verb},
        {"take",TokenClass::Verb},{"takes",TokenClass::Verb},
        {"took",TokenClass::Verb},{"taken",TokenClass::Verb},
        {"taking",TokenClass::Verb},{"see",TokenClass::Verb},
        {"sees",TokenClass::Verb},{"saw",TokenClass::Verb},
        {"seen",TokenClass::Verb},{"seeing",TokenClass::Verb},
        {"know",TokenClass::Verb},{"knows",TokenClass::Verb},
        {"knew",TokenClass::Verb},{"known",TokenClass::Verb},
        {"knowing",TokenClass::Verb},{"think",TokenClass::Verb},
        {"thinks",TokenClass::Verb},{"thought",TokenClass::Verb},
        {"thinking",TokenClass::Verb},{"say",TokenClass::Verb},
        {"says",TokenClass::Verb},{"said",TokenClass::Verb},
        {"saying",TokenClass::Verb},{"give",TokenClass::Verb},
        {"gives",TokenClass::Verb},{"gave",TokenClass::Verb},
        {"given",TokenClass::Verb},{"giving",TokenClass::Verb},
        {"find",TokenClass::Verb},{"finds",TokenClass::Verb},
        {"found",TokenClass::Verb},{"finding",TokenClass::Verb},
        {"tell",TokenClass::Verb},{"tells",TokenClass::Verb},
        {"told",TokenClass::Verb},{"telling",TokenClass::Verb},
        {"become",TokenClass::Verb},{"becomes",TokenClass::Verb},
        {"became",TokenClass::Verb},{"becoming",TokenClass::Verb},
        {"leave",TokenClass::Verb},{"leaves",TokenClass::Verb},
        {"left",TokenClass::Verb},{"leaving",TokenClass::Verb},
        {"put",TokenClass::Verb},{"puts",TokenClass::Verb},
        {"putting",TokenClass::Verb},{"keep",TokenClass::Verb},
        {"keeps",TokenClass::Verb},{"kept",TokenClass::Verb},
        {"keeping",TokenClass::Verb},{"let",TokenClass::Verb},
        {"lets",TokenClass::Verb},{"letting",TokenClass::Verb},
        {"begin",TokenClass::Verb},{"begins",TokenClass::Verb},
        {"began",TokenClass::Verb},{"begun",TokenClass::Verb},
        {"beginning",TokenClass::Verb},{"seem",TokenClass::Verb},
        {"seems",TokenClass::Verb},{"seemed",TokenClass::Verb},
        {"seeming",TokenClass::Verb},{"help",TokenClass::Verb},
        {"helps",TokenClass::Verb},{"helped",TokenClass::Verb},
        {"helping",TokenClass::Verb},{"show",TokenClass::Verb},
        {"shows",TokenClass::Verb},{"showed",TokenClass::Verb},
        {"shown",TokenClass::Verb},{"showing",TokenClass::Verb},
        {"hear",TokenClass::Verb},{"hears",TokenClass::Verb},
        {"heard",TokenClass::Verb},{"hearing",TokenClass::Verb},
        {"play",TokenClass::Verb},{"plays",TokenClass::Verb},
        {"played",TokenClass::Verb},{"playing",TokenClass::Verb},
        {"run",TokenClass::Verb},{"runs",TokenClass::Verb},
        {"ran",TokenClass::Verb},{"running",TokenClass::Verb},
        {"move",TokenClass::Verb},{"moves",TokenClass::Verb},
        {"moved",TokenClass::Verb},{"moving",TokenClass::Verb},
        {"live",TokenClass::Verb},{"lives",TokenClass::Verb},
        {"lived",TokenClass::Verb},{"living",TokenClass::Verb},
        {"believe",TokenClass::Verb},{"believes",TokenClass::Verb},
        {"believed",TokenClass::Verb},{"believing",TokenClass::Verb},
        {"bring",TokenClass::Verb},{"brings",TokenClass::Verb},
        {"brought",TokenClass::Verb},{"bringing",TokenClass::Verb},
        {"happen",TokenClass::Verb},{"happens",TokenClass::Verb},
        {"happened",TokenClass::Verb},{"happening",TokenClass::Verb},
        {"write",TokenClass::Verb},{"writes",TokenClass::Verb},
        {"wrote",TokenClass::Verb},{"written",TokenClass::Verb},
        {"writing",TokenClass::Verb},{"read",TokenClass::Verb},
        {"reads",TokenClass::Verb},{"reading",TokenClass::Verb},
        {"learn",TokenClass::Verb},{"learns",TokenClass::Verb},
        {"learned",TokenClass::Verb},{"learning",TokenClass::Verb},
        {"grow",TokenClass::Verb},{"grows",TokenClass::Verb},
        {"grew",TokenClass::Verb},{"grown",TokenClass::Verb},
        {"growing",TokenClass::Verb},{"eat",TokenClass::Verb},
        {"eats",TokenClass::Verb},{"ate",TokenClass::Verb},
        {"eaten",TokenClass::Verb},{"eating",TokenClass::Verb},
        {"set",TokenClass::Verb},{"sets",TokenClass::Verb},
        {"setting",TokenClass::Verb},{"change",TokenClass::Verb},
        {"changes",TokenClass::Verb},{"changed",TokenClass::Verb},
        {"changing",TokenClass::Verb},{"try",TokenClass::Verb},
        {"tries",TokenClass::Verb},{"tried",TokenClass::Verb},
        {"trying",TokenClass::Verb},{"use",TokenClass::Verb},
        {"uses",TokenClass::Verb},{"used",TokenClass::Verb},
        {"using",TokenClass::Verb},{"work",TokenClass::Verb},
        {"works",TokenClass::Verb},{"worked",TokenClass::Verb},
        {"working",TokenClass::Verb},{"call",TokenClass::Verb},
        {"calls",TokenClass::Verb},{"called",TokenClass::Verb},
        {"calling",TokenClass::Verb},{"ask",TokenClass::Verb},
        {"asks",TokenClass::Verb},{"asked",TokenClass::Verb},
        {"asking",TokenClass::Verb},{"need",TokenClass::Verb},
        {"needs",TokenClass::Verb},{"needed",TokenClass::Verb},
        {"needing",TokenClass::Verb},{"feel",TokenClass::Verb},
        {"feels",TokenClass::Verb},{"felt",TokenClass::Verb},
        {"feeling",TokenClass::Verb},{"turn",TokenClass::Verb},
        {"turns",TokenClass::Verb},{"turned",TokenClass::Verb},
        {"turning",TokenClass::Verb},{"hand",TokenClass::Verb},
        {"hands",TokenClass::Verb},{"handed",TokenClass::Verb},
        {"open",TokenClass::Verb},{"opens",TokenClass::Verb},
        {"opened",TokenClass::Verb},{"opening",TokenClass::Verb},
        {"close",TokenClass::Verb},{"closes",TokenClass::Verb},
        {"closed",TokenClass::Verb},{"closing",TokenClass::Verb},
        {"stop",TokenClass::Verb},{"stops",TokenClass::Verb},
        {"stopped",TokenClass::Verb},{"stopping",TokenClass::Verb},
        {"hold",TokenClass::Verb},{"holds",TokenClass::Verb},
        {"held",TokenClass::Verb},{"holding",TokenClass::Verb},
        {"stand",TokenClass::Verb},{"stands",TokenClass::Verb},
        {"stood",TokenClass::Verb},{"standing",TokenClass::Verb},
        {"sit",TokenClass::Verb},{"sits",TokenClass::Verb},
        {"sat",TokenClass::Verb},{"sitting",TokenClass::Verb},
        {"walk",TokenClass::Verb},{"walks",TokenClass::Verb},
        {"walked",TokenClass::Verb},{"walking",TokenClass::Verb},
        {"talk",TokenClass::Verb},{"talks",TokenClass::Verb},
        {"talked",TokenClass::Verb},{"talking",TokenClass::Verb},
        {"look",TokenClass::Verb},{"looks",TokenClass::Verb},
        {"looked",TokenClass::Verb},{"looking",TokenClass::Verb},
        {"watch",TokenClass::Verb},{"watches",TokenClass::Verb},
        {"watched",TokenClass::Verb},{"watching",TokenClass::Verb},
        {"wait",TokenClass::Verb},{"waits",TokenClass::Verb},
        {"waited",TokenClass::Verb},{"waiting",TokenClass::Verb},
        {"rest",TokenClass::Verb},{"rests",TokenClass::Verb},
        {"rested",TokenClass::Verb},{"resting",TokenClass::Verb},
        {"breathe",TokenClass::Verb},{"breathes",TokenClass::Verb},
        {"breathed",TokenClass::Verb},{"breathing",TokenClass::Verb},
        {"inhale",TokenClass::Verb},{"inhales",TokenClass::Verb},
        {"inhaled",TokenClass::Verb},{"exhale",TokenClass::Verb},
        {"exhales",TokenClass::Verb},{"exhaled",TokenClass::Verb},
        {"drift",TokenClass::Verb},{"drifts",TokenClass::Verb},
        {"drifted",TokenClass::Verb},{"drifting",TokenClass::Verb},
        {"focus",TokenClass::Verb},{"focuses",TokenClass::Verb},
        {"focused",TokenClass::Verb},{"focusing",TokenClass::Verb},
        {"flow",TokenClass::Verb},{"flows",TokenClass::Verb},
        {"flowed",TokenClass::Verb},{"flowing",TokenClass::Verb},
        {"still",TokenClass::Verb},{"quiet",TokenClass::Verb},
        {"ease",TokenClass::Verb},{"eased",TokenClass::Verb},
        {"calm",TokenClass::Verb},{"calmed",TokenClass::Verb},
        // irregular past tense / past participle (high frequency)
        {"sat",TokenClass::Verb},{"slept",TokenClass::Verb},
        {"ran",TokenClass::Verb},{"went",TokenClass::Verb},
        {"came",TokenClass::Verb},{"became",TokenClass::Verb},
        {"took",TokenClass::Verb},{"gave",TokenClass::Verb},
        {"knew",TokenClass::Verb},{"thought",TokenClass::Verb},
        {"said",TokenClass::Verb},{"told",TokenClass::Verb},
        {"made",TokenClass::Verb},{"found",TokenClass::Verb},
        {"got",TokenClass::Verb},{"went",TokenClass::Verb},
        {"saw",TokenClass::Verb},{"heard",TokenClass::Verb},
        {"ate",TokenClass::Verb},{"grew",TokenClass::Verb},
        {"held",TokenClass::Verb},{"kept",TokenClass::Verb},
        {"sent",TokenClass::Verb},{"spent",TokenClass::Verb},
        {"built",TokenClass::Verb},{"felt",TokenClass::Verb},
        {"left",TokenClass::Verb},{"met",TokenClass::Verb},
        {"paid",TokenClass::Verb},{"sat",TokenClass::Verb},
        {"stood",TokenClass::Verb},{"lost",TokenClass::Verb},
        {"won",TokenClass::Verb},{"fell",TokenClass::Verb},
        {"broke",TokenClass::Verb},{"spoke",TokenClass::Verb},
        {"drove",TokenClass::Verb},{"wrote",TokenClass::Verb},
        {"rose",TokenClass::Verb},{"chose",TokenClass::Verb},
        {"drew",TokenClass::Verb},{"flew",TokenClass::Verb},
        {"threw",TokenClass::Verb},{"knew",TokenClass::Verb},
        {"wore",TokenClass::Verb},{"tore",TokenClass::Verb},
        {"swam",TokenClass::Verb},{"began",TokenClass::Verb},
        {"drank",TokenClass::Verb},{"sang",TokenClass::Verb},
        {"rang",TokenClass::Verb},{"shook",TokenClass::Verb},
        {"fought",TokenClass::Verb},{"brought",TokenClass::Verb},
        {"bought",TokenClass::Verb},{"taught",TokenClass::Verb},
        {"caught",TokenClass::Verb},{"sought",TokenClass::Verb},
        {"sold",TokenClass::Verb},{"told",TokenClass::Verb},
        {"fed",TokenClass::Verb},{"led",TokenClass::Verb},
        {"read",TokenClass::Verb},{"spread",TokenClass::Verb},
        {"shone",TokenClass::Verb},{"burnt",TokenClass::Verb},
        {"learnt",TokenClass::Verb},{"meant",TokenClass::Verb},
        {"dreamt",TokenClass::Verb},{"dealt",TokenClass::Verb},
        {"lent",TokenClass::Verb},{"rent",TokenClass::Verb},
        {"swept",TokenClass::Verb},{"wept",TokenClass::Verb},
        {"rode",TokenClass::Verb},{"forgot",TokenClass::Verb},
        {"hid",TokenClass::Verb},{"bit",TokenClass::Verb},
        {"lit",TokenClass::Verb},{"quit",TokenClass::Verb},
        {"rid",TokenClass::Verb},{"set",TokenClass::Verb},
        {"shut",TokenClass::Verb},{"split",TokenClass::Verb},
        {"put",TokenClass::Verb},{"cut",TokenClass::Verb},
        {"hurt",TokenClass::Verb},{"let",TokenClass::Verb},
        {"bet",TokenClass::Verb},{"cast",TokenClass::Verb},
        {"cost",TokenClass::Verb},{"hit",TokenClass::Verb},
        {"shed",TokenClass::Verb},{"wed",TokenClass::Verb},
        {"laid",TokenClass::Verb},{"said",TokenClass::Verb},
        {"paid",TokenClass::Verb},{"bound",TokenClass::Verb},
        {"found",TokenClass::Verb},{"wound",TokenClass::Verb},
        {"hung",TokenClass::Verb},{"stuck",TokenClass::Verb},
        {"struck",TokenClass::Verb},{"swung",TokenClass::Verb},
        {"wrung",TokenClass::Verb},{"dug",TokenClass::Verb},
        {"stung",TokenClass::Verb},{"clung",TokenClass::Verb},
        {"spun",TokenClass::Verb},{"won",TokenClass::Verb},
        {"bore",TokenClass::Verb},{"born",TokenClass::Verb},
        {"beheld",TokenClass::Verb},{"withstood",TokenClass::Verb},
        {"understood",TokenClass::Verb},{"withheld",TokenClass::Verb},
        {"upheld",TokenClass::Verb},{"become",TokenClass::Verb},
        {"overcame",TokenClass::Verb},{"overran",TokenClass::Verb},
        {"overtook",TokenClass::Verb},{"undertook",TokenClass::Verb},
        {"undergo",TokenClass::Verb},{"underwent",TokenClass::Verb},
        {"understood",TokenClass::Verb},{"wept",TokenClass::Verb},
        // common adverbs
        {"not",TokenClass::Adverb},{"also",TokenClass::Adverb},
        {"very",TokenClass::Adverb},{"often",TokenClass::Adverb},
        {"however",TokenClass::Adverb},{"usually",TokenClass::Adverb},
        {"really",TokenClass::Adverb},{"already",TokenClass::Adverb},
        {"always",TokenClass::Adverb},{"never",TokenClass::Adverb},
        {"sometimes",TokenClass::Adverb},{"together",TokenClass::Adverb},
        {"likely",TokenClass::Adverb},{"simply",TokenClass::Adverb},
        {"generally",TokenClass::Adverb},{"instead",TokenClass::Adverb},
        {"actually",TokenClass::Adverb},{"again",TokenClass::Adverb},
        {"rather",TokenClass::Adverb},{"almost",TokenClass::Adverb},
        {"especially",TokenClass::Adverb},{"ever",TokenClass::Adverb},
        {"quickly",TokenClass::Adverb},{"probably",TokenClass::Adverb},
        {"certainly",TokenClass::Adverb},{"perhaps",TokenClass::Adverb},
        {"today",TokenClass::Adverb},{"now",TokenClass::Adverb},
        {"here",TokenClass::Adverb},{"there",TokenClass::Adverb},
        {"where",TokenClass::Adverb},{"when",TokenClass::Adverb},
        {"why",TokenClass::Adverb},{"how",TokenClass::Adverb},
        {"too",TokenClass::Adverb},{"quite",TokenClass::Adverb},
        {"much",TokenClass::Adverb},{"more",TokenClass::Adverb},
        {"less",TokenClass::Adverb},{"well",TokenClass::Adverb},
        {"just",TokenClass::Adverb},{"only",TokenClass::Adverb},
        {"even",TokenClass::Adverb},{"back",TokenClass::Adverb},
        {"still",TokenClass::Adverb},{"away",TokenClass::Adverb},
        {"again",TokenClass::Adverb},{"far",TokenClass::Adverb},
        {"long",TokenClass::Adverb},{"soon",TokenClass::Adverb},
        {"fast",TokenClass::Adverb},{"slow",TokenClass::Adverb},
        {"around",TokenClass::Adverb},{"forward",TokenClass::Adverb},
        // common adjectives
        {"good",TokenClass::Adjective},{"new",TokenClass::Adjective},
        {"first",TokenClass::Adjective},{"last",TokenClass::Adjective},
        {"long",TokenClass::Adjective},{"great",TokenClass::Adjective},
        {"little",TokenClass::Adjective},{"own",TokenClass::Adjective},
        {"other",TokenClass::Adjective},{"old",TokenClass::Adjective},
        {"right",TokenClass::Adjective},{"big",TokenClass::Adjective},
        {"high",TokenClass::Adjective},{"different",TokenClass::Adjective},
        {"small",TokenClass::Adjective},{"large",TokenClass::Adjective},
        {"next",TokenClass::Adjective},{"early",TokenClass::Adjective},
        {"young",TokenClass::Adjective},{"important",TokenClass::Adjective},
        {"public",TokenClass::Adjective},{"bad",TokenClass::Adjective},
        {"same",TokenClass::Adjective},{"able",TokenClass::Adjective},
        {"sure",TokenClass::Adjective},{"free",TokenClass::Adjective},
        {"real",TokenClass::Adjective},{"true",TokenClass::Adjective},
        {"full",TokenClass::Adjective},{"special",TokenClass::Adjective},
        {"easy",TokenClass::Adjective},{"clear",TokenClass::Adjective},
        {"recent",TokenClass::Adjective},{"certain",TokenClass::Adjective},
        {"personal",TokenClass::Adjective},{"open",TokenClass::Adjective},
        {"red",TokenClass::Adjective},{"blue",TokenClass::Adjective},
        {"green",TokenClass::Adjective},{"white",TokenClass::Adjective},
        {"black",TokenClass::Adjective},{"dark",TokenClass::Adjective},
        {"light",TokenClass::Adjective},{"hard",TokenClass::Adjective},
        {"soft",TokenClass::Adjective},{"slow",TokenClass::Adjective},
        {"deep",TokenClass::Adjective},{"wide",TokenClass::Adjective},
        {"short",TokenClass::Adjective},{"hot",TokenClass::Adjective},
        {"cold",TokenClass::Adjective},{"warm",TokenClass::Adjective},
        {"cool",TokenClass::Adjective},{"dry",TokenClass::Adjective},
        {"wet",TokenClass::Adjective},{"raw",TokenClass::Adjective},
        {"sweet",TokenClass::Adjective},{"fresh",TokenClass::Adjective},
        {"rich",TokenClass::Adjective},{"poor",TokenClass::Adjective},
        {"thick",TokenClass::Adjective},{"thin",TokenClass::Adjective},
        {"empty",TokenClass::Adjective},{"quiet",TokenClass::Adjective},
        {"loud",TokenClass::Adjective},{"calm",TokenClass::Adjective},
        {"gentle",TokenClass::Adjective},{"tender",TokenClass::Adjective},
        {"humble",TokenClass::Adjective},{"noble",TokenClass::Adjective},
        {"lucid",TokenClass::Adjective},{"mellow",TokenClass::Adjective},
        {"serene",TokenClass::Adjective},{"velvet",TokenClass::Adjective},
        {"bright",TokenClass::Adjective},{"vast",TokenClass::Adjective},
        {"silent",TokenClass::Adjective},{"hollow",TokenClass::Adjective},
        {"golden",TokenClass::Adjective},{"silver",TokenClass::Adjective},
        {"gentle",TokenClass::Adjective},{"simple",TokenClass::Adjective},
        {"holy",TokenClass::Adjective},{"kind",TokenClass::Adjective},
        {"brave",TokenClass::Adjective},{"wise",TokenClass::Adjective},
        {"bold",TokenClass::Adjective},{"wild",TokenClass::Adjective},
        {"tame",TokenClass::Adjective},{"swift",TokenClass::Adjective},
        {"keen",TokenClass::Adjective},{"pale",TokenClass::Adjective},
        {"sacred",TokenClass::Adjective},{"gentle",TokenClass::Adjective},
        // common nouns (high frequency)
        {"time",TokenClass::Noun},{"people",TokenClass::Noun},
        {"way",TokenClass::Noun},{"day",TokenClass::Noun},
        {"man",TokenClass::Noun},{"woman",TokenClass::Noun},
        {"child",TokenClass::Noun},{"children",TokenClass::Noun},
        {"world",TokenClass::Noun},{"life",TokenClass::Noun},
        {"hand",TokenClass::Noun},{"part",TokenClass::Noun},
        {"place",TokenClass::Noun},{"case",TokenClass::Noun},
        {"week",TokenClass::Noun},{"company",TokenClass::Noun},
        {"system",TokenClass::Noun},{"program",TokenClass::Noun},
        {"question",TokenClass::Noun},{"work",TokenClass::Noun},
        {"government",TokenClass::Noun},{"number",TokenClass::Noun},
        {"night",TokenClass::Noun},{"point",TokenClass::Noun},
        {"home",TokenClass::Noun},{"water",TokenClass::Noun},
        {"room",TokenClass::Noun},{"mother",TokenClass::Noun},
        {"area",TokenClass::Noun},{"money",TokenClass::Noun},
        {"story",TokenClass::Noun},{"fact",TokenClass::Noun},
        {"month",TokenClass::Noun},{"lot",TokenClass::Noun},
        {"right",TokenClass::Noun},{"study",TokenClass::Noun},
        {"book",TokenClass::Noun},{"eye",TokenClass::Noun},
        {"job",TokenClass::Noun},{"word",TokenClass::Noun},
        {"business",TokenClass::Noun},{"issue",TokenClass::Noun},
        {"side",TokenClass::Noun},{"kind",TokenClass::Noun},
        {"head",TokenClass::Noun},{"house",TokenClass::Noun},
        {"service",TokenClass::Noun},{"friend",TokenClass::Noun},
        {"father",TokenClass::Noun},{"power",TokenClass::Noun},
        {"hour",TokenClass::Noun},{"game",TokenClass::Noun},
        {"line",TokenClass::Noun},{"end",TokenClass::Noun},
        {"member",TokenClass::Noun},{"law",TokenClass::Noun},
        {"car",TokenClass::Noun},{"city",TokenClass::Noun},
        {"community",TokenClass::Noun},{"name",TokenClass::Noun},
        {"president",TokenClass::Noun},{"team",TokenClass::Noun},
        {"minute",TokenClass::Noun},{"idea",TokenClass::Noun},
        {"body",TokenClass::Noun},{"information",TokenClass::Noun},
        {"back",TokenClass::Noun},{"parent",TokenClass::Noun},
        {"face",TokenClass::Noun},{"others",TokenClass::Noun},
        {"level",TokenClass::Noun},{"office",TokenClass::Noun},
        {"door",TokenClass::Noun},{"health",TokenClass::Noun},
        {"person",TokenClass::Noun},{"art",TokenClass::Noun},
        {"war",TokenClass::Noun},{"history",TokenClass::Noun},
        {"party",TokenClass::Noun},{"result",TokenClass::Noun},
        {"change",TokenClass::Noun},{"morning",TokenClass::Noun},
        {"reason",TokenClass::Noun},{"research",TokenClass::Noun},
        {"girl",TokenClass::Noun},{"guy",TokenClass::Noun},
        {"moment",TokenClass::Noun},{"air",TokenClass::Noun},
        {"teacher",TokenClass::Noun},{"force",TokenClass::Noun},
        {"education",TokenClass::Noun},{"mind",TokenClass::Noun},
        {"heart",TokenClass::Noun},{"soul",TokenClass::Noun},
        {"spirit",TokenClass::Noun},{"breath",TokenClass::Noun},
        {"voice",TokenClass::Noun},{"silence",TokenClass::Noun},
        {"sound",TokenClass::Noun},{"music",TokenClass::Noun},
        {"light",TokenClass::Noun},{"sun",TokenClass::Noun},
        {"moon",TokenClass::Noun},{"star",TokenClass::Noun},
        {"sky",TokenClass::Noun},{"sea",TokenClass::Noun},
        {"river",TokenClass::Noun},{"wind",TokenClass::Noun},
        {"rain",TokenClass::Noun},{"snow",TokenClass::Noun},
        {"fire",TokenClass::Noun},{"earth",TokenClass::Noun},
        {"tree",TokenClass::Noun},{"flower",TokenClass::Noun},
        {"garden",TokenClass::Noun},{"forest",TokenClass::Noun},
        {"field",TokenClass::Noun},{"mountain",TokenClass::Noun},
        {"road",TokenClass::Noun},{"path",TokenClass::Noun},
        {"bridge",TokenClass::Noun},{"stone",TokenClass::Noun},
        {"wave",TokenClass::Noun},{"shore",TokenClass::Noun},
        {"ocean",TokenClass::Noun},{"tide",TokenClass::Noun},
        {"spring",TokenClass::Noun},{"summer",TokenClass::Noun},
        {"winter",TokenClass::Noun},{"autumn",TokenClass::Noun},
        {"year",TokenClass::Noun},{"today",TokenClass::Noun},
        {"tomorrow",TokenClass::Noun},{"yesterday",TokenClass::Noun},
        {"thing",TokenClass::Noun},{"things",TokenClass::Noun},
        {"nothing",TokenClass::Noun},{"everything",TokenClass::Noun},
        {"something",TokenClass::Noun},{"anything",TokenClass::Noun},
        {"everything",TokenClass::Noun},{"body",TokenClass::Noun},
        {"head",TokenClass::Noun},{"arm",TokenClass::Noun},
        {"leg",TokenClass::Noun},{"feet",TokenClass::Noun},
        {"foot",TokenClass::Noun},{"hair",TokenClass::Noun},
        {"skin",TokenClass::Noun},{"blood",TokenClass::Noun},
        {"bone",TokenClass::Noun},{"tear",TokenClass::Noun},
        {"dream",TokenClass::Noun},{"sleep",TokenClass::Noun},
        {"death",TokenClass::Noun},{"age",TokenClass::Noun},
        {"truth",TokenClass::Noun},{"lie",TokenClass::Noun},
        {"love",TokenClass::Noun},{"fear",TokenClass::Noun},
        {"hope",TokenClass::Noun},{"faith",TokenClass::Noun},
        {"peace",TokenClass::Noun},{"joy",TokenClass::Noun},
        {"pain",TokenClass::Noun},{"grace",TokenClass::Noun},
        {"beauty",TokenClass::Noun},{"wonder",TokenClass::Noun},
        {"magic",TokenClass::Noun},{"mirror",TokenClass::Noun},
        {"shadow",TokenClass::Noun},{"dawn",TokenClass::Noun},
        {"dusk",TokenClass::Noun},{"twilight",TokenClass::Noun},
        {"ember",TokenClass::Noun},{"wisp",TokenClass::Noun},
        {"cinder",TokenClass::Noun},{"aurora",TokenClass::Noun},
    };
    return lex;
}
inline TokenClass lexicon_lookup(std::string_view lower) {
    auto& lex = lexicon();
    auto it = lex.find(lower);
    return it != lex.end() ? it->second : TokenClass::Other;
}

// --- Suffix heuristic for unknown words ------------------------------------
inline TokenClass suffix_guess(std::string_view w) {
    // Order matters: check longer suffixes first.
    struct Rule { const char* suf; TokenClass c; };
    static const Rule rules[] = {
        {"lessly",TokenClass::Adverb}, {"fully",TokenClass::Adverb},
        {"wards",TokenClass::Adverb}, {"wise",TokenClass::Adverb},
        {"lessly",TokenClass::Adverb},
        {"tion",TokenClass::Noun}, {"sion",TokenClass::Noun},
        {"ment",TokenClass::Noun}, {"ness",TokenClass::Noun},
        {"ence",TokenClass::Noun}, {"ance",TokenClass::Noun},
        {"ity",TokenClass::Noun}, {"ism",TokenClass::Noun},
        {"ist",TokenClass::Noun}, {"dom",TokenClass::Noun},
        {"ship",TokenClass::Noun}, {"hood",TokenClass::Noun},
        {"ling",TokenClass::Noun}, {"ette",TokenClass::Noun},
        {"ess",TokenClass::Noun}, {"eer",TokenClass::Noun},
        {"let",TokenClass::Noun},
        {"ious",TokenClass::Adjective}, {"eous",TokenClass::Adjective},
        {"less",TokenClass::Adjective}, {"able",TokenClass::Adjective},
        {"ible",TokenClass::Adjective}, {"ful",TokenClass::Adjective},
        {"ous",TokenClass::Adjective}, {"ive",TokenClass::Adjective},
        {"ial",TokenClass::Adjective}, {"ical",TokenClass::Adjective},
        {"ial",TokenClass::Adjective}, {"ant",TokenClass::Adjective},
        {"ent",TokenClass::Adjective}, {"ary",TokenClass::Adjective},
        {"ory",TokenClass::Adjective}, {"ish",TokenClass::Adjective},
        {"like",TokenClass::Adjective}, {"some",TokenClass::Adjective},
        {"ible",TokenClass::Adjective},
        {"ingly",TokenClass::Adverb}, {"edly",TokenClass::Adverb},
        {"ly",TokenClass::Adverb},
        {"ing",TokenClass::Verb}, {"ize",TokenClass::Verb},
        {"ise",TokenClass::Verb}, {"ify",TokenClass::Verb},
        {"ate",TokenClass::Verb}, {"en",TokenClass::Verb},
        {"ed",TokenClass::Verb}, {"es",TokenClass::Verb},
        {"s",TokenClass::Verb},
    };
    for (auto& r : rules) {
        size_t n = std::char_traits<char>::length(r.suf);
        if (w.size() > n + 2 && w.compare(w.size() - n, n, r.suf) == 0)
            return r.c;
    }
    return TokenClass::Noun; // unknown content words default to noun
}

// --- Classify a single word token ------------------------------------------
inline TokenClass classify_word(std::string_view word) {
    // 1. regex categories (deterministic)
    TokenClass re = regex_category(word);
    if (re != TokenClass::Other) return re;
    // 2. normalize: lowercase ASCII letters only for the lexicon
    std::string lower;
    lower.reserve(word.size());
    for (char c : word) {
        if (std::isalpha(static_cast<unsigned char>(c)))
            lower += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    if (lower.empty()) return TokenClass::Other;
    // 3. lexicon
    TokenClass lex = lexicon_lookup(lower);
    if (lex != TokenClass::Other) return lex;
    // 4. suffix heuristic
    return suffix_guess(lower);
}

// --- Full analysis: tokenize + classify every token -----------------------
inline std::vector<Token> analyze(const std::string& text) {
    std::vector<Token> toks = tokenize(text);
    for (auto& t : toks) {
        if (is_word(t.cls)) t.cls = classify_word(t.text);
    }
    return toks;
}

// --- Stats -----------------------------------------------------------------
inline Stats compute_stats(const std::string& text) {
    Stats s;
    s.characters = text.size();
    auto toks = analyze(text);
    int sentence_markers = 0;
    bool prev_newline = false;
    for (auto& t : toks) {
        if (is_word(t.cls)) {
            s.words++;
            s.by_class[t.cls]++;
        }
        if (t.cls == TokenClass::Space || t.cls == TokenClass::Newline)
            s.characters_no_space += 0;
        if (t.cls == TokenClass::Punctuation &&
            (t.text == "." || t.text == "!" || t.text == "?"))
            sentence_markers++;
        if (t.cls == TokenClass::Newline) {
            if (prev_newline) s.paragraphs++;
            prev_newline = true;
        } else prev_newline = false;
    }
    s.characters_no_space = text.size();
    for (char c : text) if (std::isspace(static_cast<unsigned char>(c))) s.characters_no_space--;
    s.sentences = sentence_markers > 0 ? sentence_markers : (s.words > 0 ? 1 : 0);
    if (s.words == 0) s.paragraphs = 0;
    else s.paragraphs = std::max<size_t>(1, s.paragraphs + 1);
    // reading time: 225 wpm, ceil
    s.reading_minutes = static_cast<int>((s.words + 224) / 225);
    if (s.words > 0 && s.reading_minutes == 0) s.reading_minutes = 1;
    return s;
}

// --- Syllable count (vowel-group heuristic) -------------------------------
inline int syllable_count(std::string_view word) {
    size_t i = 0, count = 0, n = word.size();
    bool prev_vowel = false;
    auto is_v = [](char c) {
        return c=='a'||c=='e'||c=='i'||c=='o'||c=='u'||c=='y';
    };
    while (i < n) {
        unsigned char c = static_cast<unsigned char>(word[i]);
        if (std::isalpha(c)) {
            char lc = static_cast<char>(std::tolower(c));
            bool v = is_v(lc);
            if (v && !prev_vowel) ++count;
            prev_vowel = v;
            ++i;
        } else {
            prev_vowel = false;
            ++i;
        }
    }
    // silent trailing e
    if (n > 2 && std::tolower(static_cast<unsigned char>(word[n-1])) == 'e'
        && !is_v(static_cast<char>(std::tolower(static_cast<unsigned char>(word[n-2]))))
        && count > 1) --count;
    return std::max(1, static_cast<int>(count));
}

// --- Rhyme detection: spelling-based ending match. ------------------------
// Two words rhyme if their final vowel-consonant tail (from the last vowel
// group onward) matches. Returns a stable group id per distinct tail.
inline std::string rhyme_tail(std::string_view word) {
    // keep letters only, lowercase
    std::string w;
    for (char c : word) if (std::isalpha(static_cast<unsigned char>(c)))
        w += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    if (w.empty()) return "";
    auto is_v = [](char c){ return c=='a'||c=='e'||c=='i'||c=='o'||c=='u'||c=='y'; };
    // find start of final vowel group
    size_t last_vowel_start = std::string::npos;
    for (size_t i = 0; i < w.size(); ++i) {
        if (is_v(w[i])) {
            if (last_vowel_start == std::string::npos || i > 0 && !is_v(w[i-1]))
                last_vowel_start = i;
        }
    }
    if (last_vowel_start == std::string::npos) return w; // no vowel -> whole word
    return w.substr(last_vowel_start);
}

inline Song analyze_song(const std::string& text) {
    Song song;
    // split into lines
    size_t i = 0, line_start = 0;
    auto push_line = [&](size_t end) {
        SongLine l;
        l.start_byte = line_start;
        l.text = text.substr(line_start, end - line_start);
        // trim trailing CR
        while (!l.text.empty() && (l.text.back() == '\r' || l.text.back() == '\n'))
            l.text.pop_back();
        // syllables: sum over word tokens
        auto toks = tokenize(l.text);
        for (auto& t : toks) if (is_word(t.cls)) l.syllables += syllable_count(t.text);
        if (l.syllables == 0 && !l.text.empty()) l.syllables = 0;
        song.lines.push_back(l);
    };
    while (i < text.size()) {
        if (text[i] == '\n') {
            push_line(i);
            ++i; line_start = i;
        } else if (text[i] == '\r') {
            push_line(i);
            ++i; if (i < text.size() && text[i] == '\n') ++i;
            line_start = i;
        } else ++i;
    }
    push_line(text.size());

    // rhyme grouping over last word of each non-blank line
    std::map<std::string, int> tail_group;
    int next_group = 0;
    for (auto& l : song.lines) {
        auto toks = tokenize(l.text);
        std::string last_word;
        for (auto& t : toks) if (is_word(t.cls)) last_word = t.text;
        if (last_word.empty()) { l.rhyme_group = -1; continue; }
        std::string tail = rhyme_tail(last_word);
        auto it = tail_group.find(tail);
        if (it == tail_group.end()) {
            tail_group[tail] = next_group;
            l.rhyme_group = next_group;
            ++next_group;
        } else {
            l.rhyme_group = it->second;
        }
    }
    song.groups = next_group;
    return song;
}

// --- Markdown line roles ---------------------------------------------------
inline MdRole md_detect(const std::string& raw) {
    // raw is one line (no newline)
    auto is_blank = [&](){
        for (char c : raw) if (!std::isspace(static_cast<unsigned char>(c))) return false;
        return true;
    };
    if (is_blank()) return MdRole::Blank;
    if (raw.substr(0,4) == "---" || raw.substr(0,3) == "***") return MdRole::Rule;
    if (raw.substr(0,2) == "# ") return MdRole::Heading1;
    if (raw.substr(0,3) == "## ") return MdRole::Heading2;
    if (raw.substr(0,4) == "### ") return MdRole::Heading3;
    if (raw.substr(0,5) == "#### ") return MdRole::Heading4;
    if (raw.substr(0,5) == "- [ ]" || raw.substr(0,5) == "- [x]" || raw.substr(0,5) == "- [X]")
        return (raw[3] == 'x' || raw[3] == 'X') ? MdRole::TodoChecked : MdRole::TodoOpen;
    if (raw.substr(0,1) == "`" && raw.size() >= 3) {
        bool fence = true;
        for (size_t k = 0; k < 3 && k < raw.size(); ++k) if (raw[k] != '`') fence = false;
        if (fence) return MdRole::CodeFence;
    }
    if (raw.substr(0,2) == "> ") return MdRole::Quote;
    if (raw.substr(0,2) == "- " || raw.substr(0,2) == "* ") return MdRole::ListItem;
    // bold+italic marker presence
    if (raw.find("***") != std::string::npos || raw.find("___") != std::string::npos)
        return MdRole::BoldItalic;
    return MdRole::Text;
}

inline std::vector<MdLine> analyze_markdown(const std::string& text) {
    std::vector<MdLine> out;
    size_t i = 0, start = 0;
    while (i < text.size()) {
        if (text[i] == '\n') {
            MdLine l; l.start_byte = start;
            l.text = text.substr(start, i - start);
            l.role = md_detect(l.text);
            out.push_back(l);
            ++i; start = i;
        } else if (text[i] == '\r') {
            MdLine l; l.start_byte = start;
            l.text = text.substr(start, i - start);
            l.role = md_detect(l.text);
            out.push_back(l);
            ++i; if (i < text.size() && text[i] == '\n') ++i;
            start = i;
        } else ++i;
    }
    MdLine l; l.start_byte = start;
    l.text = text.substr(start, i - start);
    l.role = md_detect(l.text);
    out.push_back(l);
    return out;
}

// --- Export: document -> markdown text (identity here; hook for future) ----
inline std::string export_markdown(const std::string& text) {
    return text;
}

// ===========================================================================
// THEMES — the 9 palettes. Data, not code. Each maps TokenClass -> ink.
// ===========================================================================
inline Rgb rgb(uint8_t r, uint8_t g, uint8_t b) { return Rgb{r,g,b,255}; }
inline Rgb rgb(uint8_t r, uint8_t g, uint8_t b, uint8_t a) { return Rgb{r,g,b,a}; }

// A default ink map shared by dark themes, overridden per theme.
inline std::map<TokenClass,Rgb> dark_ink() {
    return {
        {TokenClass::Noun,       rgb(214,158,132)},  // warm sand
        {TokenClass::Verb,       rgb(127,209,200)},  // teal
        {TokenClass::Adjective,  rgb(197,167,232)},  // violet
        {TokenClass::Adverb,     rgb(145,200,140)},  // green
        {TokenClass::Pronoun,    rgb(232,188,120)},  // gold
        {TokenClass::Preposition,rgb(150,160,190)},  // slate
        {TokenClass::Conjunction,rgb(150,160,190)},  // slate
        {TokenClass::Interjection,rgb(240,140,160)}, // rose
        {TokenClass::Determiner, rgb(150,160,190)},  // slate
        {TokenClass::Other,      rgb(180,190,210)},
        {TokenClass::Url,        rgb(120,190,255)},  // blue
        {TokenClass::Number,     rgb(255,180,120)},  // orange
        {TokenClass::Hashtag,    rgb(160,210,140)},  // lime
        {TokenClass::Email,      rgb(120,190,255)},  // blue
    };
}
inline std::map<TokenClass,Rgb> light_ink() {
    return {
        {TokenClass::Noun,       rgb(180,80,60)},
        {TokenClass::Verb,       rgb(30,130,120)},
        {TokenClass::Adjective,  rgb(120,70,180)},
        {TokenClass::Adverb,     rgb(60,130,60)},
        {TokenClass::Pronoun,    rgb(170,120,30)},
        {TokenClass::Preposition,rgb(90,100,130)},
        {TokenClass::Conjunction,rgb(90,100,130)},
        {TokenClass::Interjection,rgb(200,60,90)},
        {TokenClass::Determiner, rgb(90,100,130)},
        {TokenClass::Other,      rgb(70,80,100)},
        {TokenClass::Url,        rgb(40,110,200)},
        {TokenClass::Number,     rgb(200,110,40)},
        {TokenClass::Hashtag,    rgb(80,150,60)},
        {TokenClass::Email,      rgb(40,110,200)},
    };
}

inline Theme make_theme(ThemeId id) {
    Theme t; t.id = id; t.name = theme_name(id);
    switch (id) {
        case ThemeId::Classic:
            t.bg = rgb(15,15,18); t.text = rgb(232,232,235);
            t.muted = rgb(150,153,162); t.accent = rgb(127,209,200);
            t.selection = rgb(127,209,200,60); t.ink = dark_ink(); break;
        case ThemeId::Blueprint:
            t.bg = rgb(13,22,42); t.text = rgb(200,215,240);
            t.muted = rgb(120,140,180); t.accent = rgb(90,160,255);
            t.selection = rgb(90,160,255,60); t.ink = dark_ink();
            t.ink[TokenClass::Noun] = rgb(150,190,255);
            t.ink[TokenClass::Verb] = rgb(120,255,220); break;
        case ThemeId::Midnight:
            t.bg = rgb(8,8,14); t.text = rgb(200,200,220);
            t.muted = rgb(110,110,130); t.accent = rgb(180,140,255);
            t.selection = rgb(180,140,255,60); t.ink = dark_ink();
            t.ink[TokenClass::Adjective] = rgb(200,160,255); break;
        case ThemeId::Paper:
            t.bg = rgb(248,245,238); t.text = rgb(54,48,42);
            t.muted = rgb(140,132,120); t.accent = rgb(180,80,60);
            t.selection = rgb(180,80,60,25); t.ink = light_ink(); break;
        case ThemeId::Sepia:
            t.bg = rgb(240,228,202); t.text = rgb(78,58,40);
            t.muted = rgb(150,130,100); t.accent = rgb(170,100,50);
            t.selection = rgb(170,100,50,25); t.ink = light_ink();
            t.ink[TokenClass::Noun] = rgb(150,70,30); break;
        case ThemeId::Terminal:
            t.bg = rgb(8,18,12); t.text = rgb(140,230,160);
            t.muted = rgb(80,140,100); t.accent = rgb(140,230,160);
            t.selection = rgb(140,230,160,40); t.ink = dark_ink();
            for (auto& [k,v] : t.ink) v = rgb(140,230,160); // monochrome green
            t.ink[TokenClass::Url] = rgb(180,255,200);
            t.ink[TokenClass::Number] = rgb(200,255,180); break;
        case ThemeId::Ocean:
            t.bg = rgb(10,20,32); t.text = rgb(190,220,240);
            t.muted = rgb(100,140,170); t.accent = rgb(80,180,230);
            t.selection = rgb(80,180,230,50); t.ink = dark_ink();
            t.ink[TokenClass::Noun] = rgb(120,200,240);
            t.ink[TokenClass::Verb] = rgb(100,230,200); break;
        case ThemeId::Forest:
            t.bg = rgb(12,20,16); t.text = rgb(200,230,200);
            t.muted = rgb(100,150,110); t.accent = rgb(140,210,130);
            t.selection = rgb(140,210,130,45); t.ink = dark_ink();
            t.ink[TokenClass::Noun] = rgb(160,220,150);
            t.ink[TokenClass::Adjective] = rgb(200,230,140); break;
        case ThemeId::Flexoki:
            t.bg = rgb(28,27,25); t.text = rgb(232,228,217);
            t.muted = rgb(130,124,110); t.accent = rgb(58,148,214);
            t.selection = rgb(58,148,214,50); t.ink = dark_ink();
            t.ink[TokenClass::Noun] = rgb(214,132,103);
            t.ink[TokenClass::Verb] = rgb(64,156,140);
            t.ink[TokenClass::Adjective] = rgb(190,140,200); break;
    }
    return t; // exhaustive over ThemeId
}

inline Theme theme_by_id(ThemeId id) { return make_theme(id); }

// All themes, in display order.
inline std::vector<Theme> all_themes() {
    return { make_theme(ThemeId::Classic), make_theme(ThemeId::Blueprint),
             make_theme(ThemeId::Midnight), make_theme(ThemeId::Paper),
             make_theme(ThemeId::Sepia), make_theme(ThemeId::Terminal),
             make_theme(ThemeId::Ocean), make_theme(ThemeId::Forest),
             make_theme(ThemeId::Flexoki) };
}

} // namespace writer
#endif // MUSE_WRITER_H
