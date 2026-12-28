/**
Implementations for the standard-library function signature models.
 */
module;
#include <cstddef>
#include <format>
#include <string>
#include <vector>

module junopl.stl.functionsignature;

namespace JunoPL {
bool Signature::accepts(std::size_t argCount) const {
    if (variadic) {
        return argCount >= parameters.size();
    }
    return argCount == parameters.size();
}

bool FunctionInfo::accepts(std::size_t argCount) const {
    for (const auto &signature : signatures) {
        if (signature.accepts(argCount)) {
            return true;
        }
    }
    return false;
}

std::string FunctionInfo::describeArities() const {
    std::string description;
    for (std::size_t i = 0; i < signatures.size(); ++i) {
        if (i > 0) {
            description += " or ";
        }
        const auto &signature = signatures[i];
        const std::size_t count = signature.parameters.size();
        if (signature.variadic) {
            description += std::format("at least {} argument{}", count,
                                       count == 1 ? "" : "s");
        } else {
            description +=
                std::format("{} argument{}", count, count == 1 ? "" : "s");
        }
    }
    return description;
}
}
