module;
export module junopl.common.location;

namespace JunoPL {
/**
Position in the source file, mirroring the fields the lexer attaches to
tokens. Columns are UTF-8 byte offsets and token spans are half-open
[start, end). A default constructed location (line == -1) means "unknown".
 */
export struct SourceLocation {
    int line = -1;
    int colStart = -1;
    int colEnd = -1;
    int fileId = -1;

    bool isValid() const { return line >= 0; }
};

/**
Half-open source extent within one file. `start` and `end` are locations in
the file identified by `fileId`; an invalid `end` means the range is open.
 */
export struct SourceRange {
    int fileId = -1;
    SourceLocation start;
    SourceLocation end;
};
}
