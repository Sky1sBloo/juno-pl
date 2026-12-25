module;
#include <filesystem>
#include <system_error>
export module junopl.common.path;

export namespace JunoPL {
/**
Absolute, normalized spelling of `p`, used as the identity of a module for
the cycle and already-processed checks: "util.juno", "./util.juno" and
"../lib/util.juno" must all map to the same key. Also used to match overlay
keys against import resolution.
*/
std::filesystem::path normalizePath(const std::filesystem::path &p) {
    std::error_code ec;
    std::filesystem::path abs =
        p.is_absolute() ? p : std::filesystem::absolute(p, ec);
    if (ec) {
        abs = p;
    }
    std::filesystem::path normalized =
        std::filesystem::weakly_canonical(abs, ec);
    if (ec) {
        return abs.lexically_normal();
    }
    return normalized;
}
}
