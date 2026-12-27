module;
#include <cstddef>
#include <optional>
#include <string>
#include <unordered_map>
export module junopl.semantic.symbols;
import junopl.common.location;
import junopl.stl;
namespace JunoPL {
export struct Symbol {
    enum class Kind { VALUE, LIST };

    std::string name;
    Kind kind;
    std::size_t arity; // for callables
    SourceLocation declaredAt;
};

export struct Scope {
    // Index of the enclosing scope in the flattened scope tree; -1 for the
    // global scope.
    int parent = -1;
    // Source extent covered by the scope.
    SourceRange range;
    // Creation order in the scope tree, when known.
    std::optional<std::size_t> order;
    std::unordered_map<std::string, Symbol> symbols;
};
}
