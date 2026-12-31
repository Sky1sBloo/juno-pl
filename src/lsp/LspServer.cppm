module;
#include <json.hpp>
#include <string>

export module junopl.lsp.server;

import junopl.lsp.transport;

export namespace JunoPL::Lsp {

/** Minimal JSON-RPC/LSP server loop implementing the lifecycle methods. */
class Server {
  public:
    explicit Server(Transport &transport);

    /** Runs until an exit notification or EOF; returns the process exit code.
     */
    int run();

  private:
    void handleMessage(const nlohmann::json &message);
    void handleRequest(const nlohmann::json &id, const std::string &method,
                       const nlohmann::json &params);
    void handleNotification(const std::string &method,
                            const nlohmann::json &params);
    void sendResult(const nlohmann::json &id, const nlohmann::json &result);
    void sendError(const nlohmann::json &id, int code,
                   const std::string &message);

    Transport &mTransport;
    bool mInitialized = false;
    bool mShutdownRequested = false;
    bool mExitRequested = false;
    int mExitCode = 1;
};

}
