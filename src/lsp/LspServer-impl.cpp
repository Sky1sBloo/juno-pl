module;

#include <json.hpp>
#include <string>
#include <utility>

module junopl.lsp.server;

import junopl.lsp.transport;

namespace JunoPL::Lsp {
namespace {
constexpr int kParseError = -32700;
constexpr int kInvalidRequest = -32600;
constexpr int kMethodNotFound = -32601;
}

Server::Server(Transport &transport) : mTransport(transport) {}

int Server::run() {
    while (!mExitRequested) {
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
        // A response to a server-initiated request. This skeleton sends no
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
                           const nlohmann::json & /*params*/) {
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
        nlohmann::json result = {
            {"capabilities",
             {
                 {"textDocumentSync", 1}, // TextDocumentSyncKind::Full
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

    if (method == "shutdown") {
        mShutdownRequested = true;
        sendResult(id, nullptr);
        return;
    }

    sendError(id, kMethodNotFound, "Method not found: " + method);
}

void Server::handleNotification(const std::string &method,
                                const nlohmann::json & /*params*/) {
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

    // Unknown notifications are ignored, as are document notifications the
    // skeleton does not handle yet.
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
