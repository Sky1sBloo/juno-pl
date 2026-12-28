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
    std::vector<FunctionInfo::Qualifiers> result;
    result.reserve(kQualifierReverseMap.size());
    for (const auto &entry : kQualifierReverseMap) {
        result.push_back(entry.first);
    }
    return result;
}

std::optional<FunctionInfo> JunoSTL::find(FunctionInfo::Qualifiers q,
                                          const std::string &ident) {
    auto it = mRegistry.find({q, ident});
    if (it == mRegistry.end() || it->second.empty()) {
        return std::nullopt;
    }
    return it->second.front();
}

std::optional<FunctionInfo> JunoSTL::find(const std::string &qualifier,
                                          const std::string &ident) {
    auto q = tryQualifierFromString(qualifier);
    if (!q.has_value()) {
        return std::nullopt;
    }
    return find(*q, ident);
}

std::optional<FunctionInfo> JunoSTL::find(FunctionInfo::Qualifiers q,
                                          const std::string &ident,
                                          FunctionInfo::Operations op) {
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
    auto q = tryQualifierFromString(qualifier);
    if (!q.has_value()) {
        return std::nullopt;
    }
    return find(*q, ident, op);
}

std::vector<FunctionInfo> JunoSTL::functions(FunctionInfo::Qualifiers q,
                                             FunctionInfo::Operations op) {
    std::vector<FunctionInfo> result;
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
    std::vector<FunctionInfo> result;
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
    auto function = find(q, ident, op);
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
    auto q = tryQualifierFromString(qualifier);
    if (!q.has_value()) {
        return std::nullopt;
    }
    return signatureFor(*q, ident, op, argCount);
}

const std::unordered_map<std::string, FunctionInfo::Qualifiers>
    JunoSTL::kQualifierMap = {
        {"Math", FunctionInfo::Qualifiers::MATH},
        {"String", FunctionInfo::Qualifiers::STRINGS},
        {"Strings", FunctionInfo::Qualifiers::STRINGS},
        {"Input", FunctionInfo::Qualifiers::INPUT},
        {"Lists", FunctionInfo::Qualifiers::LISTS},
        {"ListOp", FunctionInfo::Qualifiers::LISTOP},
        {"Vector", FunctionInfo::Qualifiers::VECTOR},
        {"Game", FunctionInfo::Qualifiers::GAME},
        {"Craft", FunctionInfo::Qualifiers::CRAFT},
        {"Part", FunctionInfo::Qualifiers::PART},
        {"Terrain", FunctionInfo::Qualifiers::TERRAIN},
        {"Camera", FunctionInfo::Qualifiers::CAMERA},
        {"Nav", FunctionInfo::Qualifiers::NAV},
        {"Altitude", FunctionInfo::Qualifiers::ALTITUDE},
        {"Velocity", FunctionInfo::Qualifiers::VELOCITY},
        {"Orbit", FunctionInfo::Qualifiers::ORBIT},
        {"Planet", FunctionInfo::Qualifiers::PLANET},
        {"Atmosphere", FunctionInfo::Qualifiers::ATMOSPHERE},
        {"Fuel", FunctionInfo::Qualifiers::FUEL},
        {"Time", FunctionInfo::Qualifiers::TIME},
        {"Performance", FunctionInfo::Qualifiers::PERFORMANCE},
        {"Raycast", FunctionInfo::Qualifiers::RAYCAST},
        {"Target", FunctionInfo::Qualifiers::TARGET},
        {"Misc", FunctionInfo::Qualifiers::MISC},
        {"Socket", FunctionInfo::Qualifiers::SOCKET}};

const std::map<FunctionInfo::Qualifiers, std::string>
    JunoSTL::kQualifierReverseMap = {
        {FunctionInfo::Qualifiers::COMMON, "Common"},
        {FunctionInfo::Qualifiers::MATH, "Math"},
        {FunctionInfo::Qualifiers::STRINGS, "Strings"},
        {FunctionInfo::Qualifiers::INPUT, "Input"},
        {FunctionInfo::Qualifiers::LISTS, "Lists"},
        {FunctionInfo::Qualifiers::VECTOR, "Vector"},
        {FunctionInfo::Qualifiers::GAME, "Game"},
        {FunctionInfo::Qualifiers::CRAFT, "Craft"},
        {FunctionInfo::Qualifiers::PART, "Part"},
        {FunctionInfo::Qualifiers::CAMERA, "Camera"},
        {FunctionInfo::Qualifiers::NAV, "Nav"},
        {FunctionInfo::Qualifiers::ALTITUDE, "Altitude"},
        {FunctionInfo::Qualifiers::VELOCITY, "Velocity"},
        {FunctionInfo::Qualifiers::ORBIT, "Orbit"},
        {FunctionInfo::Qualifiers::PLANET, "Planet"},
        {FunctionInfo::Qualifiers::ATMOSPHERE, "Atmosphere"},
        {FunctionInfo::Qualifiers::FUEL, "Fuel"},
        {FunctionInfo::Qualifiers::TIME, "Time"},
        {FunctionInfo::Qualifiers::PERFORMANCE, "Performance"},
        {FunctionInfo::Qualifiers::TERRAIN, "Terrain"},
        {FunctionInfo::Qualifiers::LISTOP, "ListOp"},
        {FunctionInfo::Qualifiers::RAYCAST, "Raycast"},
        {FunctionInfo::Qualifiers::TARGET, "Target"},
        {FunctionInfo::Qualifiers::MISC, "Misc"},
        {FunctionInfo::Qualifiers::SOCKET, "Socket"}};
}
