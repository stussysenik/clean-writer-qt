// writer_web — build a Document, transpile it to a standalone page, emit.
//
// The C++ side owns the document and the transformation. The emitted page is
// the product: a distraction-free writer whose analysis logic is a transpiled
// copy of the engine. No CDN, no build step, no runtime.
#include <cstdlib>
#include <fstream>
#include <iostream>

#include "muse/writer.h"
#include "muse/writer_emit.h"

using namespace writer;

// A small opening document that shows off the engine: prose + a heading, a
// todo list, a code fence, a quote, and a couplet for rhyme mode.
static Document demo_doc() {
    Document d;
    d.theme = ThemeId::Classic;
    d.text =
        "# Untitled\n\n"
        "The quiet garden holds its breath at dawn. A single ember of light "
        "grows across the silent field, and the world feels both vast and "
        "hollow, like a mirror waiting for a face.\n\n"
        "- [ ] write the opening line\n"
        "- [ ] let the rhythm find itself\n"
        "- [x] breathe\n\n"
        "```\n"
        "the tide returns\n"
        "the tide returns again\n"
        "```\n\n"
        "> grace grows where attention lingers\n";
    d.set_caret(d.text.size());
    return d;
}

int main(int argc, char** argv) {
    Document d;
    // Optional: read document text from a file argument.
    if (argc > 1) {
        std::ifstream f(argv[1]);
        if (f) {
            std::string content((std::istreambuf_iterator<char>(f)),
                                std::istreambuf_iterator<char>());
            d.text = content;
            d.set_caret(d.text.size());
        } else {
            std::cerr << "cannot read " << argv[1] << "\n";
            return 1;
        }
    } else {
        d = demo_doc();
    }
    if (argc > 2) {
        // theme by index 0..8
        int idx = std::atoi(argv[2]);
        if (idx < 0) idx = 0;
        if (idx > 8) idx = 8;
        d.theme = static_cast<ThemeId>(idx);
    }

    std::string html = emit_writer_html(d);

    const char* out_env = std::getenv("MUSE_OUT");
    std::string out = out_env ? out_env : "dist/index.html";
    std::ofstream f(out);
    if (!f) { std::cerr << "cannot write " << out << "\n"; return 1; }
    f << html;

    std::cout << "emitted " << out << " (" << html.size() << " bytes)\n";
    return 0;
}
