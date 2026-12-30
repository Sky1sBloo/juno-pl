#include "doctest.h"
#include <string>
#include <utility>
#include <vector>

import junopl.diagnostics.sourcefile;
import junopl.lsp.position;

TEST_CASE("Byte and UTF-16 columns convert for ASCII") {
    const std::string line = "abc";
    for (int col = 0; col <= 3; ++col) {
        CHECK(JunoPL::byteColumnToUtf16(line, col) == col);
        CHECK(JunoPL::utf16ColumnToByte(line, col) == col);
    }
    CHECK(JunoPL::byteColumnToUtf16(line, 99) == 3);
    CHECK(JunoPL::utf16ColumnToByte(line, 99) == 3);
    CHECK(JunoPL::byteColumnToUtf16(line, -1) == 0);
    CHECK(JunoPL::utf16ColumnToByte(line, -1) == 0);
}

TEST_CASE("Byte and UTF-16 columns convert for multi-byte UTF-8") {
    // a(1 byte) é(2 bytes) 中(3 bytes) 😀(4 bytes, 2 UTF-16 units)
    const std::string line = "aé中😀";
    const std::vector<std::pair<int, int>> columns = {
        {0, 0}, {1, 1}, {3, 2}, {6, 3}, {10, 5},
    };
    for (const auto &[byteCol, utf16Col] : columns) {
        CHECK(JunoPL::byteColumnToUtf16(line, byteCol) == utf16Col);
        CHECK(JunoPL::utf16ColumnToByte(line, utf16Col) == byteCol);
    }

    // A column inside a multi-byte character rounds down to its start.
    CHECK(JunoPL::byteColumnToUtf16(line, 2) == 1);
    CHECK(JunoPL::byteColumnToUtf16(line, 5) == 2);
    // A column inside the emoji surrogate pair rounds down to its start.
    CHECK(JunoPL::utf16ColumnToByte(line, 4) == 6);
}

TEST_CASE("Byte and UTF-16 columns convert through SourceLines") {
    JunoPL::SourceLines lines = {"first", "é😀"};
    CHECK(JunoPL::byteColumnToUtf16(lines, 1, 2) == 1);
    CHECK(JunoPL::byteColumnToUtf16(lines, 1, 6) == 3);
    CHECK(JunoPL::utf16ColumnToByte(lines, 1, 3) == 6);
    CHECK(JunoPL::byteColumnToUtf16(lines, 99, 1) == 0);
    CHECK(JunoPL::utf16ColumnToByte(lines, -1, 1) == 0);

    std::vector<JunoPL::SourceFile> files = {
        {"first", {"first"}},
        {"second", {"é😀"}},
    };
    CHECK(JunoPL::byteColumnToUtf16(files, 1, 0, 6) == 3);
    CHECK(JunoPL::utf16ColumnToByte(files, 1, 0, 3) == 6);
    CHECK(JunoPL::byteColumnToUtf16(files, 9, 0, 1) == 0);
}
