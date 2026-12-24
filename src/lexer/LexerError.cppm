module;
#include <string>
export module junopl.lexer.error;
import junopl.diagnostics.diagnostic;
import junopl.common.location;
namespace JunoPL {
export class LexerError {
  public:
    enum class Type { FileReadError, InvalidCharacter, UnclosedToken };
    LexerError(int fileId, Type type, int line, int column,
               const std::string &message)
        : mFileId(fileId), mType(type), mLine(line), mColumn(column),
          mMessage(message) {}

    // Kept for callers that have no file identity yet.
    LexerError(Type type, int line, int column, const std::string &message)
        : LexerError(-1, type, line, column, message) {}

    Type type() const { return mType; }
    int fileId() const { return mFileId; }
    int line() const { return mLine; }
    int column() const { return mColumn; }
    const std::string &message() const { return mMessage; }

    Diagnostic toDiagnostic() const {
        return Diagnostic{mMessage,
                          SourceLocation{mLine, mColumn, mColumn},
                          Diagnostic::Severity::Error,
                          mFileId};
    }

  private:
    int mFileId;
    Type mType;
    int mLine;
    int mColumn;
    std::string mMessage;
};
}
