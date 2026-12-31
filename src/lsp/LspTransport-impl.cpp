module;

#include <algorithm>
#include <cctype>
#include <charconv>
#include <istream>
#include <json.hpp>
#include <limits>
#include <ostream>
#include <string>
#include <string_view>

#ifndef _WIN32
#include <cerrno>
#include <cstdio>
#include <poll.h>
#include <unistd.h>
#else
#include <windows.h>
#endif

module junopl.lsp.transport;

namespace JunoPL::Lsp {
namespace {
constexpr std::size_t kMaxMessageSize = 64 * 1024 * 1024;

std::string trim(std::string_view view) {
    std::size_t begin = 0;
    while (begin < view.size() &&
           std::isspace(static_cast<unsigned char>(view[begin]))) {
        ++begin;
    }
    std::size_t end = view.size();
    while (end > begin &&
           std::isspace(static_cast<unsigned char>(view[end - 1]))) {
        --end;
    }
    return std::string(view.substr(begin, end - begin));
}

std::string toLower(std::string text) {
    std::transform(
        text.begin(), text.end(), text.begin(),
        [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
    return text;
}
}

Transport::Transport(std::istream &in, std::ostream &out, std::ostream &log)
    : mIn(in), mOut(out), mLog(log) {}

Transport::ReadResult Transport::read() {
    std::size_t contentLength = 0;
    bool hasContentLength = false;

    while (true) {
        std::string line;
        if (!std::getline(mIn, line)) {
            if (mIn.eof() && line.empty()) {
                return {ReadResult::Status::EndOfFile, {}, {}};
            }
            return {ReadResult::Status::Error,
                    {},
                    "failed while reading message headers"};
        }

        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        if (line.empty()) {
            break;
        }

        const std::size_t colon = line.find(':');
        if (colon == std::string::npos) {
            return {ReadResult::Status::Error, {}, "malformed header: " + line};
        }

        const std::string name = toLower(trim(line.substr(0, colon)));
        const std::string value = trim(line.substr(colon + 1));
        if (name != "content-length") {
            continue; // Content-Type and other headers are not needed.
        }

        std::size_t parsed = 0;
        const auto *begin = value.data();
        const auto *end = begin + value.size();
        const auto result = std::from_chars(begin, end, parsed);
        if (result.ec != std::errc{} || result.ptr != end || value.empty()) {
            return {ReadResult::Status::Error,
                    {},
                    "invalid Content-Length header: " + value};
        }
        if (parsed > kMaxMessageSize) {
            return {ReadResult::Status::Error,
                    {},
                    "Content-Length exceeds maximum message size"};
        }

        contentLength = parsed;
        hasContentLength = true;
    }

    if (!hasContentLength) {
        return {ReadResult::Status::Error, {}, "missing Content-Length header"};
    }

    std::string body(contentLength, '\0');
    if (contentLength > 0) {
        mIn.read(body.data(), static_cast<std::streamsize>(contentLength));
        if (static_cast<std::size_t>(mIn.gcount()) != contentLength) {
            return {ReadResult::Status::Error,
                    {},
                    "unexpected end of input in message body"};
        }
    }
    return {ReadResult::Status::Message, std::move(body), {}};
}

bool Transport::write(const nlohmann::json &message) {
    const std::string body =
        message.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace);
    mOut << "Content-Length: " << body.size() << "\r\n\r\n" << body;
    mOut.flush();
    return mOut.good();
}

void Transport::log(std::string_view message) {
    mLog << "[juno-pl-lsp] " << message << '\n';
    mLog.flush();
}

bool Transport::waitForInput(int timeoutMs) {
    if (mIn.rdbuf()->in_avail() > 0) {
        return true;
    }

#ifdef _WIN32
    HANDLE handle = GetStdHandle(STD_INPUT_HANDLE);
    if (handle == nullptr || handle == INVALID_HANDLE_VALUE) {
        return false;
    }
    const ULONGLONG start = GetTickCount64();
    while (true) {
        DWORD available = 0;
        if (PeekNamedPipe(handle, nullptr, 0, nullptr, &available, nullptr)) {
            if (available > 0) {
                return true;
            }
        } else {
            const DWORD waitTime =
                timeoutMs < 0 ? INFINITE : static_cast<DWORD>(timeoutMs);
            return WaitForSingleObject(handle, waitTime) == WAIT_OBJECT_0;
        }
        if (timeoutMs == 0) {
            return false;
        }
        if (timeoutMs > 0 &&
            static_cast<int>(GetTickCount64() - start) >= timeoutMs) {
            return false;
        }
        Sleep(1);
    }
#else
    pollfd descriptor{};
    descriptor.fd = STDIN_FILENO;
    descriptor.events = POLLIN;
    const int result = ::poll(&descriptor, 1, timeoutMs);
    if (result <= 0) {
        return false;
    }
    return (descriptor.revents & (POLLIN | POLLHUP | POLLERR)) != 0;
#endif
}

}
