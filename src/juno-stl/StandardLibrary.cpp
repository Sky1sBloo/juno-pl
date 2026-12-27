/**
Definitions for the standard library registry: the arity checks, the qualifier
maps, and every registered standard-library function.
 */
module;
#include <cstddef>
#include <format>
#include <map>
#include <optional>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

module junopl.stl;

namespace JunoPL {
bool JunoSTL::Function::accepts(std::size_t argCount) const {
    for (const auto &range : arities) {
        if (argCount >= range.min && argCount <= range.max) {
            return true;
        }
    }
    return false;
}

std::string JunoSTL::Function::describeArities() const {
    std::string description;
    for (std::size_t i = 0; i < arities.size(); ++i) {
        const auto &range = arities[i];
        if (i > 0) {
            description += " or ";
        }
        if (range.min == range.max) {
            description += std::format("{} argument{}", range.min,
                                       range.min == 1 ? "" : "s");
        } else if (range.max == kUnbounded) {
            description += std::format("at least {} argument{}", range.min,
                                       range.min == 1 ? "" : "s");
        } else {
            description +=
                std::format("{} to {} arguments", range.min, range.max);
        }
    }
    return description;
}

JunoSTL::Qualifiers JunoSTL::qualifierFromString(const std::string &qualifier) {
    auto it = kQualifierMap.find(qualifier);
    if (it != kQualifierMap.end()) {
        return it->second;
    }
    return Qualifiers::COMMON;
}

std::string JunoSTL::qualifierToString(JunoSTL::Qualifiers qualifier) {
    auto it = kQualifierReverseMap.find(qualifier);
    if (it != kQualifierReverseMap.end()) {
        return it->second;
    }
    return "Common";
}

std::optional<JunoSTL::Function> JunoSTL::find(JunoSTL::Qualifiers q,
                                               const std::string &ident) {
    auto it = mRegistry.find({q, ident});
    if (it == mRegistry.end() || it->second.empty()) {
        return std::nullopt;
    }
    return it->second.front();
}

std::optional<JunoSTL::Function> JunoSTL::find(const std::string &qualifier,
                                               const std::string &ident) {
    return find(qualifierFromString(qualifier), ident);
}

std::optional<JunoSTL::Function> JunoSTL::find(JunoSTL::Qualifiers q,
                                               const std::string &ident,
                                               JunoSTL::Operations op) {
    auto it = mRegistry.find({q, ident});
    if (it == mRegistry.end()) {
        return std::nullopt;
    }
    for (const auto &signature : it->second) {
        if (signature.operation == op) {
            return signature;
        }
    }
    return std::nullopt;
}

std::optional<JunoSTL::Function> JunoSTL::find(const std::string &qualifier,
                                               const std::string &ident,
                                               JunoSTL::Operations op) {
    return find(qualifierFromString(qualifier), ident, op);
}

const std::unordered_map<std::string, JunoSTL::Qualifiers>
    JunoSTL::kQualifierMap = {{"Math", JunoSTL::Qualifiers::MATH},
                              {"String", JunoSTL::Qualifiers::STRINGS},
                              {"Strings", JunoSTL::Qualifiers::STRINGS},
                              {"Input", JunoSTL::Qualifiers::INPUT},
                              {"Lists", JunoSTL::Qualifiers::LISTS},
                              {"ListOp", JunoSTL::Qualifiers::LISTOP},
                              {"Vector", JunoSTL::Qualifiers::VECTOR},
                              {"Game", JunoSTL::Qualifiers::GAME},
                              {"Craft", JunoSTL::Qualifiers::CRAFT},
                              {"Part", JunoSTL::Qualifiers::PART},
                              {"Terrain", JunoSTL::Qualifiers::TERRAIN},
                              {"Camera", JunoSTL::Qualifiers::CAMERA},
                              {"Nav", JunoSTL::Qualifiers::NAV},
                              {"Altitude", JunoSTL::Qualifiers::ALTITUDE},
                              {"Velocity", JunoSTL::Qualifiers::VELOCITY},
                              {"Orbit", JunoSTL::Qualifiers::ORBIT},
                              {"Planet", JunoSTL::Qualifiers::PLANET},
                              {"Atmosphere", JunoSTL::Qualifiers::ATMOSPHERE},
                              {"Fuel", JunoSTL::Qualifiers::FUEL},
                              {"Time", JunoSTL::Qualifiers::TIME},
                              {"Performance", JunoSTL::Qualifiers::PERFORMANCE},
                              {"Terrain", JunoSTL::Qualifiers::TERRAIN},
                              {"ListOp", JunoSTL::Qualifiers::LISTOP},
                              {"Raycast", JunoSTL::Qualifiers::RAYCAST},
                              {"Target", JunoSTL::Qualifiers::TARGET},
                              {"Misc", JunoSTL::Qualifiers::MISC},
                              {"Socket", JunoSTL::Qualifiers::SOCKET}};

const std::map<JunoSTL::Qualifiers, std::string> JunoSTL::kQualifierReverseMap =
    {{JunoSTL::Qualifiers::COMMON, "Common"},
     {JunoSTL::Qualifiers::MATH, "Math"},
     {JunoSTL::Qualifiers::STRINGS, "Strings"},
     {JunoSTL::Qualifiers::INPUT, "Input"},
     {JunoSTL::Qualifiers::LISTS, "Lists"},
     {JunoSTL::Qualifiers::VECTOR, "Vector"},
     {JunoSTL::Qualifiers::GAME, "Game"},
     {JunoSTL::Qualifiers::CRAFT, "Craft"},
     {JunoSTL::Qualifiers::PART, "Part"},
     {JunoSTL::Qualifiers::CAMERA, "Camera"},
     {JunoSTL::Qualifiers::NAV, "Nav"},
     {JunoSTL::Qualifiers::ALTITUDE, "Altitude"},
     {JunoSTL::Qualifiers::VELOCITY, "Velocity"},
     {JunoSTL::Qualifiers::ORBIT, "Orbit"},
     {JunoSTL::Qualifiers::PLANET, "Planet"},
     {JunoSTL::Qualifiers::ATMOSPHERE, "Atmosphere"},
     {JunoSTL::Qualifiers::FUEL, "Fuel"},
     {JunoSTL::Qualifiers::TIME, "Time"},
     {JunoSTL::Qualifiers::PERFORMANCE, "Performance"},
     {JunoSTL::Qualifiers::TERRAIN, "Terrain"},
     {JunoSTL::Qualifiers::LISTOP, "ListOp"},
     {JunoSTL::Qualifiers::RAYCAST, "Raycast"},
     {JunoSTL::Qualifiers::TARGET, "Target"},
     {JunoSTL::Qualifiers::MISC, "Misc"},
     {JunoSTL::Qualifiers::SOCKET, "Socket"}};
}
