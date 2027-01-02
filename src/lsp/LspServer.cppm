module;
#include <chrono>
#include <filesystem>
#include <json.hpp>
#include <optional>
#include <set>
#include <string>
#include <unordered_map>

export module junopl.lsp.server;

import junopl.lsp.transport;

export namespace JunoPL::Lsp {

/** Minimal JSON-RPC/LSP server loop implementing the lifecycle and document
 * synchronization. */
class Server {
  public:
    explicit Server(Transport &transport);

    /** Runs until an exit notification or EOF; returns the process exit code.
     */
    int run();

  private:
    struct Document {
        std::filesystem::path path;
        std::string key;
        std::string uri;
        std::string text;
    };

    void handleMessage(const nlohmann::json &message);
    void handleRequest(const nlohmann::json &id, const std::string &method,
                       const nlohmann::json &params);
    void handleNotification(const std::string &method,
                            const nlohmann::json &params);
    void handleDidOpen(const nlohmann::json &params);
    void handleDidChange(const nlohmann::json &params);
    void handleDidClose(const nlohmann::json &params);
    void handleCompletion(const nlohmann::json &id,
                          const nlohmann::json &params);
    void handleSignatureHelp(const nlohmann::json &id,
                             const nlohmann::json &params);
    void handleDocumentSymbol(const nlohmann::json &id,
                              const nlohmann::json &params);
    void handleFoldingRange(const nlohmann::json &id,
                            const nlohmann::json &params);
    void handlePositionRequest(const nlohmann::json &id,
                               const nlohmann::json &params,
                               bool definition);
    void scheduleAnalysis(const std::string &pathKey);
    void flushDueAnalyses();
    void flushAllPendingAnalyses();
    int nextPendingTimeoutMs() const;
    void analyzeDocument(const Document &document);
    void publishDiagnostics(const std::string &uri,
                            const nlohmann::json &diagnostics);
    void sendResult(const nlohmann::json &id, const nlohmann::json &result);
    void sendError(const nlohmann::json &id, int code,
                   const std::string &message);

    Transport &mTransport;
    bool mInitialized = false;
    bool mShutdownRequested = false;
    bool mExitRequested = false;
    int mExitCode = 1;
    std::optional<std::filesystem::path> mWorkspaceRoot;
    std::unordered_map<std::string, Document> mDocuments;
    std::set<std::string> mPublishedPaths;
    std::unordered_map<std::string, std::chrono::steady_clock::time_point>
        mPendingAnalyses;
};

}
