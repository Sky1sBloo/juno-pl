module;
#include <iosfwd>
#include <json.hpp>
#include <string>
#include <string_view>

export module junopl.lsp.transport;

export namespace JunoPL::Lsp {

/**
Reads and writes LSP JSON-RPC messages over a pair of streams using
Content-Length framing. Every diagnostic goes to the log stream, which the
executable points at stderr; the output stream carries protocol frames only.
*/
class Transport {
  public:
    struct ReadResult {
        enum class Status { Message, EndOfFile, Error };

        Status status = Status::EndOfFile;
        std::string body;
        std::string error;
    };

    Transport(std::istream &in, std::ostream &out, std::ostream &log);

    ReadResult read();
    bool write(const nlohmann::json &message);
    void log(std::string_view message);
    bool waitForInput(int timeoutMs);

  private:
    std::istream &mIn;
    std::ostream &mOut;
    std::ostream &mLog;
};

}
