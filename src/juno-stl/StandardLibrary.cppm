/**
Contains the standard library registry: every valid qualified call, with the
operations (instruction vs expression), signatures, documentation, and query
APIs used by validation, completion, hover, and signature help. The definitions
live in FunctionRegistry.cpp.
 */
module;
#include <cstddef>
#include <map>
#include <optional>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>
export module junopl.stl;
export import junopl.stl.functionsignature;

namespace JunoPL {
export class JunoSTL {
  public:
    /**
    Converts a qualifier string (e.g. "Math", "String") to a Qualifiers
    enum value. Returns COMMON when the string is empty or unknown.
     */
    static FunctionInfo::Qualifiers
    qualifierFromString(const std::string &qualifier);

    /**
    Parses a qualifier string, returning std::nullopt for unknown non-empty
    qualifiers. An empty string maps to COMMON.
     */
    static std::optional<FunctionInfo::Qualifiers>
    tryQualifierFromString(const std::string &qualifier);

    /**
    Converts a Qualifiers enum value back to its string form (e.g. "Math").
    Returns "Common" for Qualifiers::COMMON or any unknown value.
     */
    static std::string qualifierToString(FunctionInfo::Qualifiers qualifier);

    /** Returns every known qualifier for qualifier completion. */
    static std::vector<FunctionInfo::Qualifiers> qualifiers();

    /** Returns qualifiers available for completion under socketsMod. */
    static std::vector<FunctionInfo::Qualifiers> qualifiers(bool socketsMod);

    /** True when the qualifier's functions require socketsMod in config. */
    static bool requiresSocketsMod(FunctionInfo::Qualifiers qualifier);

    /** True when the qualifier is known and allowed under socketsMod. */
    static bool isQualifierAvailable(FunctionInfo::Qualifiers qualifier,
                                     bool socketsMod);

    /** String-qualifier variant of isQualifierAvailable. */
    static bool isQualifierAvailable(const std::string &qualifier,
                                     bool socketsMod);

    /**
    To find registered definition in the standard library by enum qualifier.
    Returns the first registered function for the name (instruction or
    expression); use the operation-aware overload to pick one.
     */
    static std::optional<FunctionInfo> find(FunctionInfo::Qualifiers q,
                                            const std::string &ident);

    /** Config-aware variant of find; returns nullopt for disabled qualifiers. */
    static std::optional<FunctionInfo> find(FunctionInfo::Qualifiers q,
                                            const std::string &ident,
                                            bool socketsMod);

    /**
    To find registered definition in the standard library by string qualifier
     */
    static std::optional<FunctionInfo> find(const std::string &qualifier,
                                            const std::string &ident);

    /** Config-aware string-qualifier variant of find. */
    static std::optional<FunctionInfo> find(const std::string &qualifier,
                                            const std::string &ident,
                                            bool socketsMod);

    /**
    To find a registered function matching both qualifier and operation type.
    Use this when the call site is known to be either an instruction (do)
    or an expression, so only functions registered for that context match.
    The same name can be registered for both contexts, e.g. Input.throttle(x)
    as an instruction and Input.throttle() as an expression.
     */
    static std::optional<FunctionInfo> find(FunctionInfo::Qualifiers q,
                                            const std::string &ident,
                                            FunctionInfo::Operations op);

    /** Config-aware operation-aware find. */
    static std::optional<FunctionInfo> find(FunctionInfo::Qualifiers q,
                                            const std::string &ident,
                                            FunctionInfo::Operations op,
                                            bool socketsMod);

    /**
    String-qualifier variant of the operation-aware find.
     */
    static std::optional<FunctionInfo> find(const std::string &qualifier,
                                            const std::string &ident,
                                            FunctionInfo::Operations op);

    /** Config-aware string-qualifier operation-aware find. */
    static std::optional<FunctionInfo> find(const std::string &qualifier,
                                            const std::string &ident,
                                            FunctionInfo::Operations op,
                                            bool socketsMod);

    /**
    Returns every function registered for the qualifier and operation type,
    sorted by identifier. Used for member completion after a qualifier.
     */
    static std::vector<FunctionInfo> functions(FunctionInfo::Qualifiers q,
                                               FunctionInfo::Operations op);

    /** Config-aware functions query; empty for disabled qualifiers. */
    static std::vector<FunctionInfo> functions(FunctionInfo::Qualifiers q,
                                               FunctionInfo::Operations op,
                                               bool socketsMod);

    /**
    Returns every function registered for the qualifier across operations,
    sorted by identifier.
     */
    static std::vector<FunctionInfo> functions(FunctionInfo::Qualifiers q);

    /** Config-aware functions query across operations. */
    static std::vector<FunctionInfo> functions(FunctionInfo::Qualifiers q,
                                               bool socketsMod);

    /**
    Returns the signature accepting argCount for a qualified call, used by
    signature help. Returns std::nullopt when no signature matches.
     */
    static std::optional<Signature> signatureFor(FunctionInfo::Qualifiers q,
                                                 const std::string &ident,
                                                 FunctionInfo::Operations op,
                                                 std::size_t argCount);

    /** Config-aware signatureFor. */
    static std::optional<Signature> signatureFor(FunctionInfo::Qualifiers q,
                                                 const std::string &ident,
                                                 FunctionInfo::Operations op,
                                                 std::size_t argCount,
                                                 bool socketsMod);

    /**
    String-qualifier variant of signatureFor.
     */
    static std::optional<Signature> signatureFor(const std::string &qualifier,
                                                 const std::string &ident,
                                                 FunctionInfo::Operations op,
                                                 std::size_t argCount);

    /** Config-aware string-qualifier variant of signatureFor. */
    static std::optional<Signature> signatureFor(const std::string &qualifier,
                                                 const std::string &ident,
                                                 FunctionInfo::Operations op,
                                                 std::size_t argCount,
                                                 bool socketsMod);

  private:
    /**
    Every standard-library function, keyed by (qualifier, identifier) so the
    map stays sorted for lookup. Each key maps to one entry per operation —
    the same name can be both an instruction and an expression — and each
    entry carries its signatures and docs.
     */
    static const std::map<std::pair<FunctionInfo::Qualifiers, std::string>,
                          std::vector<FunctionInfo>>
        mRegistry;

    static const std::unordered_map<std::string, FunctionInfo::Qualifiers>
        kQualifierMap;

    static const std::map<FunctionInfo::Qualifiers, std::string>
        kQualifierReverseMap;
};
}
