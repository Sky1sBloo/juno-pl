module;
#include <cstddef>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>
export module junopl.semantic.symbols;
import junopl.common.location;
import junopl.stl;
namespace JunoPL {
export struct Symbol {
    enum class Kind {
        Variable,
        List,
        Parameter,
        Instruction,
        Expression,
        Event
    };

    std::string name;
    Kind kind;
    std::size_t arity; // for callables
    SourceLocation declaredAt;
    // Path of the file containing the declaration, when known.
    std::string fileName;
    // Parameter names for callables, in signature order.
    std::vector<std::string> parameters;
    // Documentation/hover text, empty when none.
    std::string docs;
    // Location of the declared identifier itself. `declaredAt` points at the
    // construct's leading token (`var`, `instr`, ...), while this points at
    // the name the user sees. For parameters both point at the parameter
    // token.
    SourceLocation nameLoc;
};

export enum class ReferenceKind {
    Declaration,
    Value,
    Call,
    Assignment,
    Instruction,
    ListIndex
};

/**
A single identifier occurrence in the source, collected during semantic
analysis. Declarations and uses share the same representation so editors can
answer hover/go-to-definition from one table. `loc` is the identifier token
span, not the surrounding statement.
 */
export struct Reference {
    std::string name;
    // Non-empty for qualified standard-library calls.
    std::string qualifier;
    SourceLocation loc;
    ReferenceKind kind = ReferenceKind::Value;
    // Scope containing the resolved user declaration, or -1 when unresolved
    // or when the target is a standard-library function.
    int scopeIndex = -1;
    std::optional<Symbol> symbol;
    std::optional<FunctionInfo> stdlib;

    bool isDeclaration() const { return kind == ReferenceKind::Declaration; }
    bool isResolved() const { return symbol.has_value() || stdlib.has_value(); }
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
