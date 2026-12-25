module;
#include <algorithm>
#include <filesystem>
#include <memory>
#include <string>
#include <system_error>
#include <utility>
#include <variant>
#include <vector>
module junopl.moduleloader;

import junopl.common.location;
import junopl.filehandler;
import junopl.lexer;
import junopl.parser;
import junopl.diagnostics.diagnostic;
import junopl.diagnostics.sourcefile;

namespace fs = std::filesystem;

namespace {
// Absolute, normalized spelling of `p`, used as the identity of a module for
// the cycle and already-processed checks: "util.juno", "./util.juno" and
// "../lib/util.juno" must all map to the same key.
fs::path normalizePath(const fs::path &p) {
    std::error_code ec;
    fs::path abs = p.is_absolute() ? p : fs::absolute(p, ec);
    if (ec) {
        abs = p;
    }
    fs::path normalized = fs::weakly_canonical(abs, ec);
    if (ec) {
        return abs.lexically_normal();
    }
    return normalized;
}
} // namespace

namespace JunoPL {
ModuleLoader::Result ModuleLoader::load(const fs::path &entry) {
    mResult = Result{};
    mFileIds.clear();
    mProcessed.clear();
    mChain.clear();

    processModule(normalizePath(entry));
    return std::move(mResult);
}

int ModuleLoader::fileIdFor(const fs::path &canonicalPath) {
    const std::string key = canonicalPath.string();
    auto found = mFileIds.find(key);
    if (found != mFileIds.end()) {
        return found->second;
    }
    const int fileId = static_cast<int>(mResult.files.size());
    mResult.files.push_back(SourceFile{canonicalPath, {}});
    mFileIds.emplace(key, fileId);
    return fileId;
}

void ModuleLoader::addFileError(int fileId, const fs::path &path,
                                const FileHandlerError &error) {
    std::string message =
        "cannot access file '" + path.string() + "': " + error.message();
    if (!error.osMessage.empty()) {
        message += " (" + error.osMessage + ")";
    }
    mResult.diagnostics.push_back(Diagnostic{
        std::move(message), SourceLocation{}, Diagnostic::Severity::Error, "",
        fileId});
}

void ModuleLoader::processModule(const fs::path &canonicalPath) {
    const int fileId = fileIdFor(canonicalPath);
    mChain.push_back(canonicalPath);
    // Mark the module as attempted up front so a failure is not retried when
    // another module imports it; the failure diagnostics stay in the result.
    mProcessed.insert(canonicalPath.string());

    [&]() {
        auto fileResult = FileHandler::open(canonicalPath);
        if (!fileResult.has_value()) {
            addFileError(fileId, canonicalPath, fileResult.error());
            return;
        }
        auto &fileHandler = *fileResult;

        // Read source once so every diagnostic can show a source snippet.
        auto linesResult = FileHandler::readLines(canonicalPath);
        if (!linesResult.has_value()) {
            addFileError(fileId, canonicalPath, linesResult.error());
            return;
        }
        mResult.files.at(fileId).sourceLines = std::move(*linesResult);

        Lexer lexer;
        auto lexOutput = lexer.tokenize(fileHandler, fileId);
        for (const auto &err : lexOutput.errors) {
            mResult.diagnostics.push_back(err.toDiagnostic());
        }

        // For parsing even after lexer errors so a partial AST is still recovered.
        Parser parser;
        auto output = parser.parse(lexOutput.tokens, fileId);
        for (const auto &err : output.errors) {
            mResult.diagnostics.push_back(err.toDiagnostic());
        }
        if (!output.root) {
            return;
        }

        // Collect the imports before merging: merge() drops ImportNode
        // entries, and each import path is relative to this file.
        std::vector<ImportNode> imports;
        for (auto &node : output.root->body) {
            if (const auto *importNode = std::get_if<ImportNode>(&node)) {
                imports.push_back(*importNode);
            }
        }

        if (!mResult.root) {
            // Only the entry file reaches this branch: the root carries its
            // program name and location, its declarations arrive by merge.
            mResult.root = std::make_unique<RootNode>();
            mResult.root->programName = std::move(output.root->programName);
            mResult.root->loc = output.root->loc;
        }

        const fs::path baseDir = canonicalPath.parent_path();
        for (const auto &importNode : imports) {
            // Prefer the path relative to the importing file, then the
            // cwd-relative spelling the user may have written.
            fs::path candidate = baseDir / importNode.path;
            if (!FileHandler::exists(candidate)) {
                std::error_code ec;
                fs::path cwdRelative = fs::absolute(importNode.path, ec);
                if (!ec && FileHandler::exists(cwdRelative)) {
                    candidate = cwdRelative;
                }
            }
            const fs::path importPath = normalizePath(candidate);
            const int targetFileId = fileIdFor(importPath);
            mResult.imports.push_back(
                ImportEdge{fileId, importNode.loc, targetFileId,
                           importNode.path});

            if (std::find(mChain.begin(), mChain.end(), importPath) !=
                mChain.end()) {
                std::string cycle;
                for (const auto &step : mChain) {
                    cycle += step.string() + " -> ";
                }
                cycle += importPath.string();
                mResult.diagnostics.push_back(
                    Diagnostic{"import cycle: " + cycle, importNode.loc,
                               Diagnostic::Severity::Error, "", fileId});
                continue;
            }
            if (mProcessed.contains(importPath.string())) {
                continue; // already loaded or attempted (include-once)
            }
            processModule(importPath);
        }

        mResult.root->merge(std::move(*output.root)); // drops ImportNodes
    }();
    mChain.pop_back();
}
}
