module;
#include <filesystem>
#include <ostream>
#include <string>
export module junopl.diagnostics;

import junopl.common.location;
import junopl.sourceprovider.error;
import junopl.diagnostics.diagnostic;
export import junopl.diagnostics.sourcefile;

export namespace JunoPL {

std::string severityLabel(Diagnostic::Severity severity);

/**
Print a single diagnostic with file:line:col, a source snippet, and a caret
pointing at the offending columns. An empty `sourceLines`, an invalid
location, or a line outside the buffer prints the header only.
 */
void printDiagnostic(std::ostream &out, const std::filesystem::path &path,
                     const SourceLines &sourceLines,
                     Diagnostic::Severity severity, const SourceLocation &loc,
                     const std::string &message);

/** Print a structured diagnostic using its own severity and location. */
void printDiagnostic(std::ostream &out, const std::filesystem::path &path,
                     const SourceLines &sourceLines,
                     const Diagnostic &diagnostic);

void printFileError(std::ostream &out, const std::filesystem::path &path,
                    const SourceError &error);
} // namespace JunoPL
