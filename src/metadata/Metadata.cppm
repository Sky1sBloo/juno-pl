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
export struct KeywordInfo {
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

export struct QualifierInfo {
    std::string_view name;
    bool requireSocketsMod = false;
    std::string_view docs;
};

export std::span<const KeywordInfo> keywords();
export std::span<const KeywordInfo> keywordsIn(KeywordCategory category);
export std::optional<EventInfo> findEvent(std::string_view name);
export std::span<const EventInfo> events();
export std::span<const EmitTargetInfo> emitTargets();
export std::span<const QualifierInfo> qualifiers();

export inline constexpr std::string_view kDataName = "data";
}