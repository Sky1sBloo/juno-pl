module;
#include <optional>
#include <span>
#include <string_view>
export module junopl.metadata;

/**
Language metadata, keywords, categories, are stored here
 */
namespace JunoPL {
export enum class KeywordCategory { TOP_LEVEL, STATEMENT, EXPRESSION };
export enum class Keyword {
    PROGRAM,
    IMPORT,
    AND,
    OR,
    NOT,
    IF,
    ELIF,
    ELSE,
    FOR,
    FROM,
    TO,
    BY,
    REPEAT,
    WHILE,
    BREAK,
    INSTR,
    DO,
    EXPR,
    ON,
    EMIT,
    CRAFT,
    NEARBY,
    SCRIPT,
    VAR,
    LIST,
    INLINE,
    TRUE,
    FALSE,
    RECEIVE
};
export struct KeywordInfo {
    Keyword id;
    std::string_view text;
    KeywordCategory category;
    std::string_view docs;
};

export struct EventInfo {
    std::string_view junoName;
    std::string_view xmlEvent;
    std::string_view xmlStyle;
    std::string_view docs;
};

export struct EmitTargetInfo {
    std::string_view name;
    std::string_view docs;
};

export enum class Qualifier {
    COMMON,
    MATH,
    STRINGS,
    INPUT,
    LISTS,
    VECTOR,
    GAME,
    CRAFT,
    PART,
    CAMERA,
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

export struct QualifierInfo {
    Qualifier id;
    std::string_view name;
    std::string_view docs;
    bool requiresSocketsMod = false;
    bool isAlias = false;
};

export std::span<const KeywordInfo> keywords();
export std::span<const KeywordInfo> keywordsIn(KeywordCategory category);
export std::optional<EventInfo> findEvent(std::string_view name);
export std::span<const EventInfo> events();
export std::span<const EmitTargetInfo> emitTargets();
export std::span<const QualifierInfo> qualifiers();

export inline constexpr std::string_view kDataName = "data";
}