module;
#include <cstddef>
#include <string_view>
#include <vector>
module junopl.lsp.position;
import junopl.diagnostics.sourcefile;

namespace JunoPL {
namespace {
struct DecodedChar {
    std::size_t length;
    unsigned int codePoint;
};

bool isContinuation(unsigned char byte) { return (byte & 0xC0) == 0x80; }

DecodedChar decodeUtf8(std::string_view line, std::size_t start) {
    const auto b0 = static_cast<unsigned char>(line[start]);
    if (b0 < 0x80) {
        return {1, b0};
    }

    if (b0 >= 0xC2 && b0 <= 0xDF && start + 1 < line.size()) {
        const auto b1 = static_cast<unsigned char>(line[start + 1]);
        if (isContinuation(b1)) {
            const unsigned int codePoint =
                (static_cast<unsigned int>(b0 & 0x1F) << 6) | (b1 & 0x3F);
            return {2, codePoint};
        }
    }

    if (b0 >= 0xE0 && b0 <= 0xEF && start + 2 < line.size()) {
        const auto b1 = static_cast<unsigned char>(line[start + 1]);
        const auto b2 = static_cast<unsigned char>(line[start + 2]);
        if (isContinuation(b1) && isContinuation(b2)) {
            const unsigned int codePoint =
                (static_cast<unsigned int>(b0 & 0x0F) << 12) |
                (static_cast<unsigned int>(b1 & 0x3F) << 6) | (b2 & 0x3F);
            if (codePoint >= 0x800 &&
                !(codePoint >= 0xD800 && codePoint <= 0xDFFF)) {
                return {3, codePoint};
            }
        }
    }

    if (b0 >= 0xF0 && b0 <= 0xF4 && start + 3 < line.size()) {
        const auto b1 = static_cast<unsigned char>(line[start + 1]);
        const auto b2 = static_cast<unsigned char>(line[start + 2]);
        const auto b3 = static_cast<unsigned char>(line[start + 3]);
        if (isContinuation(b1) && isContinuation(b2) && isContinuation(b3)) {
            const unsigned int codePoint =
                (static_cast<unsigned int>(b0 & 0x07) << 18) |
                (static_cast<unsigned int>(b1 & 0x3F) << 12) |
                (static_cast<unsigned int>(b2 & 0x3F) << 6) | (b3 & 0x3F);
            if (codePoint >= 0x10000 && codePoint <= 0x10FFFF) {
                return {4, codePoint};
            }
        }
    }

    // Invalid UTF-8: consume one byte as a replacement character so callers
    // still make progress and round-tripping does not loop or overrun.
    return {1, 0xFFFD};
}

bool hasLine(const SourceLines &lines, int line) {
    return line >= 0 && static_cast<std::size_t>(line) < lines.size();
}
} // namespace

int byteColumnToUtf16(std::string_view line, int byteColumn) {
    if (byteColumn <= 0) {
        return 0;
    }

    const auto target = static_cast<std::size_t>(byteColumn) > line.size()
                            ? line.size()
                            : static_cast<std::size_t>(byteColumn);
    std::size_t offset = 0;
    int units = 0;
    while (offset < target) {
        const DecodedChar decoded = decodeUtf8(line, offset);
        if (offset + decoded.length > target) {
            break;
        }
        units += decoded.codePoint > 0xFFFF ? 2 : 1;
        offset += decoded.length;
    }
    return units;
}

int utf16ColumnToByte(std::string_view line, int utf16Column) {
    if (utf16Column <= 0) {
        return 0;
    }

    std::size_t offset = 0;
    int units = 0;
    while (offset < line.size()) {
        const DecodedChar decoded = decodeUtf8(line, offset);
        const int width = decoded.codePoint > 0xFFFF ? 2 : 1;
        if (units + width > utf16Column) {
            break;
        }
        units += width;
        offset += decoded.length;
        if (units == utf16Column) {
            break;
        }
    }
    return static_cast<int>(offset);
}

int byteColumnToUtf16(const SourceLines &lines, int line, int byteColumn) {
    if (!hasLine(lines, line)) {
        return 0;
    }
    return byteColumnToUtf16(lines[static_cast<std::size_t>(line)], byteColumn);
}

int utf16ColumnToByte(const SourceLines &lines, int line, int utf16Column) {
    if (!hasLine(lines, line)) {
        return 0;
    }
    return utf16ColumnToByte(lines[static_cast<std::size_t>(line)],
                             utf16Column);
}

int byteColumnToUtf16(const SourceFile &file, int line, int byteColumn) {
    return byteColumnToUtf16(file.sourceLines, line, byteColumn);
}

int utf16ColumnToByte(const SourceFile &file, int line, int utf16Column) {
    return utf16ColumnToByte(file.sourceLines, line, utf16Column);
}

int byteColumnToUtf16(const std::vector<SourceFile> &files, int fileId,
                      int line, int byteColumn) {
    if (fileId < 0 || static_cast<std::size_t>(fileId) >= files.size()) {
        return 0;
    }
    return byteColumnToUtf16(files[static_cast<std::size_t>(fileId)], line,
                             byteColumn);
}

int utf16ColumnToByte(const std::vector<SourceFile> &files, int fileId,
                      int line, int utf16Column) {
    if (fileId < 0 || static_cast<std::size_t>(fileId) >= files.size()) {
        return 0;
    }
    return utf16ColumnToByte(files[static_cast<std::size_t>(fileId)], line,
                             utf16Column);
}
}