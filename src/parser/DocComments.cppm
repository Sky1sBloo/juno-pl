module;
#include <string>

export module junopl.parser.docs;
export import junopl.lexer.tokens;

namespace JunoPL {
/**
Normalizes a captured comment into documentation text. Line comments have
their optional leading space removed; block comments have surrounding
whitespace and leading `*` markers stripped per line.
 */
export std::string normalizeComment(const Comment &comment);
}
