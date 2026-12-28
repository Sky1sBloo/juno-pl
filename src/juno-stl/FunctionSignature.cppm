module;
#include <cstddef>
#include <string>
#include <vector>
export module junopl.stl.functionsignature;

namespace JunoPL {
export struct ParameterInfo {
    std::string name;
    std::string docs;
};

export struct Signature {
    std::vector<ParameterInfo> parameters;
    bool variadic = false;

    /** True when argCount is accepted by this signature. Variadic
    signatures accept argCount at or above the listed parameter count. */
    bool accepts(std::size_t argCount) const;
};

export struct FunctionInfo {
    enum class Qualifiers {
        COMMON, // No qualifier
        // General utilities
        MATH,
        STRINGS,
        INPUT,
        LISTS,
        VECTOR,
        // Game information
        GAME,
        CRAFT,
        PART,
        CAMERA,
        // Flight and navigation
        NAV,
        ALTITUDE,
        VELOCITY,
        ORBIT,
        PLANET,
        ATMOSPHERE,
        FUEL,
        TIME,
        PERFORMANCE,
        TERRAIN,
        LISTOP,
        RAYCAST,
        TARGET,
        MISC,
        SOCKET
    };
    enum class Operations { INSTRUCTION, EXPRESSION };

    Qualifiers qualifier;
    Operations operation;
    std::string identifier;
    std::string docs;
    std::vector<Signature> signatures;

    /** True when any registered signature accepts argCount. */
    bool accepts(std::size_t argCount) const;

    /** Human-readable summary of the accepted argument counts. */
    std::string describeArities() const;
};
}
