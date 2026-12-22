#include "doctest.h"
#include <exception>
#include <string>
#include <vector>

import junopl.lexer;
import junopl.lexer.tokens;
import junopl.parser;
import junopl.tests.filehandler;

namespace {

// Representative sources covering every grammar construct. Every prefix of
// each source must lex and parse without throwing, aborting, or producing an
// unbounded number of diagnostics: an editor buffer is a prefix of the final
// file at every keystroke, including mid-token and mid-construct states.
const std::vector<std::string> kFixtures = {
    "program test; import \"utils.juno\"; var x = 5; list nums = [1, 2, 3];",
    "program test; on start() { do Game.delay(5); var x = Math.random(0, 1); "
    "if (x > 0) { do Game.display(\"hi\"); } elif (x == 0) { x -= 1; } else "
    "{ x *= 2; } }",
    "program test; expr add(a, b) a + b ? 1 else 2; "
    "instr greet(name) { do Game.display(name); }",
    "program test; on update() { list a = [1, 2]; a[0] = 3; for i from 0 to "
    "10 by 1 { repeat 2 { while (i < 5) { break; } } } }",
    "program test; on message(a, b) { do inline greet(a); do greet(b); "
    "emit ev(a, b) to script; emit ev() to craft; emit ev() to nearby; }",
    "program test; receive 10809(a, b) { do Game.display(a); }",
    "program test; /* block comment */ on start() { // line comment\n"
    "    do Game.display(\"text \\\"quoted\\\"\"); }",
    "program test; var x = Math.abs(1, 2); var y = list.foo(1, 2); "
    "var z = a[0] + -1 * (2 - 3);",
    "program test; on start() { do Game.delay(",
    "program test; var x = Math.abs(",
    "program test; var x = f(",
};

void checkAllPrefixes(const std::string &source) {
    for (std::size_t length = 0; length <= source.size(); ++length) {
        const std::string prefix = source.substr(0, length);
        try {
            JunoPL::Tests::FileHandlerTest fileHandler(prefix);
            JunoPL::Lexer lexer;
            auto lexOutput = lexer.tokenize(fileHandler);

            JunoPL::Parser parser;
            auto parseOutput = parser.parse(lexOutput.tokens);

            const std::size_t diagnostics =
                lexOutput.errors.size() + parseOutput.errors.size();
            const std::size_t bound = lexOutput.tokens.size() + 4;
            CHECK_MESSAGE(diagnostics <= bound,
                          "prefix length ", length, " produced ", diagnostics,
                          " diagnostics for ", lexOutput.tokens.size(),
                          " tokens: '", prefix, "'");
        } catch (const std::exception &error) {
            FAIL_CHECK("prefix length " << length << " threw: " << error.what()
                                        << "\nprefix: '" << prefix << "'");
        } catch (...) {
            FAIL_CHECK("prefix length " << length
                                        << " threw a non-std exception\nprefix: '"
                                        << prefix << "'");
        }
    }
}

} // namespace

TEST_CASE("Prefix Truncation - no crashes and bounded diagnostics") {
    for (const std::string &source : kFixtures) {
        checkAllPrefixes(source);
    }
}
