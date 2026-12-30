module;
#include <string_view>
#include <vector>
export module junopl.lsp.position;
export import junopl.diagnostics.sourcefile;

export namespace JunoPL {
/**
Converts a 0-based UTF-8 byte column in `line` to a 0-based UTF-16 code unit
column. Columns past the end of the line are clamped to the line length. A byte
column inside a multi-byte character is rounded down to that character's start.
*/
int byteColumnToUtf16(std::string_view line, int byteColumn);

/**
Converts a 0-based UTF-16 code unit column in `line` to a 0-based UTF-8 byte
column. Columns past the end of the line are clamped to the line length. A
column inside a surrogate pair is rounded down to that character's start.
*/
int utf16ColumnToByte(std::string_view line, int utf16Column);

int byteColumnToUtf16(const SourceLines &lines, int line, int byteColumn);
int utf16ColumnToByte(const SourceLines &lines, int line, int utf16Column);

int byteColumnToUtf16(const SourceFile &file, int line, int byteColumn);
int utf16ColumnToByte(const SourceFile &file, int line, int utf16Column);

int byteColumnToUtf16(const std::vector<SourceFile> &files, int fileId,
                      int line, int byteColumn);
int utf16ColumnToByte(const std::vector<SourceFile> &files, int fileId,
                      int line, int utf16Column);
}
