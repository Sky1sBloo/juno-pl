module;
#include <algorithm>
#include <array>
#include <optional>
#include <span>
#include <string_view>

module junopl.metadata;

namespace JunoPL {
namespace {

using enum Keyword;
using enum KeywordCategory;

// Grouped by category in enum order; keywordsIn() relies on this layout.
constexpr std::array<KeywordInfo, 29> kKeywords = {{
    // Top-level declarations
    {PROGRAM, "program", TOP_LEVEL, "Declares the program name."},
    {IMPORT, "import", TOP_LEVEL, "Imports another Juno source file."},
    {VAR, "var", TOP_LEVEL, "Declares a variable."},
    {LIST, "list", TOP_LEVEL, "Declares a list."},
    {ON, "on", TOP_LEVEL, "Declares an event handler."},
    {INSTR, "instr", TOP_LEVEL, "Declares a custom instruction."},
    {EXPR, "expr", TOP_LEVEL, "Declares a custom expression."},
    {RECEIVE, "receive", TOP_LEVEL, "Declares a socket receive handler."},

    // Statements and statement fragments
    {IF, "if", STATEMENT, "Runs a block when the condition is true."},
    {ELIF, "elif", STATEMENT,
     "Runs a block when earlier conditions were false and this one is true."},
    {ELSE, "else", STATEMENT,
     "Runs a block when all preceding conditions were false."},
    {FOR, "for", STATEMENT, "Repeats a block over a numeric range."},
    {FROM, "from", STATEMENT, "Sets the starting value of a for loop."},
    {TO, "to", STATEMENT,
     "Sets the ending value of a for loop or the target of an emit."},
    {BY, "by", STATEMENT, "Sets the step of a for loop."},
    {REPEAT, "repeat", STATEMENT, "Repeats a block a fixed number of times."},
    {WHILE, "while", STATEMENT, "Repeats a block while the condition is true."},
    {BREAK, "break", STATEMENT, "Exits the innermost loop."},
    {DO, "do", STATEMENT, "Calls an instruction."},
    {INLINE, "inline", STATEMENT,
     "Marks an inline instruction block after do."},
    {EMIT, "emit", STATEMENT, "Emits a custom event."},
    {CRAFT, "craft", STATEMENT, "Emit target: the current craft."},
    {NEARBY, "nearby", STATEMENT, "Emit target: nearby crafts."},
    {SCRIPT, "script", STATEMENT, "Emit target: the current script."},

    // Expressions
    {AND, "and", EXPRESSION, "Logical AND operator."},
    {OR, "or", EXPRESSION, "Logical OR operator."},
    {NOT, "not", EXPRESSION, "Logical NOT operator."},
    {TRUE, "true", EXPRESSION, "Boolean true literal."},
    {FALSE, "false", EXPRESSION, "Boolean false literal."},
}};

constexpr std::array<EventInfo, 6> kEvents = {{
    {"start", "FlightStart", "flight-start", "Runs when the flight starts."},
    {"update", "ReceiveMessage", "receive-msg",
     "Runs when a message is received."},
    {"collision", "PartCollision", "part-collision",
     "Runs when a part collides."},
    {"dock", "Docked", "craft-docked", "Runs when the craft docks."},
    {"explode", "PartExplode", "part-explode", "Runs when a part explodes."},
    {"enterSOI", "ChangeSoi", "change-soi",
     "Runs when the craft enters a sphere of influence."},
}};

constexpr std::array<EmitTargetInfo, 3> kEmitTargets = {{
    {"script", "Emit the event to the current script."},
    {"craft", "Emit the event to the current craft."},
    {"nearby", "Emit the event to nearby crafts."},
}};

constexpr std::array<QualifierInfo, 25> kQualifiers = {{
    {"Math", false, "Mathematical expressions."},
    {"String", false, "Alias for Strings."},
    {"Strings", false, "String expressions."},
    {"Input", false, "Craft control inputs."},
    {"Lists", false, "List modification instructions and queries."},
    {"ListOp", false, "List operation expressions."},
    {"Vector", false, "Vector construction and math expressions."},
    {"Game", false, "Program flow, display, and game expressions."},
    {"Craft", false, "Craft control and telemetry."},
    {"Part", false, "Part instructions and queries."},
    {"Terrain", false, "Terrain queries."},
    {"Camera", false, "Camera controls and queries."},
    {"Nav", false, "Navigation telemetry."},
    {"Altitude", false, "Altitude telemetry."},
    {"Velocity", false, "Velocity telemetry."},
    {"Orbit", false, "Orbital telemetry."},
    {"Planet", false, "Planet and atmosphere telemetry."},
    {"Atmosphere", false, "Atmosphere telemetry."},
    {"Fuel", false, "Fuel telemetry."},
    {"Time", false, "Time queries."},
    {"Performance", false, "Performance telemetry."},
    {"Raycast", false, "Raycast expressions."},
    {"Target", false, "Target queries."},
    {"Misc", false, "Miscellaneous expressions."},
    {"Socket", true,
     "Sockets service mod instructions; requires socketsMod in config.json."},
}};

} // namespace

std::span<const KeywordInfo> keywords() { return kKeywords; }

std::span<const KeywordInfo> keywordsIn(KeywordCategory category) {
    auto first = std::find_if(kKeywords.begin(), kKeywords.end(),
                              [category](const KeywordInfo &keyword) {
                                  return keyword.category == category;
                              });
    auto last = std::find_if(first, kKeywords.end(),
                             [category](const KeywordInfo &keyword) {
                                 return keyword.category != category;
                             });
    return {first, last};
}

std::optional<EventInfo> findEvent(std::string_view name) {
    auto it = std::find_if(
        kEvents.begin(), kEvents.end(),
        [name](const EventInfo &event) { return event.junoName == name; });
    if (it == kEvents.end()) {
        return std::nullopt;
    }
    return *it;
}

std::span<const EventInfo> events() { return kEvents; }

std::span<const EmitTargetInfo> emitTargets() { return kEmitTargets; }

std::span<const QualifierInfo> qualifiers() { return kQualifiers; }

}