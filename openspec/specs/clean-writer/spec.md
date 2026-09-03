# Spec: Clean Writer — C++ / Slint transpiler stack

## Thesis

Clean Writer is a distraction-free writing app. We re-implement the product
(`stussysenik/clean-writer`) as a **C++ transpiler monorepo**: one pure engine
owns every key character and every analysis; the UI is a thin rendering seam
that the engine transpiles into. Web-first (emitted standalone HTML), with a
Slint native target from the same engine.

The engine is the source of truth. A target is a pure function of engine state.
Adding a target never touches the engine. Adding an engine feature reaches every
target for free.

## Architecture — engine / transpiler / target

```
┌─────────────────────────────────────────────────────────────┐
│  ENGINE  (src/kernel) — pure C++, zero UI deps, tested      │
│  Document · Tokenizer · POS · Themes · Stats · Song · Export│
└───────────┬──────────────────────────────┬──────────────────┘
            │ transpile                    │ transpile
   ┌────────▼─────────┐          ┌────────▼─────────┐
   │ WEB TARGET       │          │ SLINT TARGET     │
   │ emit → HTML page │          │ .slint + C++     │
   │ (web-first)      │          │ (native desktop) │
   └──────────────────┘          └──────────────────┘
```

**Engine** (`muse/writer.h`): immutable-ish data + pure functions.
- `Document`: text + caret + typewriter flag + theme id. The model.
- `tokenize()`: UTF-8 grapheme-aware split into `Token` (word / space / punct).
- `classify()`: POS + regex categories (url/number/hashtag/email). Deterministic.
- `Theme`: 9 palettes (Classic, Blueprint, Midnight, Paper, Sepia, Terminal,
  Ocean, Forest, Flexoki) — each maps a token class to a color.
- `Stats`: words, chars, sentences, reading time, per-class counts.
- `Song`: syllable count per line, rhyme-group detection (CMU-inspired ending
  phoneme via spelling heuristic), per-line density.
- `Markdown`: heading / todo / code-fence / bold-italic detection.
- `Export`: serialize to `.md` text.

**Web transpiler** (`muse/writer_emit.h`): `Document + Theme → complete
standalone HTML string`. The page embeds a **transpiled copy of the engine's
analysis in JS** so live typing/highlighting/stats work offline, zero runtime.
One source of truth, two renderings of it. Size-gated ≤30MB (page is KB).

**Slint target** (`apps/writer_slint`): `.slint` UI, C++ backend calls the same
engine. The `.slint` is the view; the engine is fed by property bindings.

## Determinism / laws

- Closed enums only (`TokenClass`, `ThemeId`). Exhaustive switches — the
  compiler is the gate. An unhandled class is a compile error, not a silent
  default. `primitive_type`-style exhaustive dispatch, same as `ir.h`.
- Analysis is a pure function of (Document, Theme). Same input → same output on
  every target. No wall clock, no global state in the engine.
- `Refusal` (from `json.h`) for fallible ops — never throw across a boundary.
- UTF-8 throughout. Grapheme-aware where it counts (caret, word count).
- Aviation law: every target build that fails exits non-zero. Size ≤30MB gated.

## 30MB physical constraint

Every deliverable (emitted page, any wasm/native binary, the Slint app) is
measured; the build refuses anything over the budget. The static HTML page is
kilobytes. The gate is in `scripts/build.sh`.

## File layout

```
openspec/specs/clean-writer/spec.md    # this file — source of truth
src/kernel/include/muse/writer.h        # ENGINE (interface + most impl)
src/kernel/include/muse/writer_emit.h   # WEB TRANSPILER (doc+theme -> HTML)
src/kernel/include/muse/port.h          # PORT UTILITY (find available port)
tests/test_writer.cpp                   # engine gate
tests/test_port.cpp                     # port-utility gate
apps/writer_web/main.cpp                # web target: build doc, emit page
apps/writer_serve/main.cpp              # static server (uses port.h)
apps/writer_slint/main.cpp              # slint target: native app (next)
scripts/build.sh                        # size-gated build
dist/index.html                         # emitted web deliverable
```

## Work breakdown

1. ✅ Engine: Document + tokenize + classify (POS + regex cats) + themes + stats.
2. ✅ Engine: song (syllables + rhyme) + markdown detection + export.
3. ✅ Engine gate green (test_writer.cpp, exit 0).
4. ✅ Web transpiler: emit standalone interactive HTML with transpiled JS analysis
   (writer_emit.h — lexicon + 9 themes emitted as data; analysis logic ported).
5. ✅ writer_web app + build + verify page renders & is interactive.
   - writer_serve: static server on an available port (port.h — preferred, else
     random free port), proven on both paths (test_port.cpp).
6. ⏳ Slint native target (apps/writer_slint).

## Non-goals (this pass)

- No cloud/sync backend (offline-first is a feature).
- No full CMU dictionary (spelling-heuristic rhyme is the v1; swappable).
- No account system. Local-first: the document is the unit of value.
