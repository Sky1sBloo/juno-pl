module;
#include <cctype>
#include <cstddef>
#include <string>
#include <utility>
#include <vector>
module junopl.parser.docs;
import junopl.lexer.tokens;

namespace JunoPL {
namespace {
bool isSpace(char c) {
    return std::isspace(static_cast<unsigned char>(c)) != 0;
}

void trimRight(std::string &text) {
    while (!text.empty() && isSpace(text.back())) {
        text.pop_back();
    }
}

void trimLeft(std::string &text) {
    std::size_t pos = 0;
    while (pos < text.size() && isSpace(text[pos])) {
        ++pos;
    }
    text.erase(0, pos);
}

std::string normalizeLineComment(std::string text) {
    trimRight(text);
    if (!text.empty() && text.front() == ' ') {
        text.erase(text.begin());
    }
    return text;
}

std::string normalizeBlockComment(const std::string &text) {
    std::vector<std::string> lines;
    std::size_t start = 0;
    while (start <= text.size()) {
        std::size_t end = text.find('\n', start);
        if (end == std::string::npos) {
            end = text.size();
        }
        std::string line = text.substr(start, end - start);
        trimRight(line);
        trimLeft(line);
        if (!line.empty() && line.front() == '*') {
            line.erase(line.begin());
            if (!line.empty() && line.front() == ' ') {
                line.erase(line.begin());
            }
        }
        lines.push_back(std::move(line));
        if (end == text.size()) {
            break;
        }
        start = end + 1;
    }

    while (!lines.empty() && lines.front().empty()) {
        lines.erase(lines.begin());
    }
    while (!lines.empty() && lines.back().empty()) {
        lines.pop_back();
    }

    std::string result;
    for (std::size_t i = 0; i < lines.size(); ++i) {
        if (i > 0) {
            result.push_back('\n');
        }
        result += lines[i];
    }
    return result;
}
} // namespace

std::string normalizeComment(const Comment &comment) {
    if (comment.kind == Comment::Kind::LINE) {
        return normalizeLineComment(comment.text);
    }
    return normalizeBlockComment(comment.text);
}
}
