/**
Definitions for the standard library registry queries and qualifier maps.
 */
module;
#include <cstddef>
#include <map>
#include <optional>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

module junopl.stl;
import junopl.stl.functionsignature;
import junopl.metadata;

namespace JunoPL {
FunctionInfo::Qualifiers
JunoSTL::qualifierFromString(const std::string &qualifier) {
    return tryQualifierFromString(qualifier).value_or(
        FunctionInfo::Qualifiers::COMMON);
}

std::optional<FunctionInfo::Qualifiers>
JunoSTL::tryQualifierFromString(const std::string &qualifier) {
    if (qualifier.empty()) {
        return FunctionInfo::Qualifiers::COMMON;
    }
    auto it = kQualifierMap.find(qualifier);
    if (it == kQualifierMap.end()) {
        return std::nullopt;
    }
    return it->second;
}

std::string JunoSTL::qualifierToString(FunctionInfo::Qualifiers qualifier) {
    auto it = kQualifierReverseMap.find(qualifier);
    if (it != kQualifierReverseMap.end()) {
        return it->second;
    }
    return "Common";
}

std::vector<FunctionInfo::Qualifiers> JunoSTL::qualifiers() {
    return qualifiers(true);
}

std::vector<FunctionInfo::Qualifiers> JunoSTL::qualifiers(bool socketsMod) {
    std::vector<FunctionInfo::Qualifiers> result;
    result.reserve(kQualifierReverseMap.size());
    for (const auto &entry : kQualifierReverseMap) {
        if (isQualifierAvailable(entry.first, socketsMod)) {
            result.push_back(entry.first);
        }
    }
    return result;
}

bool JunoSTL::requiresSocketsMod(FunctionInfo::Qualifiers qualifier) {
    if (qualifier == FunctionInfo::Qualifiers::COMMON) {
        return false;
    }
    for (const auto &info : JunoPL::qualifiers()) {
        if (info.id == qualifier) {
            return info.requiresSocketsMod;
        }
    }
    return false;
}

bool JunoSTL::isQualifierAvailable(FunctionInfo::Qualifiers qualifier,
                                   bool socketsMod) {
    return socketsMod || !requiresSocketsMod(qualifier);
}

bool JunoSTL::isQualifierAvailable(const std::string &qualifier,
                                   bool socketsMod) {
    auto q = tryQualifierFromString(qualifier);
    return q.has_value() && isQualifierAvailable(*q, socketsMod);
}

std::optional<FunctionInfo> JunoSTL::find(FunctionInfo::Qualifiers q,
                                          const std::string &ident) {
    return find(q, ident, true);
}

std::optional<FunctionInfo> JunoSTL::find(FunctionInfo::Qualifiers q,
                                          const std::string &ident,
                                          bool socketsMod) {
    if (!isQualifierAvailable(q, socketsMod)) {
        return std::nullopt;
    }
    auto it = mRegistry.find({q, ident});
    if (it == mRegistry.end() || it->second.empty()) {
        return std::nullopt;
    }
    return it->second.front();
}

std::optional<FunctionInfo> JunoSTL::find(const std::string &qualifier,
                                          const std::string &ident) {
    return find(qualifier, ident, true);
}

std::optional<FunctionInfo> JunoSTL::find(const std::string &qualifier,
                                          const std::string &ident,
                                          bool socketsMod) {
    auto q = tryQualifierFromString(qualifier);
    if (!q.has_value()) {
        return std::nullopt;
    }
    return find(*q, ident, socketsMod);
}

std::optional<FunctionInfo> JunoSTL::find(FunctionInfo::Qualifiers q,
                                          const std::string &ident,
                                          FunctionInfo::Operations op) {
    return find(q, ident, op, true);
}

std::optional<FunctionInfo> JunoSTL::find(FunctionInfo::Qualifiers q,
                                          const std::string &ident,
                                          FunctionInfo::Operations op,
                                          bool socketsMod) {
    if (!isQualifierAvailable(q, socketsMod)) {
        return std::nullopt;
    }
    auto it = mRegistry.find({q, ident});
    if (it == mRegistry.end()) {
        return std::nullopt;
    }
    for (const auto &function : it->second) {
        if (function.operation == op) {
            return function;
        }
    }
    return std::nullopt;
}

std::optional<FunctionInfo> JunoSTL::find(const std::string &qualifier,
                                          const std::string &ident,
                                          FunctionInfo::Operations op) {
    return find(qualifier, ident, op, true);
}

std::optional<FunctionInfo> JunoSTL::find(const std::string &qualifier,
                                          const std::string &ident,
                                          FunctionInfo::Operations op,
                                          bool socketsMod) {
    auto q = tryQualifierFromString(qualifier);
    if (!q.has_value()) {
        return std::nullopt;
    }
    return find(*q, ident, op, socketsMod);
}

std::vector<FunctionInfo> JunoSTL::functions(FunctionInfo::Qualifiers q,
                                             FunctionInfo::Operations op) {
    return functions(q, op, true);
}

std::vector<FunctionInfo> JunoSTL::functions(FunctionInfo::Qualifiers q,
                                             FunctionInfo::Operations op,
                                             bool socketsMod) {
    std::vector<FunctionInfo> result;
    if (!isQualifierAvailable(q, socketsMod)) {
        return result;
    }
    auto it = mRegistry.lower_bound({q, ""});
    for (; it != mRegistry.end() && it->first.first == q; ++it) {
        for (const auto &function : it->second) {
            if (function.operation == op) {
                result.push_back(function);
            }
        }
    }
    return result;
}

std::vector<FunctionInfo> JunoSTL::functions(FunctionInfo::Qualifiers q) {
    return functions(q, true);
}

std::vector<FunctionInfo> JunoSTL::functions(FunctionInfo::Qualifiers q,
                                             bool socketsMod) {
    std::vector<FunctionInfo> result;
    if (!isQualifierAvailable(q, socketsMod)) {
        return result;
    }
    auto it = mRegistry.lower_bound({q, ""});
    for (; it != mRegistry.end() && it->first.first == q; ++it) {
        for (const auto &function : it->second) {
            result.push_back(function);
        }
    }
    return result;
}

std::optional<Signature> JunoSTL::signatureFor(FunctionInfo::Qualifiers q,
                                               const std::string &ident,
                                               FunctionInfo::Operations op,
                                               std::size_t argCount) {
    return signatureFor(q, ident, op, argCount, true);
}

std::optional<Signature> JunoSTL::signatureFor(FunctionInfo::Qualifiers q,
                                               const std::string &ident,
                                               FunctionInfo::Operations op,
                                               std::size_t argCount,
                                               bool socketsMod) {
    auto function = find(q, ident, op, socketsMod);
    if (!function.has_value()) {
        return std::nullopt;
    }
    for (const auto &signature : function->signatures) {
        if (signature.accepts(argCount)) {
            return signature;
        }
    }
    return std::nullopt;
}

std::optional<Signature> JunoSTL::signatureFor(const std::string &qualifier,
                                               const std::string &ident,
                                               FunctionInfo::Operations op,
                                               std::size_t argCount) {
    return signatureFor(qualifier, ident, op, argCount, true);
}

std::optional<Signature> JunoSTL::signatureFor(const std::string &qualifier,
                                               const std::string &ident,
                                               FunctionInfo::Operations op,
                                               std::size_t argCount,
                                               bool socketsMod) {
    auto q = tryQualifierFromString(qualifier);
    if (!q.has_value()) {
        return std::nullopt;
    }
    return signatureFor(*q, ident, op, argCount, socketsMod);
}

const std::unordered_map<std::string, FunctionInfo::Qualifiers>
    JunoSTL::kQualifierMap = [] {
        std::unordered_map<std::string, FunctionInfo::Qualifiers> map;
        const auto allQualifiers = JunoPL::qualifiers();
        map.reserve(allQualifiers.size());
        for (const auto &info : allQualifiers) {
            map.emplace(std::string(info.name), info.id);
        }
        return map;
    }();

const std::map<FunctionInfo::Qualifiers, std::string>
    JunoSTL::kQualifierReverseMap = [] {
        std::map<FunctionInfo::Qualifiers, std::string> map;
        map.emplace(FunctionInfo::Qualifiers::COMMON, "Common");
        for (const auto &info : JunoPL::qualifiers()) {
            if (info.isAlias) {
                continue;
            }
            map.emplace(info.id, std::string(info.name));
        }
        return map;
    }();
}
