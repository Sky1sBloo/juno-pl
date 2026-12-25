module;
#include <string>
#include <utility>
export module junopl.diagnostics.diagnostic;
import junopl.common.location;

namespace JunoPL {
export struct Diagnostic {
    enum class Severity { Error, Warning, Note };
    std::string message;
    SourceLocation loc;
    Severity severity = Severity::Error;
    std::string code = "";
    int fileId = -1;

    Diagnostic(std::string message, SourceLocation loc,
               Severity severity = Severity::Error, std::string code = "",
               int fileId = -1)
        : message(std::move(message)), loc(loc), severity(severity),
          code(std::move(code)),
          fileId(fileId >= 0 ? fileId : loc.fileId) {}
};
}