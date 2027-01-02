module;

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstddef>
#include <exception>
#include <filesystem>
#include <iterator>
#include <json.hpp>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <unordered_map>
#include <utility>
#include <vector>

module junopl.lsp.server;

import junopl.common.path;
import junopl.config;
import junopl.diagnostics.diagnostic;
import junopl.diagnostics.sourcefile;
import junopl.filesystemsource;
import junopl.lsp.completion;
import junopl.lsp.position;
import junopl.lsp.symbols;
import junopl.lsp.transport;
import junopl.moduleloader;
import junopl.overlaysource;
import junopl.semantic;

namespace JunoPL::Lsp {
namespace {
constexpr int kParseError = -32700;
constexpr int kInvalidRequest = -32600;
constexpr int kMethodNotFound = -32601;
constexpr std::chrono::milliseconds kDebounceInterval{50};

int hexValue(char ch) {
    if (ch >= '0' && ch <= '9') {
        return ch - '0';
    }
    if (ch >= 'a' && ch <= 'f') {
        return ch - 'a' + 10;
    }
    if (ch >= 'A' && ch <= 'F') {
        return ch - 'A' + 10;
    }
    return -1;
}

std::string percentDecode(std::string_view value) {
    std::string decoded;
    decoded.reserve(value.size());
    for (std::size_t i = 0; i < value.size(); ++i) {
        if (value[i] == '%' && i + 2 < value.size()) {
            const int high = hexValue(value[i + 1]);
            const int low = hexValue(value[i + 2]);
            if (high >= 0 && low >= 0) {
                decoded.push_back(static_cast<char>((high << 4) | low));
                i += 2;
                continue;
            }
        }
        decoded.push_back(value[i]);
    }
    return decoded;
}

std::optional<std::filesystem::path> pathFromUri(std::string_view uri) {
    constexpr std::string_view prefix = "file://";
    if (!uri.starts_with(prefix)) {
        return std::nullopt;
    }
    std::string_view rest = uri.substr(prefix.size());
    if (rest.starts_with("localhost/")) {
        rest.remove_prefix(std::string_view("localhost").size());
    }
    std::string decoded = percentDecode(rest);
#ifdef _WIN32
    if (decoded.size() >= 3 && decoded[0] == '/' &&
        std::isalpha(static_cast<unsigned char>(decoded[1])) &&
        decoded[2] == ':') {
        decoded.erase(decoded.begin());
    }
#endif
    if (decoded.empty()) {
        return std::nullopt;
    }
    return std::filesystem::path(decoded);
}

std::string pathToUri(const std::filesystem::path &path) {
    const std::filesystem::path normalized = normalizePath(path);
    std::string generic = normalized.generic_string();
#ifdef _WIN32
    if (generic.size() >= 2 &&
        std::isalpha(static_cast<unsigned char>(generic[0])) &&
        generic[1] == ':') {
        generic.insert(generic.begin(), '/');
    }
#endif
    std::string encoded;
    encoded.reserve(generic.size());
    constexpr char hex[] = "0123456789ABCDEF";
    for (const unsigned char ch : generic) {
        const bool safe = std::isalnum(ch) != 0 || ch == '-' || ch == '.' ||
                          ch == '_' || ch == '~' || ch == '/' || ch == ':';
        if (safe) {
            encoded.push_back(static_cast<char>(ch));
        } else {
            encoded.push_back('%');
            encoded.push_back(hex[(ch >> 4) & 0x0F]);
            encoded.push_back(hex[ch & 0x0F]);
        }
    }
    return "file://" + encoded;
}

std::string normalizeKey(const std::filesystem::path &path) {
    return normalizePath(path).string();
}

int toLspSeverity(Diagnostic::Severity severity) {
    switch (severity) {
    case Diagnostic::Severity::Error:
        return 1;
    case Diagnostic::Severity::Warning:
        return 2;
    case Diagnostic::Severity::Note:
        return 3;
    }
    return 1;
}

nlohmann::json diagnosticToJson(const Diagnostic &diagnostic,
                                const SourceFile &file) {
    int line = 0;
    int startColumn = 0;
    int endColumn = 0;
    if (diagnostic.loc.isValid()) {
        line = std::max(0, diagnostic.loc.line);
        const int startByte = std::max(0, diagnostic.loc.colStart);
        const int endByte = std::max(startByte, diagnostic.loc.colEnd);
        startColumn = byteColumnToUtf16(file, line, startByte);
        endColumn = byteColumnToUtf16(file, line, endByte);
        if (endColumn < startColumn) {
            endColumn = startColumn;
        }
    }

    nlohmann::json result = {
        {"range",
         {
             {"start", {{"line", line}, {"character", startColumn}}},
             {"end", {{"line", line}, {"character", endColumn}}},
         }},
        {"severity", toLspSeverity(diagnostic.severity)},
        {"source", "juno-pl-lsp"},
        {"message", diagnostic.message},
    };
    if (!diagnostic.code.empty()) {
        result["code"] = diagnostic.code;
    }
    return result;
}

std::optional<std::filesystem::path>
workspaceRootFromParams(const nlohmann::json &params) {
    if (!params.is_object()) {
        return std::nullopt;
    }
    if (params.contains("workspaceFolders") &&
        params.at("workspaceFolders").is_array()) {
        for (const auto &folder : params.at("workspaceFolders")) {
            if (folder.is_object() && folder.contains("uri") &&
                folder.at("uri").is_string()) {
                if (auto path =
                        pathFromUri(folder.at("uri").get<std::string>())) {
                    return path;
                }
            }
        }
    }
    if (params.contains("rootUri") && params.at("rootUri").is_string()) {
        if (auto path = pathFromUri(params.at("rootUri").get<std::string>())) {
            return path;
        }
    }
    if (params.contains("rootPath") && params.at("rootPath").is_string()) {
        return std::filesystem::path(params.at("rootPath").get<std::string>());
    }
    return std::nullopt;
}

std::filesystem::path configStartDirectory(
    const std::optional<std::filesystem::path> &workspaceRoot) {
    if (workspaceRoot) {
        return *workspaceRoot;
    }
    std::error_code ec;
    auto cwd = std::filesystem::current_path(ec);
    if (ec) {
        return {};
    }
    return cwd;
}
}

std::vector<std::string> sourceLinesFor(const std::string &text) {
    std::vector<std::string> lines;
    if (text.empty()) {
        lines.emplace_back();
        return lines;
    }
    std::size_t start = 0;
    while (start < text.size()) {
        const std::size_t end = text.find('\n', start);
        const std::size_t stop = end == std::string::npos ? text.size() : end;
        std::string line = text.substr(start, stop - start);
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        lines.push_back(std::move(line));
        if (end == std::string::npos) {
            break;
        }
        start = end + 1;
    }
    if (!text.empty() && text.back() == '\n') {
        lines.emplace_back();
    }
    return lines;
}

Server::Server(Transport &transport) : mTransport(transport) {}

int Server::run() {
    while (!mExitRequested) {
        flushDueAnalyses();

        if (!mTransport.waitForInput(nextPendingTimeoutMs())) {
            continue;
        }

        Transport::ReadResult frame = mTransport.read();
        if (frame.status == Transport::ReadResult::Status::EndOfFile) {
            return mShutdownRequested ? 0 : 1;
        }
        if (frame.status == Transport::ReadResult::Status::Error) {
            mTransport.log("transport error: " + frame.error);
            return 1;
        }

        nlohmann::json message;
        try {
            message = nlohmann::json::parse(frame.body);
        } catch (const nlohmann::json::parse_error &error) {
            mTransport.log(std::string("parse error: ") + error.what());
            sendError(nullptr, kParseError, "Parse error");
            continue;
        }

        handleMessage(message);
    }
    return mExitCode;
}

void Server::handleMessage(const nlohmann::json &message) {
    if (!message.is_object()) {
        sendError(nullptr, kInvalidRequest, "Invalid Request");
        return;
    }

    const bool hasMethod = message.contains("method");
    if (!hasMethod) {
        // A response to a server-initiated request. This server sends no
        // requests yet, but responses are valid JSON-RPC input and ignored.
        if (message.contains("id") &&
            (message.contains("result") || message.contains("error"))) {
            mTransport.log("ignored response message");
            return;
        }
        const nlohmann::json id =
            message.contains("id") ? message.at("id") : nlohmann::json(nullptr);
        sendError(id, kInvalidRequest, "Invalid Request");
        return;
    }

    if (!message.at("method").is_string()) {
        const nlohmann::json id =
            message.contains("id") ? message.at("id") : nlohmann::json(nullptr);
        sendError(id, kInvalidRequest, "Invalid Request");
        return;
    }

    const std::string method = message.at("method").get<std::string>();
    const nlohmann::json params = message.contains("params")
                                      ? message.at("params")
                                      : nlohmann::json(nullptr);

    if (message.contains("id")) {
        handleRequest(message.at("id"), method, params);
    } else {
        handleNotification(method, params);
    }
}

void Server::handleRequest(const nlohmann::json &id, const std::string &method,
                           const nlohmann::json &params) {
    if (mShutdownRequested) {
        sendError(id, kInvalidRequest, "Server is shutting down");
        return;
    }

    if (method == "initialize") {
        if (mInitialized) {
            sendError(id, kInvalidRequest, "Server already initialized");
            return;
        }
        mInitialized = true;
        if (auto root = workspaceRootFromParams(params)) {
            mWorkspaceRoot = *root;
        }
        nlohmann::json result = {
            {"capabilities",
             {
                 {"textDocumentSync", 1}, // TextDocumentSyncKind::Full
                 {"completionProvider",
                  {
                      {"triggerCharacters", {".", "\"", "("}},
                      {"resolveProvider", false},
                  }},
                 {"signatureHelpProvider",
                  {
                      {"triggerCharacters", {"(", ","}},
                  }},
                 {"documentSymbolProvider", true},
                 {"foldingRangeProvider", true},
                 {"hoverProvider", true},
                 {"definitionProvider", true},
             }},
            {"serverInfo",
             {
                 {"name", "juno-pl-lsp"},
                 {"version", "0.1.0"},
             }},
        };
        sendResult(id, std::move(result));
        return;
    }

    if (method == "textDocument/completion") {
        handleCompletion(id, params);
        return;
    }

    if (method == "textDocument/signatureHelp") {
        handleSignatureHelp(id, params);
        return;
    }

    if (method == "textDocument/documentSymbol") {
        handleDocumentSymbol(id, params);
        return;
    }

    if (method == "textDocument/foldingRange") {
        handleFoldingRange(id, params);
        return;
    }

    if (method == "textDocument/hover") {
        handlePositionRequest(id, params, false);
        return;
    }

    if (method == "textDocument/definition") {
        handlePositionRequest(id, params, true);
        return;
    }

    if (method == "completionItem/resolve") {
        sendResult(id, params);
        return;
    }

    if (method == "shutdown") {
        flushAllPendingAnalyses();
        mShutdownRequested = true;
        sendResult(id, nullptr);
        return;
    }

    sendError(id, kMethodNotFound, "Method not found: " + method);
}

void Server::handleNotification(const std::string &method,
                                const nlohmann::json &params) {
    if (method == "exit") {
        mExitRequested = true;
        mExitCode = mShutdownRequested ? 0 : 1;
        return;
    }

    if (mShutdownRequested) {
        return;
    }

    if (method == "initialized") {
        return;
    }
    if (method == "textDocument/didOpen") {
        handleDidOpen(params);
        return;
    }
    if (method == "textDocument/didChange") {
        handleDidChange(params);
        return;
    }
    if (method == "textDocument/didClose") {
        handleDidClose(params);
        return;
    }
}

void Server::handleCompletion(const nlohmann::json &id,
                              const nlohmann::json &params) {
    auto emptyResult = [&]() {
        sendResult(id, {{"isIncomplete", false}, {"items", nlohmann::json::array()}});
    };
    if (!params.is_object() || !params.contains("textDocument") ||
        !params.at("textDocument").is_object() ||
        !params.contains("position") || !params.at("position").is_object()) {
        emptyResult();
        return;
    }
    const auto &textDocument = params.at("textDocument");
    if (!textDocument.contains("uri") || !textDocument.at("uri").is_string()) {
        emptyResult();
        return;
    }
    const auto &position = params.at("position");
    if (!position.contains("line") || !position.at("line").is_number_integer() ||
        !position.contains("character") ||
        !position.at("character").is_number_integer()) {
        emptyResult();
        return;
    }

    const std::string uri = textDocument.at("uri").get<std::string>();
    const auto parsedPath = pathFromUri(uri);
    if (!parsedPath) {
        emptyResult();
        return;
    }
    const std::filesystem::path documentPath = normalizePath(*parsedPath);
    const std::string key = documentPath.string();

    std::string text;
    if (const auto found = mDocuments.find(key); found != mDocuments.end()) {
        text = found->second.text;
    } else {
        FileSystemSource fileSystem;
        auto read = fileSystem.readText(documentPath);
        if (!read.has_value()) {
            emptyResult();
            return;
        }
        text = *read;
    }

    const int lspLine = position.at("line").get<int>();
    const int lspCharacter = position.at("character").get<int>();
    const auto lines = sourceLinesFor(text);
    if (lspLine < 0 || static_cast<std::size_t>(lspLine) >= lines.size()) {
        emptyResult();
        return;
    }
    const int byteColumn =
        utf16ColumnToByte(lines, lspLine, std::max(0, lspCharacter));

    try {
        Config config;
        const auto startDir =
            mWorkspaceRoot ? *mWorkspaceRoot : documentPath.parent_path();
        const auto configResult = loadConfig(startDir);
        if (!configResult) {
            mTransport.log("config error: " + configResult.error());
        } else {
            config = *configResult;
        }

        FileSystemSource fileSystem;
        OverlaySource overlay(fileSystem);
        for (const auto &[_, openDocument] : mDocuments) {
            overlay.setText(openDocument.path, openDocument.text);
        }
        overlay.setText(documentPath, text);

        ModuleLoader loader(overlay);
        auto loadResult = loader.load(documentPath);

        SemanticAnalyzer analyzer;
        if (loadResult.root) {
            analyzer.collect(*loadResult.root, loadResult.files,
                             config.socketsMod);
        }

        int fileId = 0;
        for (std::size_t i = 0; i < loadResult.files.size(); ++i) {
            if (normalizePath(loadResult.files[i].path) == documentPath) {
                fileId = static_cast<int>(i);
                break;
            }
        }

        CompletionInput input;
        input.text = text;
        input.documentPath = documentPath;
        input.workspaceRoot = mWorkspaceRoot;
        input.line = lspLine;
        input.byteColumn = byteColumn;
        input.socketsMod = config.socketsMod;
        input.analyzer = &analyzer;
        input.fileId = fileId;

        const auto items = complete(input);
        nlohmann::json jsonItems = nlohmann::json::array();
        for (const auto &item : items) {
            const int startChar =
                byteColumnToUtf16(lines, item.replaceLine,
                                  item.replaceStartByte);
            const int endChar =
                byteColumnToUtf16(lines, item.replaceLine, item.replaceEndByte);
            jsonItems.push_back(
                {{"label", item.label},
                 {"kind", static_cast<int>(item.kind)},
                 {"detail", item.detail},
                 {"documentation", item.documentation},
                 {"insertText", item.insertText},
                 {"insertTextFormat", item.isSnippet ? 2 : 1},
                 {"sortText", item.sortText},
                 {"textEdit",
                  {
                      {"range",
                       {
                           {"start",
                            {{"line", item.replaceLine},
                             {"character", startChar}}},
                           {"end",
                            {{"line", item.replaceLine},
                             {"character", endChar}}},
                       }},
                      {"newText", item.insertText},
                  }}});
        }
        sendResult(id, {{"isIncomplete", false}, {"items", jsonItems}});
    } catch (const std::exception &error) {
        mTransport.log(std::string("completion failed: ") + error.what());
        emptyResult();
    } catch (...) {
        mTransport.log("completion failed with unknown error");
        emptyResult();
    }
}

void Server::handleSignatureHelp(const nlohmann::json &id,
                                 const nlohmann::json &params) {
    auto emptyResult = [&]() { sendResult(id, nullptr); };
    if (!params.is_object() || !params.contains("textDocument") ||
        !params.at("textDocument").is_object() ||
        !params.contains("position") || !params.at("position").is_object()) {
        emptyResult();
        return;
    }
    const auto &textDocument = params.at("textDocument");
    if (!textDocument.contains("uri") || !textDocument.at("uri").is_string()) {
        emptyResult();
        return;
    }
    const auto &position = params.at("position");
    if (!position.contains("line") || !position.at("line").is_number_integer() ||
        !position.contains("character") ||
        !position.at("character").is_number_integer()) {
        emptyResult();
        return;
    }

    const std::string uri = textDocument.at("uri").get<std::string>();
    const auto parsedPath = pathFromUri(uri);
    if (!parsedPath) {
        emptyResult();
        return;
    }
    const std::filesystem::path documentPath = normalizePath(*parsedPath);
    const std::string key = documentPath.string();

    std::string text;
    if (const auto found = mDocuments.find(key); found != mDocuments.end()) {
        text = found->second.text;
    } else {
        FileSystemSource fileSystem;
        auto read = fileSystem.readText(documentPath);
        if (!read.has_value()) {
            emptyResult();
            return;
        }
        text = *read;
    }

    const int lspLine = position.at("line").get<int>();
    const int lspCharacter = position.at("character").get<int>();
    const auto lines = sourceLinesFor(text);
    if (lspLine < 0 || static_cast<std::size_t>(lspLine) >= lines.size()) {
        emptyResult();
        return;
    }
    const int byteColumn =
        utf16ColumnToByte(lines, lspLine, std::max(0, lspCharacter));

    try {
        Config config;
        const auto startDir =
            mWorkspaceRoot ? *mWorkspaceRoot : documentPath.parent_path();
        const auto configResult = loadConfig(startDir);
        if (!configResult) {
            mTransport.log("config error: " + configResult.error());
        } else {
            config = *configResult;
        }

        FileSystemSource fileSystem;
        OverlaySource overlay(fileSystem);
        for (const auto &[_, openDocument] : mDocuments) {
            overlay.setText(openDocument.path, openDocument.text);
        }
        overlay.setText(documentPath, text);

        ModuleLoader loader(overlay);
        auto loadResult = loader.load(documentPath);

        SemanticAnalyzer analyzer;
        if (loadResult.root) {
            analyzer.collect(*loadResult.root, loadResult.files,
                             config.socketsMod);
        }

        int fileId = 0;
        for (std::size_t i = 0; i < loadResult.files.size(); ++i) {
            if (normalizePath(loadResult.files[i].path) == documentPath) {
                fileId = static_cast<int>(i);
                break;
            }
        }

        FeatureInput input;
        input.text = text;
        input.documentPath = documentPath;
        input.fileId = fileId;
        input.line = lspLine;
        input.byteColumn = byteColumn;
        input.socketsMod = config.socketsMod;
        input.analyzer = &analyzer;
        input.files = &loadResult.files;
        input.imports = &loadResult.imports;

        const auto help = signatureHelpAt(input);
        if (!help.has_value()) {
            emptyResult();
            return;
        }

        nlohmann::json signatures = nlohmann::json::array();
        for (const auto &signature : help->signatures) {
            nlohmann::json parameters = nlohmann::json::array();
            for (const auto &parameter : signature.parameters) {
                nlohmann::json entry = {{"label", parameter.label}};
                if (!parameter.documentation.empty()) {
                    entry["documentation"] = parameter.documentation;
                }
                parameters.push_back(std::move(entry));
            }
            nlohmann::json entry = {
                {"label", signature.label},
                {"parameters", std::move(parameters)},
            };
            if (!signature.documentation.empty()) {
                entry["documentation"] = signature.documentation;
            }
            signatures.push_back(std::move(entry));
        }
        sendResult(id,
                   {{"signatures", std::move(signatures)},
                    {"activeSignature", help->activeSignature},
                    {"activeParameter", help->activeParameter}});
    } catch (const std::exception &error) {
        mTransport.log(std::string("signature help failed: ") + error.what());
        emptyResult();
    } catch (...) {
        mTransport.log("signature help failed with unknown error");
        emptyResult();
    }
}

void Server::handleDocumentSymbol(const nlohmann::json &id,
                                  const nlohmann::json &params) {
    auto emptyResult = [&]() { sendResult(id, nlohmann::json::array()); };
    if (!params.is_object() || !params.contains("textDocument") ||
        !params.at("textDocument").is_object()) {
        emptyResult();
        return;
    }
    const auto &textDocument = params.at("textDocument");
    if (!textDocument.contains("uri") || !textDocument.at("uri").is_string()) {
        emptyResult();
        return;
    }

    const std::string uri = textDocument.at("uri").get<std::string>();
    const auto parsedPath = pathFromUri(uri);
    if (!parsedPath) {
        emptyResult();
        return;
    }
    const std::filesystem::path documentPath = normalizePath(*parsedPath);
    const std::string key = documentPath.string();

    std::string text;
    if (const auto found = mDocuments.find(key); found != mDocuments.end()) {
        text = found->second.text;
    } else {
        FileSystemSource fileSystem;
        auto read = fileSystem.readText(documentPath);
        if (!read.has_value()) {
            emptyResult();
            return;
        }
        text = *read;
    }

    auto rangeToJson = [](const Range &range) {
        return nlohmann::json{
            {"start",
             {{"line", range.start.line},
              {"character", range.start.character}}},
            {"end",
             {{"line", range.end.line},
              {"character", range.end.character}}},
        };
    };

    try {
        FileSystemSource fileSystem;
        OverlaySource overlay(fileSystem);
        for (const auto &[_, openDocument] : mDocuments) {
            overlay.setText(openDocument.path, openDocument.text);
        }
        overlay.setText(documentPath, text);

        ModuleLoader loader(overlay);
        auto loadResult = loader.load(documentPath);

        int fileId = 0;
        for (std::size_t i = 0; i < loadResult.files.size(); ++i) {
            if (normalizePath(loadResult.files[i].path) == documentPath) {
                fileId = static_cast<int>(i);
                break;
            }
        }

        FeatureInput input;
        input.text = text;
        input.documentPath = documentPath;
        input.fileId = fileId;
        input.root = loadResult.root.get();
        input.files = &loadResult.files;

        const auto symbols = documentSymbols(input);
        auto symbolToJson = [&](const auto &self,
                                const DocumentSymbolResult &symbol)
            -> nlohmann::json {
            nlohmann::json entry = {
                {"name", symbol.name},
                {"kind", static_cast<int>(symbol.kind)},
                {"range", rangeToJson(symbol.range)},
                {"selectionRange", rangeToJson(symbol.selectionRange)},
            };
            if (!symbol.detail.empty()) {
                entry["detail"] = symbol.detail;
            }
            if (!symbol.children.empty()) {
                nlohmann::json children = nlohmann::json::array();
                for (const auto &child : symbol.children) {
                    children.push_back(self(self, child));
                }
                entry["children"] = std::move(children);
            }
            return entry;
        };

        nlohmann::json items = nlohmann::json::array();
        for (const auto &symbol : symbols) {
            items.push_back(symbolToJson(symbolToJson, symbol));
        }
        sendResult(id, std::move(items));
    } catch (const std::exception &error) {
        mTransport.log(std::string("document symbols failed: ") +
                       error.what());
        emptyResult();
    } catch (...) {
        mTransport.log("document symbols failed with unknown error");
        emptyResult();
    }
}

void Server::handleFoldingRange(const nlohmann::json &id,
                                const nlohmann::json &params) {
    auto emptyResult = [&]() { sendResult(id, nlohmann::json::array()); };
    if (!params.is_object() || !params.contains("textDocument") ||
        !params.at("textDocument").is_object()) {
        emptyResult();
        return;
    }
    const auto &textDocument = params.at("textDocument");
    if (!textDocument.contains("uri") || !textDocument.at("uri").is_string()) {
        emptyResult();
        return;
    }

    const std::string uri = textDocument.at("uri").get<std::string>();
    const auto parsedPath = pathFromUri(uri);
    if (!parsedPath) {
        emptyResult();
        return;
    }
    const std::filesystem::path documentPath = normalizePath(*parsedPath);
    const std::string key = documentPath.string();

    std::string text;
    if (const auto found = mDocuments.find(key); found != mDocuments.end()) {
        text = found->second.text;
    } else {
        FileSystemSource fileSystem;
        auto read = fileSystem.readText(documentPath);
        if (!read.has_value()) {
            emptyResult();
            return;
        }
        text = *read;
    }

    try {
        FileSystemSource fileSystem;
        OverlaySource overlay(fileSystem);
        for (const auto &[_, openDocument] : mDocuments) {
            overlay.setText(openDocument.path, openDocument.text);
        }
        overlay.setText(documentPath, text);

        ModuleLoader loader(overlay);
        auto loadResult = loader.load(documentPath);

        int fileId = 0;
        for (std::size_t i = 0; i < loadResult.files.size(); ++i) {
            if (normalizePath(loadResult.files[i].path) == documentPath) {
                fileId = static_cast<int>(i);
                break;
            }
        }

        FeatureInput input;
        input.text = text;
        input.documentPath = documentPath;
        input.fileId = fileId;
        input.root = loadResult.root.get();
        input.files = &loadResult.files;

        const auto ranges = foldingRanges(input);
        nlohmann::json items = nlohmann::json::array();
        for (const auto &range : ranges) {
            nlohmann::json entry = {
                {"startLine", range.startLine},
                {"endLine", range.endLine},
            };
            if (!range.kind.empty()) {
                entry["kind"] = range.kind;
            }
            items.push_back(std::move(entry));
        }
        sendResult(id, std::move(items));
    } catch (const std::exception &error) {
        mTransport.log(std::string("folding ranges failed: ") + error.what());
        emptyResult();
    } catch (...) {
        mTransport.log("folding ranges failed with unknown error");
        emptyResult();
    }
}

void Server::handlePositionRequest(const nlohmann::json &id,
                                   const nlohmann::json &params,
                                   bool definition) {
    auto emptyResult = [&]() { sendResult(id, nullptr); };
    if (!params.is_object() || !params.contains("textDocument") ||
        !params.at("textDocument").is_object() ||
        !params.contains("position") || !params.at("position").is_object()) {
        emptyResult();
        return;
    }
    const auto &textDocument = params.at("textDocument");
    if (!textDocument.contains("uri") || !textDocument.at("uri").is_string()) {
        emptyResult();
        return;
    }
    const auto &position = params.at("position");
    if (!position.contains("line") || !position.at("line").is_number_integer() ||
        !position.contains("character") ||
        !position.at("character").is_number_integer()) {
        emptyResult();
        return;
    }

    const std::string uri = textDocument.at("uri").get<std::string>();
    const auto parsedPath = pathFromUri(uri);
    if (!parsedPath) {
        emptyResult();
        return;
    }
    const std::filesystem::path documentPath = normalizePath(*parsedPath);
    const std::string key = documentPath.string();

    std::string text;
    if (const auto found = mDocuments.find(key); found != mDocuments.end()) {
        text = found->second.text;
    } else {
        FileSystemSource fileSystem;
        auto read = fileSystem.readText(documentPath);
        if (!read.has_value()) {
            emptyResult();
            return;
        }
        text = *read;
    }

    const int lspLine = position.at("line").get<int>();
    const int lspCharacter = position.at("character").get<int>();
    const auto lines = sourceLinesFor(text);
    if (lspLine < 0 || static_cast<std::size_t>(lspLine) >= lines.size()) {
        emptyResult();
        return;
    }
    const int byteColumn =
        utf16ColumnToByte(lines, lspLine, std::max(0, lspCharacter));

    auto rangeToJson = [](const Range &range) {
        return nlohmann::json{
            {"start",
             {{"line", range.start.line},
              {"character", range.start.character}}},
            {"end",
             {{"line", range.end.line},
              {"character", range.end.character}}},
        };
    };

    try {
        Config config;
        const auto startDir =
            mWorkspaceRoot ? *mWorkspaceRoot : documentPath.parent_path();
        const auto configResult = loadConfig(startDir);
        if (!configResult) {
            mTransport.log("config error: " + configResult.error());
        } else {
            config = *configResult;
        }

        FileSystemSource fileSystem;
        OverlaySource overlay(fileSystem);
        for (const auto &[_, openDocument] : mDocuments) {
            overlay.setText(openDocument.path, openDocument.text);
        }
        overlay.setText(documentPath, text);

        ModuleLoader loader(overlay);
        auto loadResult = loader.load(documentPath);

        SemanticAnalyzer analyzer;
        if (loadResult.root) {
            analyzer.collect(*loadResult.root, loadResult.files,
                             config.socketsMod);
        }

        int fileId = 0;
        for (std::size_t i = 0; i < loadResult.files.size(); ++i) {
            if (normalizePath(loadResult.files[i].path) == documentPath) {
                fileId = static_cast<int>(i);
                break;
            }
        }

        FeatureInput input;
        input.text = text;
        input.documentPath = documentPath;
        input.fileId = fileId;
        input.line = lspLine;
        input.byteColumn = byteColumn;
        input.analyzer = &analyzer;
        input.files = &loadResult.files;
        input.imports = &loadResult.imports;

        if (!definition) {
            const auto hover = hoverAt(input);
            if (!hover.has_value()) {
                emptyResult();
                return;
            }
            sendResult(id,
                       {{"contents",
                         {
                             {"kind", "markdown"},
                             {"value", hover->markdown},
                         }},
                        {"range", rangeToJson(hover->range)}});
            return;
        }

        const auto definitions = definitionAt(input);
        if (definitions.empty()) {
            emptyResult();
            return;
        }
        nlohmann::json locations = nlohmann::json::array();
        for (const auto &result : definitions) {
            locations.push_back(
                {{"uri", pathToUri(result.path)},
                 {"range", rangeToJson(result.range)}});
        }
        sendResult(id, locations);
    } catch (const std::exception &error) {
        mTransport.log(std::string(definition ? "definition" : "hover") +
                       " failed: " + error.what());
        emptyResult();
    } catch (...) {
        mTransport.log(std::string(definition ? "definition" : "hover") +
                       " failed with unknown error");
        emptyResult();
    }
}

void Server::handleDidOpen(const nlohmann::json &params) {
    if (!params.is_object() || !params.contains("textDocument") ||
        !params.at("textDocument").is_object()) {
        mTransport.log("didOpen missing textDocument");
        return;
    }
    const auto &textDocument = params.at("textDocument");
    if (!textDocument.contains("uri") || !textDocument.at("uri").is_string() ||
        !textDocument.contains("text") ||
        !textDocument.at("text").is_string()) {
        mTransport.log("didOpen missing uri or text");
        return;
    }

    const std::string uri = textDocument.at("uri").get<std::string>();
    const auto path = pathFromUri(uri);
    if (!path) {
        mTransport.log("didOpen has unsupported URI: " + uri);
        return;
    }
    const std::filesystem::path normalized = normalizePath(*path);
    const std::string key = normalized.string();

    Document document{normalized, key, uri,
                      textDocument.at("text").get<std::string>()};
    mDocuments.insert_or_assign(key, std::move(document));
    scheduleAnalysis(key);
}

void Server::handleDidChange(const nlohmann::json &params) {
    if (!params.is_object() || !params.contains("textDocument") ||
        !params.at("textDocument").is_object()) {
        mTransport.log("didChange missing textDocument");
        return;
    }
    const auto &textDocument = params.at("textDocument");
    if (!textDocument.contains("uri") || !textDocument.at("uri").is_string()) {
        mTransport.log("didChange missing uri");
        return;
    }

    const std::string uri = textDocument.at("uri").get<std::string>();
    const auto path = pathFromUri(uri);
    if (!path) {
        mTransport.log("didChange has unsupported URI: " + uri);
        return;
    }
    const std::filesystem::path normalized = normalizePath(*path);
    const std::string key = normalized.string();

    auto found = mDocuments.find(key);
    if (found == mDocuments.end()) {
        mTransport.log("didChange for unopened document: " + uri);
        return;
    }

    if (!params.contains("contentChanges") ||
        !params.at("contentChanges").is_array()) {
        mTransport.log("didChange missing contentChanges");
        return;
    }
    const auto &changes = params.at("contentChanges");
    if (changes.empty()) {
        return;
    }
    const auto &lastChange = changes.back();
    if (!lastChange.is_object() || !lastChange.contains("text") ||
        !lastChange.at("text").is_string()) {
        mTransport.log("didChange content change missing text");
        return;
    }

    found->second.text = lastChange.at("text").get<std::string>();
    scheduleAnalysis(key);
}

void Server::handleDidClose(const nlohmann::json &params) {
    if (!params.is_object() || !params.contains("textDocument") ||
        !params.at("textDocument").is_object()) {
        mTransport.log("didClose missing textDocument");
        return;
    }
    const auto &textDocument = params.at("textDocument");
    if (!textDocument.contains("uri") || !textDocument.at("uri").is_string()) {
        mTransport.log("didClose missing uri");
        return;
    }

    const std::string uri = textDocument.at("uri").get<std::string>();
    std::string clearUri = uri;
    if (auto path = pathFromUri(uri)) {
        const std::string key = normalizeKey(*path);
        if (auto found = mDocuments.find(key); found != mDocuments.end()) {
            clearUri = found->second.uri;
            mDocuments.erase(found);
        }
        mPendingAnalyses.erase(key);
        mPublishedPaths.erase(key);
    }
    publishDiagnostics(clearUri, nlohmann::json::array());
}

void Server::scheduleAnalysis(const std::string &pathKey) {
    mPendingAnalyses.insert_or_assign(
        pathKey, std::chrono::steady_clock::now() + kDebounceInterval);
}

void Server::flushDueAnalyses() {
    const auto now = std::chrono::steady_clock::now();
    std::vector<std::string> due;
    for (const auto &[key, deadline] : mPendingAnalyses) {
        if (deadline <= now) {
            due.push_back(key);
        }
    }
    for (const auto &key : due) {
        mPendingAnalyses.erase(key);
        const auto found = mDocuments.find(key);
        if (found != mDocuments.end()) {
            analyzeDocument(found->second);
        }
    }
}

void Server::flushAllPendingAnalyses() {
    std::vector<std::string> pending;
    pending.reserve(mPendingAnalyses.size());
    for (const auto &[key, _] : mPendingAnalyses) {
        pending.push_back(key);
    }
    mPendingAnalyses.clear();
    for (const auto &key : pending) {
        const auto found = mDocuments.find(key);
        if (found != mDocuments.end()) {
            analyzeDocument(found->second);
        }
    }
}

int Server::nextPendingTimeoutMs() const {
    if (mPendingAnalyses.empty()) {
        return -1;
    }
    auto earliest = mPendingAnalyses.begin()->second;
    for (const auto &[_, deadline] : mPendingAnalyses) {
        if (deadline < earliest) {
            earliest = deadline;
        }
    }
    const auto now = std::chrono::steady_clock::now();
    if (earliest <= now) {
        return 0;
    }
    const auto remaining =
        std::chrono::duration_cast<std::chrono::milliseconds>(earliest - now)
            .count();
    return remaining < 1 ? 1 : static_cast<int>(remaining);
}

void Server::analyzeDocument(const Document &document) {
    try {
        Config config;
        const auto configResult =
            loadConfig(configStartDirectory(mWorkspaceRoot));
        if (!configResult) {
            mTransport.log("config error: " + configResult.error());
        } else {
            config = *configResult;
        }

        FileSystemSource fileSystem;
        OverlaySource overlay(fileSystem);
        for (const auto &[_, openDocument] : mDocuments) {
            overlay.setText(openDocument.path, openDocument.text);
        }

        ModuleLoader loader(overlay);
        auto loadResult = loader.load(document.path);

        std::vector<Diagnostic> diagnostics = std::move(loadResult.diagnostics);
        if (loadResult.root) {
            SemanticAnalyzer analyzer;
            auto semanticDiagnostics = analyzer.analyze(
                *loadResult.root, loadResult.files, config.socketsMod);
            diagnostics.insert(
                diagnostics.end(),
                std::make_move_iterator(semanticDiagnostics.begin()),
                std::make_move_iterator(semanticDiagnostics.end()));
        }

        std::unordered_map<int, std::vector<const Diagnostic *>> byFile;
        for (const auto &diagnostic : diagnostics) {
            int fileId = diagnostic.fileId;
            if (fileId < 0 ||
                static_cast<std::size_t>(fileId) >= loadResult.files.size()) {
                fileId = 0;
            }
            if (!loadResult.files.empty()) {
                byFile[fileId].push_back(&diagnostic);
            }
        }

        std::unordered_map<std::string, nlohmann::json> publishByKey;
        std::vector<std::string> publishOrder;

        // Always publish for the changed entry document, including an empty
        // list so stale diagnostics are cleared.
        publishByKey.emplace(document.key, nlohmann::json::array());
        publishOrder.push_back(document.key);

        for (const auto &[fileId, fileDiagnostics] : byFile) {
            if (fileId < 0 ||
                static_cast<std::size_t>(fileId) >= loadResult.files.size()) {
                continue;
            }
            const auto &file =
                loadResult.files[static_cast<std::size_t>(fileId)];
            const std::string key = normalizeKey(file.path);
            if (publishByKey.find(key) == publishByKey.end()) {
                publishByKey.emplace(key, nlohmann::json::array());
                publishOrder.push_back(key);
            }
            auto &entries = publishByKey[key];
            for (const Diagnostic *diagnostic : fileDiagnostics) {
                entries.push_back(diagnosticToJson(*diagnostic, file));
            }
        }

        // Clear diagnostics that were published for imported files by an
        // earlier analysis but are no longer present in this result.
        for (const auto &publishedKey : mPublishedPaths) {
            if (publishByKey.find(publishedKey) == publishByKey.end()) {
                publishByKey.emplace(publishedKey, nlohmann::json::array());
                publishOrder.push_back(publishedKey);
            }
        }

        for (const auto &key : publishOrder) {
            const auto &entries = publishByKey.at(key);
            std::string uri;
            if (const auto doc = mDocuments.find(key);
                doc != mDocuments.end()) {
                uri = doc->second.uri;
            } else if (key == document.key) {
                uri = document.uri;
            } else {
                uri = pathToUri(std::filesystem::path(key));
            }

            publishDiagnostics(uri, entries);
            if (entries.empty()) {
                mPublishedPaths.erase(key);
            } else {
                mPublishedPaths.insert(key);
            }
        }
    } catch (const std::exception &error) {
        mTransport.log(std::string("analysis failed: ") + error.what());
    } catch (...) {
        mTransport.log("analysis failed with unknown error");
    }
}

void Server::publishDiagnostics(const std::string &uri,
                                const nlohmann::json &diagnostics) {
    nlohmann::json notification = {
        {"jsonrpc", "2.0"},
        {"method", "textDocument/publishDiagnostics"},
        {"params",
         {
             {"uri", uri},
             {"diagnostics", diagnostics},
         }},
    };
    if (!mTransport.write(notification)) {
        mTransport.log("failed to write diagnostics notification");
    }
}

void Server::sendResult(const nlohmann::json &id,
                        const nlohmann::json &result) {
    nlohmann::json response = {
        {"jsonrpc", "2.0"},
        {"id", id},
        {"result", result},
    };
    if (!mTransport.write(response)) {
        mTransport.log("failed to write response");
    }
}

void Server::sendError(const nlohmann::json &id, int code,
                       const std::string &message) {
    nlohmann::json response = {
        {"jsonrpc", "2.0"},
        {"id", id},
        {"error",
         {
             {"code", code},
             {"message", message},
         }},
    };
    if (!mTransport.write(response)) {
        mTransport.log("failed to write error response");
    }
}

}
