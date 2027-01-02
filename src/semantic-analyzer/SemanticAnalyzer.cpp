module;
#include <algorithm>
#include <cstddef>
#include <format>
#include <optional>
#include <string>
#include <unordered_map>
#include <utility>
#include <variant>
#include <vector>
module junopl.semantic;
import junopl.metadata;

/**
For visitors
 */
template <class... Ts> struct Overload : Ts... {
    using Ts::operator()...;
};

namespace JunoPL {
SourceRange SemanticAnalyzer::makeRange(const SourceLocation &start,
                                        const SourceLocation &end) {
    SourceRange range;
    range.fileId = start.fileId >= 0 ? start.fileId : end.fileId;
    range.start = start;
    range.end = end;
    if (range.end.isValid() && range.end.fileId < 0) {
        range.end.fileId = range.fileId;
    }
    return range;
}

void SemanticAnalyzer::includeLocation(SourceLocation &latest,
                                       const SourceLocation &candidate) {
    if (!candidate.isValid()) {
        return;
    }
    if (!latest.isValid() || candidate.line > latest.line ||
        (candidate.line == latest.line &&
         candidate.colEnd > latest.colEnd)) {
        latest = candidate;
    }
}

SourceLocation SemanticAnalyzer::expressionEnd(const Expression &expr) {
    SourceLocation end = expr.loc();
    std::visit(
        Overload{
            [&](const CallExpression &call) {
                for (const auto &param : call.params) {
                    if (param) {
                        includeLocation(end, expressionEnd(*param));
                    }
                }
            },
            [&](const ListIndex &listIndex) {
                if (listIndex.index) {
                    includeLocation(end, expressionEnd(*listIndex.index));
                }
            },
            [&](const BinaryOp &binOp) {
                if (binOp.lhs) {
                    includeLocation(end, expressionEnd(*binOp.lhs));
                }
                if (binOp.rhs) {
                    includeLocation(end, expressionEnd(*binOp.rhs));
                }
            },
            [&](const UnaryOp &unOp) {
                if (unOp.value) {
                    includeLocation(end, expressionEnd(*unOp.value));
                }
            },
            [&](const TernaryOp &ternary) {
                if (ternary.condition) {
                    includeLocation(end, expressionEnd(*ternary.condition));
                }
                if (ternary.valueIfTrue) {
                    includeLocation(end, expressionEnd(*ternary.valueIfTrue));
                }
                if (ternary.valueIfFalse) {
                    includeLocation(end, expressionEnd(*ternary.valueIfFalse));
                }
            },
            [](const auto &) {},
        },
        expr.value);
    return end;
}

SourceLocation SemanticAnalyzer::rootEnd(const RootNode &root) {
    SourceLocation end = root.loc;
    for (const auto &node : root.body) {
        std::visit(
            Overload{
                [&](const ImportNode &importNode) {
                    includeLocation(end, importNode.loc);
                },
                [&](const EventNode &event) {
                    includeLocation(end, event.body.endLoc.isValid()
                                             ? event.body.endLoc
                                             : event.loc);
                },
                [&](const ReceiveSocketNode &recv) {
                    includeLocation(end, recv.body.endLoc.isValid()
                                             ? recv.body.endLoc
                                             : recv.loc);
                },
                [&](const FunctionNode &func) {
                    includeLocation(end, func.body.endLoc.isValid()
                                             ? func.body.endLoc
                                             : func.loc);
                },
                [&](const VarDeclaration &varDecl) {
                    includeLocation(end, varDecl.value
                                             ? expressionEnd(*varDecl.value)
                                             : varDecl.loc);
                },
                [&](const CustomExpression &expr) {
                    includeLocation(end, expr.expression
                                             ? expressionEnd(*expr.expression)
                                             : expr.loc);
                },
                [&](const ListDeclaration &listDecl) {
                    if (listDecl.values.empty()) {
                        includeLocation(end, listDecl.loc);
                    }
                    for (const auto &value : listDecl.values) {
                        if (value) {
                            includeLocation(end, expressionEnd(*value));
                        }
                    }
                },
            },
            node);
    }
    return end;
}

void SemanticAnalyzer::reset() {
    mScopes.clear();
    mReferences.clear();
    mCurrentScope = -1;
    mDiagnostics.clear();
    mFileNames.clear();
    mLoopDepth = 0;
    mValidateUses = false;
    mSocketsMod = false;
}

std::vector<Diagnostic> SemanticAnalyzer::analyze(const RootNode &root) {
    return analyze(root, false);
}

std::vector<Diagnostic> SemanticAnalyzer::analyze(const RootNode &root,
                                                  bool socketsMod) {
    return validate(root, socketsMod);
}

std::vector<Diagnostic>
SemanticAnalyzer::analyze(const RootNode &root,
                          const std::vector<SourceFile> &files) {
    return analyze(root, files, false);
}

std::vector<Diagnostic>
SemanticAnalyzer::analyze(const RootNode &root,
                          const std::vector<SourceFile> &files,
                          bool socketsMod) {
    return validate(root, files, socketsMod);
}

void SemanticAnalyzer::collect(const RootNode &root) {
    collect(root, false);
}

void SemanticAnalyzer::collect(const RootNode &root, bool socketsMod) {
    collect(root, {}, socketsMod);
}

void SemanticAnalyzer::collect(const RootNode &root,
                               const std::vector<SourceFile> &files) {
    collect(root, files, false);
}

void SemanticAnalyzer::collect(const RootNode &root,
                               const std::vector<SourceFile> &files,
                               bool socketsMod) {
    run(root, files, false, socketsMod);
}

std::vector<Diagnostic> SemanticAnalyzer::validate(const RootNode &root) {
    return validate(root, false);
}

std::vector<Diagnostic> SemanticAnalyzer::validate(const RootNode &root,
                                                   bool socketsMod) {
    return validate(root, {}, socketsMod);
}

std::vector<Diagnostic>
SemanticAnalyzer::validate(const RootNode &root,
                           const std::vector<SourceFile> &files) {
    return validate(root, files, false);
}

std::vector<Diagnostic>
SemanticAnalyzer::validate(const RootNode &root,
                           const std::vector<SourceFile> &files,
                           bool socketsMod) {
    run(root, files, true, socketsMod);
    return std::move(mDiagnostics);
}

void SemanticAnalyzer::run(const RootNode &root,
                           const std::vector<SourceFile> &files,
                           bool validateUses, bool socketsMod) {
    reset();
    mValidateUses = validateUses;
    mSocketsMod = socketsMod;
    mFileNames.reserve(files.size());
    for (const auto &file : files) {
        mFileNames.push_back(file.path.string());
    }
    pushScope(makeRange(root.loc, rootEnd(root))); // global scope

    // Pass 1: hoist / declare every top-level symbol so definitions can be
    // referenced from anywhere, regardless of source order.
    for (const auto &node : root.body) {
        std::visit(
            Overload{
                [](const ImportNode &) {
                    // resolved by the file reader
                },
                [this](const EventNode &event) {
                    declare(Symbol{event.identifier, Symbol::Kind::Event,
                                   event.params.size(), event.loc, {},
                                   event.params, event.docs,
                                   event.identifierLoc});
                },
                [](const ReceiveSocketNode &) {
                    // receive socket handler names are not referenced by
                    // other Juno code
                },
                [this](const FunctionNode &func) {
                    declare(Symbol{func.identifier,
                                   Symbol::Kind::Instruction,
                                   func.params.size(), func.loc, {},
                                   func.params, func.docs,
                                   func.identifierLoc});
                },
                [this](const VarDeclaration &varDecl) {
                    declare(Symbol{varDecl.identifier,
                                   Symbol::Kind::Variable, 0, varDecl.loc, {},
                                   {}, varDecl.docs, varDecl.identifierLoc});
                },
                [this](const CustomExpression &expr) {
                    declare(Symbol{expr.identifier, Symbol::Kind::Expression,
                                   expr.params.size(), expr.loc, {},
                                   expr.params, expr.docs,
                                   expr.identifierLoc});
                },
                [this](const ListDeclaration &listDecl) {
                    declare(Symbol{listDecl.identifier, Symbol::Kind::List, 0,
                                   listDecl.loc, {}, {}, listDecl.docs,
                                   listDecl.identifierLoc});
                },
            },
            node);
    }

    // Pass 2: visit bodies and initializer expressions — all symbols are now
    // in scope, so forward references resolve.
    for (const auto &node : root.body) {
        std::visit(
            Overload{
                [](const ImportNode &) {
                    // resolved by the file reader
                },
                [this](const EventNode &event) {
                    pushScope(makeRange(event.loc, event.body.endLoc));
                    for (std::size_t i = 0; i < event.params.size(); ++i) {
                        const SourceLocation loc =
                            i < event.paramLocs.size() ? event.paramLocs[i]
                                                       : event.identifierLoc;
                        declare(Symbol{event.params[i], Symbol::Kind::Parameter,
                                       0, loc, {}, {}, {}, loc});
                    }
                    declareBuiltinList(
                        std::string(kDataName),
                        event.identifierLoc.isValid() ? event.identifierLoc
                                                      : event.loc,
                        "Built-in list carrying custom event parameters.");
                    visitBody(event.body);
                    popScope();
                },
                [this](const ReceiveSocketNode &recv) {
                    pushScope(makeRange(recv.loc, recv.body.endLoc));
                    for (std::size_t i = 0; i < recv.params.size(); ++i) {
                        const SourceLocation loc =
                            i < recv.paramLocs.size() ? recv.paramLocs[i]
                                                      : recv.loc;
                        declare(Symbol{recv.params[i], Symbol::Kind::Parameter,
                                       0, loc, {}, {}, {}, loc});
                    }
                    declareBuiltinList(
                        std::string(kDataName), recv.loc,
                        "Built-in list carrying socket receive parameters.");
                    visitBody(recv.body);
                    popScope();
                },
                [this](const FunctionNode &func) {
                    pushScope(makeRange(func.loc, func.body.endLoc));
                    for (std::size_t i = 0; i < func.params.size(); ++i) {
                        const SourceLocation loc =
                            i < func.paramLocs.size() ? func.paramLocs[i]
                                                      : func.identifierLoc;
                        declare(Symbol{func.params[i], Symbol::Kind::Parameter,
                                       0, loc, {}, {}, {}, loc});
                    }
                    visitBody(func.body);
                    popScope();
                },
                [this](const VarDeclaration &varDecl) {
                    if (varDecl.value) {
                        visitExpression(*varDecl.value);
                    }
                },
                [this](const CustomExpression &expr) {
                    pushScope(makeRange(
                        expr.loc, expr.expression
                                      ? expressionEnd(*expr.expression)
                                      : expr.loc));
                    for (std::size_t i = 0; i < expr.params.size(); ++i) {
                        const SourceLocation loc =
                            i < expr.paramLocs.size() ? expr.paramLocs[i]
                                                      : expr.identifierLoc;
                        declare(Symbol{expr.params[i], Symbol::Kind::Parameter,
                                       0, loc, {}, {}, {}, loc});
                    }
                    if (expr.expression) {
                        visitExpression(*expr.expression);
                    }
                    popScope();
                },
                [this](const ListDeclaration &listDecl) {
                    for (const auto &value : listDecl.values) {
                        if (value) {
                            visitExpression(*value);
                        }
                    }
                },
            },
            node);
    }

    popScope(); // global scope

    std::sort(mReferences.begin(), mReferences.end(),
              [](const Reference &a, const Reference &b) {
                  if (a.loc.fileId != b.loc.fileId) {
                      return a.loc.fileId < b.loc.fileId;
                  }
                  if (a.loc.line != b.loc.line) {
                      return a.loc.line < b.loc.line;
                  }
                  if (a.loc.colStart != b.loc.colStart) {
                      return a.loc.colStart < b.loc.colStart;
                  }
                  return a.loc.colEnd < b.loc.colEnd;
              });
}

void SemanticAnalyzer::visitBody(const Body &body) {
    pushScope(makeRange(body.loc, body.endLoc));
    for (const auto &statement : body.body) {
        if (statement) {
            visitStatement(*statement);
        }
    }
    popScope();
}

void SemanticAnalyzer::visitExpression(const Expression &expr) {
    std::visit(
        Overload{
            [this](const Value &value) {
                if (value.kind == Value::Kind::Identifier) {
                    expect(value.value, value.loc, ReferenceKind::Value);
                }
            },
            [this](const CallExpression &call) {
                const SourceLocation identifierLoc =
                    call.identifierLoc.isValid() ? call.identifierLoc
                                                 : call.loc;
                if (!call.qualifier.empty()) {
                    expectQualified(call.qualifier, call.identifier,
                                    call.params.size(),
                                    FunctionInfo::Operations::EXPRESSION,
                                    call.loc, identifierLoc);
                } else {
                    expectCallable(call.identifier, call.params.size(),
                                   Symbol::Kind::Expression, "an expression",
                                   identifierLoc, ReferenceKind::Call);
                }
                for (const auto &param : call.params) {
                    if (param) {
                        visitExpression(*param);
                    }
                }
            },
            [this](const ListIndex &listIndex) {
                expectList(listIndex.identifier, listIndex.loc,
                           ReferenceKind::ListIndex);
                if (listIndex.index) {
                    visitExpression(*listIndex.index);
                }
            },
            [this](const BinaryOp &binOp) {
                visitExpression(*binOp.lhs);
                visitExpression(*binOp.rhs);
            },
            [this](const UnaryOp &unOp) { visitExpression(*unOp.value); },
            [this](const TernaryOp &ternary) {
                visitExpression(*ternary.condition);
                visitExpression(*ternary.valueIfTrue);
                visitExpression(*ternary.valueIfFalse);
            },
            [](const auto &) {},
        },
        expr.value);
}

void SemanticAnalyzer::visitStatement(const Statements &statement) {
    std::visit(
        Overload{[this](const Body &body) { visitBody(body); },
                 [this](const VarDeclaration &varDecl) {
                     if (varDecl.value) {
                         visitExpression(*varDecl.value);
                     }
                     declare(Symbol{varDecl.identifier,
                                    Symbol::Kind::Variable, 0, varDecl.loc, {},
                                    {}, varDecl.docs,
                                    varDecl.identifierLoc});
                 },
                 [this](const VarAssignment &varAssign) {
                     if (varAssign.indexExpr) {
                         expectList(varAssign.identifier, varAssign.loc,
                                    ReferenceKind::Assignment);
                         visitExpression(*varAssign.indexExpr);
                     } else {
                         expect(varAssign.identifier, varAssign.loc,
                                ReferenceKind::Assignment);
                     }
                     if (varAssign.value) {
                         visitExpression(*varAssign.value);
                     }
                 },
                 [this](const ListDeclaration &listDecl) {
                     for (const auto &value : listDecl.values) {
                         if (value) {
                             visitExpression(*value);
                         }
                     }
                     declare(Symbol{listDecl.identifier, Symbol::Kind::List, 0,
                                    listDecl.loc, {}, {}, listDecl.docs,
                                    listDecl.identifierLoc});
                 },
                 [this](const DoInstruction &doInstr) {
                      const SourceLocation identifierLoc =
                          doInstr.identifierLoc.isValid()
                              ? doInstr.identifierLoc
                              : doInstr.loc;
                      if (!doInstr.qualifier.empty()) {
                          expectQualified(doInstr.qualifier,
                                          doInstr.identifier,
                                          doInstr.params.size(),
                                          FunctionInfo::Operations::INSTRUCTION,
                                          doInstr.loc, identifierLoc);
                      } else {
                          expectCallable(doInstr.identifier,
                                         doInstr.params.size(),
                                         Symbol::Kind::Instruction,
                                         "an instruction", identifierLoc,
                                         ReferenceKind::Instruction);
                      }
                      for (const auto &param : doInstr.params) {
                         if (param) {
                             visitExpression(*param);
                         }
                     }
                 },
                 [this](const BreakStatement &brk) {
                     if (mValidateUses && mLoopDepth == 0) {
                         mDiagnostics.emplace_back(
                             "'break' is only allowed inside a loop", brk.loc);
                     }
                 },
                 [this](const ConditionalStatement &cond) {
                     visitExpression(*cond.ifStatement.condition);
                     visitBody(cond.ifStatement.body);
                     for (const auto &elif : cond.elifStatements) {
                         visitExpression(*elif.condition);
                         visitBody(elif.body);
                     }
                     visitBody(cond.elseStatement);
                 },
                 [this](const EmitEvent &emitEv) {
                     // avoided checking ident to allow other crafts to use
                     // pure vizzy
                     for (const auto &par : emitEv.params) {
                         if (par) {
                             visitExpression(*par);
                         }
                     }
                 },
                 [this](const RepeatLoop &repeatLoop) {
                     visitExpression(*repeatLoop.repeatNumber);
                     ++mLoopDepth;
                     visitBody(repeatLoop.body);
                     --mLoopDepth;
                 },
                 [this](const WhileLoop &whileLoop) {
                     visitExpression(*whileLoop.condition);
                     ++mLoopDepth;
                     visitBody(whileLoop.body);
                     --mLoopDepth;
                 },
                 [this](const ForLoop &forLoop) {
                     pushScope(makeRange(forLoop.loc, forLoop.body.endLoc));
                     declare(Symbol{forLoop.iterator,
                                    Symbol::Kind::Variable, 0, forLoop.loc, {},
                                    {}, {}, forLoop.iteratorLoc});
                     visitExpression(*forLoop.start);
                     visitExpression(*forLoop.end);
                     visitExpression(*forLoop.by);
                     ++mLoopDepth;
                     for (const auto &statement : forLoop.body.body) {
                         if (statement) {
                             visitStatement(*statement);
                         }
                     }
                     --mLoopDepth;
                     popScope();
                 }},
        statement.statement);
}

bool SemanticAnalyzer::rangeContains(const SourceRange &range, int file,
                                     int line, int col) {
    if (range.fileId != file || !range.start.isValid()) {
        return false;
    }
    const auto &start = range.start;
    if (line < start.line || (line == start.line && col < start.colStart)) {
        return false;
    }
    if (!range.end.isValid()) {
        return true;
    }
    const auto &end = range.end;
    if (line > end.line || (line == end.line && col >= end.colEnd)) {
        return false;
    }
    return true;
}

bool SemanticAnalyzer::declaredAfterCursor(const SourceLocation &loc, int line,
                                           int col) {
    return loc.line > line || (loc.line == line && loc.colStart > col);
}

bool SemanticAnalyzer::tokenContains(const SourceLocation &loc, int file,
                                     int line, int col) {
    if (loc.fileId != file || loc.line != line || loc.colStart < 0) {
        return false;
    }
    if (loc.colEnd > loc.colStart) {
        return col >= loc.colStart && col < loc.colEnd;
    }
    return col == loc.colStart;
}

int SemanticAnalyzer::scopeDepth(int index) const {
    int depth = 0;
    while (index >= 0 &&
           mScopes[static_cast<std::size_t>(index)].parent >= 0) {
        index = mScopes[static_cast<std::size_t>(index)].parent;
        ++depth;
    }
    return depth;
}

std::unordered_map<std::string, Symbol>
SemanticAnalyzer::symbolsAtPosition(int file, int line, int col) const {
    std::unordered_map<std::string, Symbol> result;
    if (mScopes.empty()) {
        return result;
    }

    // Find the innermost (deepest) scope containing the position.
    int innermost = -1;
    int innermostDepth = -1;
    for (std::size_t i = 0; i < mScopes.size(); ++i) {
        if (!rangeContains(mScopes[i].range, file, line, col)) {
            continue;
        }
        const int index = static_cast<int>(i);
        const int depth = scopeDepth(index);
        if (depth > innermostDepth ||
            (depth == innermostDepth && index > innermost)) {
            innermost = index;
            innermostDepth = depth;
        }
    }

    // Walk outward through enclosing scopes. Local declarations only become
    // visible once the cursor reaches them; the global scope is hoisted.
    for (int scopeIndex = innermost; scopeIndex >= 0;) {
        const auto &scope = mScopes[static_cast<std::size_t>(scopeIndex)];
        const bool hoisted = scopeIndex == 0;
        for (const auto &[name, symbol] : scope.symbols) {
            if (result.contains(name)) {
                continue; // shadowed by a nearer scope
            }
            if (!hoisted) {
                if (symbol.declaredAt.fileId != file) {
                    continue;
                }
                if (declaredAfterCursor(symbol.declaredAt, line, col)) {
                    continue;
                }
            }
            result.emplace(name, symbol);
        }
        scopeIndex = scope.parent;
    }
    return result;
}

std::optional<Reference>
SemanticAnalyzer::resolveAtPosition(int file, int line, int col) const {
    for (const auto &reference : mReferences) {
        if (tokenContains(reference.loc, file, line, col)) {
            return reference;
        }
    }
    return std::nullopt;
}

void SemanticAnalyzer::pushScope(const SourceRange &range) {
    Scope scope;
    scope.parent = mCurrentScope;
    scope.range = range;
    scope.order = mScopes.size();
    mScopes.push_back(std::move(scope));
    mCurrentScope = static_cast<int>(mScopes.size()) - 1;
}

void SemanticAnalyzer::popScope() {
    if (mCurrentScope >= 0) {
        mCurrentScope = mScopes[static_cast<std::size_t>(mCurrentScope)].parent;
    }
}

std::optional<Symbol> SemanticAnalyzer::lookup(const std::string &name) const {
    auto resolved = resolveName(name);
    if (!resolved) {
        return std::nullopt;
    }
    return resolved->second;
}

std::optional<std::pair<int, Symbol>>
SemanticAnalyzer::resolveName(const std::string &name) const {
    int scopeIndex = mCurrentScope;
    while (scopeIndex >= 0) {
        const auto &scope = mScopes[static_cast<std::size_t>(scopeIndex)];
        auto found = scope.symbols.find(name);
        if (found != scope.symbols.end()) {
            return std::make_pair(scopeIndex, found->second);
        }
        scopeIndex = scope.parent;
    }
    return std::nullopt;
}

std::optional<Symbol>
SemanticAnalyzer::recordUse(const std::string &name, const SourceLocation &loc,
                            ReferenceKind kind) {
    Reference reference;
    reference.name = name;
    reference.loc = loc;
    reference.kind = kind;
    auto resolved = resolveName(name);
    if (resolved) {
        reference.scopeIndex = resolved->first;
        reference.symbol = resolved->second;
        mReferences.push_back(std::move(reference));
        return resolved->second;
    }
    mReferences.push_back(std::move(reference));
    return std::nullopt;
}

void SemanticAnalyzer::recordQualifiedUse(
    const std::string &qualifier, const std::string &identifier,
    const SourceLocation &loc, ReferenceKind kind,
    std::optional<FunctionInfo> function) {
    Reference reference;
    reference.name = identifier;
    reference.qualifier = qualifier;
    reference.loc = loc;
    reference.kind = kind;
    reference.stdlib = std::move(function);
    mReferences.push_back(std::move(reference));
}

void SemanticAnalyzer::recordDeclaration(int scopeIndex,
                                         const Symbol &symbol) {
    Reference reference;
    reference.name = symbol.name;
    reference.loc = symbol.nameLoc.isValid() ? symbol.nameLoc
                                             : symbol.declaredAt;
    reference.kind = ReferenceKind::Declaration;
    reference.scopeIndex = scopeIndex;
    reference.symbol = symbol;
    mReferences.push_back(std::move(reference));
}

bool SemanticAnalyzer::expect(const std::string &name,
                              const SourceLocation &source,
                              ReferenceKind kind) {
    auto symbol = recordUse(name, source, kind);
    if (mValidateUses && !symbol.has_value()) {
        mDiagnostics.emplace_back(std::format("'{}' is not defined", name),
                                  source);
    }
    return symbol.has_value();
}

bool SemanticAnalyzer::expectCallable(const std::string &name,
                                      std::size_t argCount,
                                      Symbol::Kind expectedKind,
                                      const char *expectedKindDescription,
                                      const SourceLocation &source,
                                      ReferenceKind kind) {
    auto symbol = recordUse(name, source, kind);
    if (!mValidateUses) {
        return symbol.has_value();
    }
    if (!symbol.has_value()) {
        mDiagnostics.emplace_back(std::format("'{}' is not defined", name),
                                  source);
        return false;
    }
    if (symbol->kind != expectedKind) {
        mDiagnostics.emplace_back(
            std::format("'{}' is not {}", name, expectedKindDescription),
            source);
        return false;
    }
    if (argCount != symbol->arity) {
        mDiagnostics.emplace_back(
            std::format("'{}' expects {} {}, got {}", name, symbol->arity,
                        symbol->arity == 1 ? "argument" : "arguments",
                        argCount),
            source);
        return false;
    }
    return true;
}

bool SemanticAnalyzer::expectList(const std::string &name,
                                  const SourceLocation &source,
                                  ReferenceKind kind) {
    auto symbol = recordUse(name, source, kind);
    if (!mValidateUses) {
        return symbol.has_value();
    }
    if (!symbol.has_value()) {
        mDiagnostics.emplace_back(std::format("'{}' is not defined", name),
                                  source);
        return false;
    }
    if (symbol->kind != Symbol::Kind::List) {
        mDiagnostics.emplace_back(
            std::format("'{}' is not a list", name), source);
        return false;
    }
    return true;
}

bool SemanticAnalyzer::isQualifierAvailable(
    const std::string &qualifier) const {
    const auto resolved = JunoSTL::tryQualifierFromString(qualifier);
    if (!resolved.has_value()) {
        return false;
    }
    return !JunoSTL::requiresSocketsMod(*resolved) || mSocketsMod;
}

bool SemanticAnalyzer::expectQualified(const std::string &qualifier,
                                       const std::string &identifier,
                                       std::size_t argCount,
                                       FunctionInfo::Operations op,
                                       const SourceLocation &source,
                                       const SourceLocation &identifierLoc) {
    const SourceLocation loc =
        identifierLoc.isValid() ? identifierLoc : source;
    const bool available = isQualifierAvailable(qualifier);
    auto func = available ? JunoSTL::find(qualifier, identifier, op)
                          : std::optional<FunctionInfo>{};
    recordQualifiedUse(
        qualifier, identifier, loc,
        op == FunctionInfo::Operations::INSTRUCTION ? ReferenceKind::Instruction
                                                    : ReferenceKind::Call,
        func);
    if (!mValidateUses) {
        return true;
    }
    if (!available) {
        mDiagnostics.emplace_back(
            std::format("'{}' requires socketsMod to be enabled in config.json",
                        qualifier),
            loc);
        return false;
    }
    if (func.has_value()) {
        if (!func->accepts(argCount)) {
            mDiagnostics.emplace_back(
                std::format("'{}.{}' expects {}, got {}", qualifier, identifier,
                            func->describeArities(), argCount),
                loc);
            return false;
        }
        return true;
    }
    mDiagnostics.emplace_back(
        std::format("'{}.{}' is not defined in the standard library", qualifier,
                    identifier),
        loc);
    return false;
}

void SemanticAnalyzer::declareBuiltinList(const std::string &name,
                                          const SourceLocation &declaredAt,
                                          const std::string &docs) {
    Symbol symbol{name, Symbol::Kind::List, 0, declaredAt, {}, {}, docs, {}};
    if (declaredAt.fileId >= 0 &&
        static_cast<std::size_t>(declaredAt.fileId) < mFileNames.size()) {
        symbol.fileName =
            mFileNames[static_cast<std::size_t>(declaredAt.fileId)];
    }
    auto &symbols =
        mScopes[static_cast<std::size_t>(mCurrentScope)].symbols;
    symbols.emplace(name, std::move(symbol));
}

bool SemanticAnalyzer::declare(Symbol symbol) {
    if (symbol.fileName.empty() && symbol.declaredAt.fileId >= 0 &&
        static_cast<std::size_t>(symbol.declaredAt.fileId) <
            mFileNames.size()) {
        symbol.fileName =
            mFileNames[static_cast<std::size_t>(symbol.declaredAt.fileId)];
    }
    const SourceLocation nameLoc =
        symbol.nameLoc.isValid() ? symbol.nameLoc : symbol.declaredAt;
    auto &scope = mScopes[static_cast<std::size_t>(mCurrentScope)];
    auto &symbols = scope.symbols;
    if (auto existing = symbols.find(symbol.name); existing != symbols.end()) {
        // Multiple handlers may share the same event name: Vizzy emits each
        // handler as its own thread. Keep the first event as the canonical
        // symbol for completion, but let every handler declaration resolve to
        // itself.
        const bool duplicateEvent =
            symbol.kind == Symbol::Kind::Event &&
            existing->second.kind == Symbol::Kind::Event;
        // Still record the duplicate declaration at its own identifier so the
        // cursor resolves there, but point it at the original symbol.
        Reference reference;
        reference.name = symbol.name;
        reference.loc = nameLoc;
        reference.kind = ReferenceKind::Declaration;
        reference.scopeIndex = mCurrentScope;
        reference.symbol = duplicateEvent ? symbol : existing->second;
        mReferences.push_back(std::move(reference));
        if (mValidateUses && !duplicateEvent) {
            mDiagnostics.emplace_back(
                std::format("'{}' is already declared in this scope",
                            symbol.name),
                nameLoc);
        }
        return false;
    }
    auto [inserted, accepted] =
        symbols.emplace(symbol.name, std::move(symbol));
    if (accepted) {
        recordDeclaration(mCurrentScope, inserted->second);
    }
    return accepted;
}

}
