module;
#include <cstddef>
#include <format>
#include <optional>
#include <string>
#include <unordered_map>
#include <utility>
#include <variant>
#include <vector>
module junopl.semantic;

/**
For visitors
 */
template <class... Ts> struct Overload : Ts... {
    using Ts::operator()...;
};

namespace JunoPL {
namespace {
std::optional<std::string> docsFromNode(const std::string &docs) {
    if (docs.empty()) {
        return std::nullopt;
    }
    return docs;
}
} // namespace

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
    mCurrentScope = -1;
    mDiagnostics.clear();
    mFileNames.clear();
    mValidateUses = false;
}

std::vector<Diagnostic> SemanticAnalyzer::analyze(const RootNode &root) {
    return validate(root);
}

std::vector<Diagnostic>
SemanticAnalyzer::analyze(const RootNode &root,
                          const std::vector<SourceFile> &files) {
    return validate(root, files);
}

void SemanticAnalyzer::collect(const RootNode &root) { collect(root, {}); }

void SemanticAnalyzer::collect(const RootNode &root,
                               const std::vector<SourceFile> &files) {
    run(root, files, false);
}

std::vector<Diagnostic> SemanticAnalyzer::validate(const RootNode &root) {
    return validate(root, {});
}

std::vector<Diagnostic>
SemanticAnalyzer::validate(const RootNode &root,
                           const std::vector<SourceFile> &files) {
    run(root, files, true);
    return std::move(mDiagnostics);
}

void SemanticAnalyzer::run(const RootNode &root,
                           const std::vector<SourceFile> &files,
                           bool validateUses) {
    reset();
    mValidateUses = validateUses;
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
                                   event.params, docsFromNode(event.docs)});
                },
                [](const ReceiveSocketNode &) {
                    // receive socket handler names are not referenced by
                    // other Juno code
                },
                [this](const FunctionNode &func) {
                    declare(Symbol{func.identifier,
                                   Symbol::Kind::Instruction,
                                   func.params.size(), func.loc, {},
                                   func.params, docsFromNode(func.docs)});
                },
                [this](const VarDeclaration &varDecl) {
                    declare(Symbol{varDecl.identifier,
                                   Symbol::Kind::Variable, 0, varDecl.loc, {},
                                   {}, docsFromNode(varDecl.docs)});
                },
                [this](const CustomExpression &expr) {
                    declare(Symbol{expr.identifier, Symbol::Kind::Expression,
                                   expr.params.size(), expr.loc, {},
                                   expr.params, docsFromNode(expr.docs)});
                },
                [this](const ListDeclaration &listDecl) {
                    declare(Symbol{listDecl.identifier, Symbol::Kind::List, 0,
                                   listDecl.loc, {}, {},
                                   docsFromNode(listDecl.docs)});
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
                    for (const auto &param : event.params) {
                        declare(Symbol{param, Symbol::Kind::Parameter, 0,
                                       event.loc, {}, {}, std::nullopt});
                    }
                    visitBody(event.body);
                    popScope();
                },
                [this](const ReceiveSocketNode &recv) {
                    pushScope(makeRange(recv.loc, recv.body.endLoc));
                    for (const auto &param : recv.params) {
                        declare(Symbol{param, Symbol::Kind::Parameter, 0,
                                       recv.loc, {}, {}, std::nullopt});
                    }
                    visitBody(recv.body);
                    popScope();
                },
                [this](const FunctionNode &func) {
                    pushScope(makeRange(func.loc, func.body.endLoc));
                    for (const auto &param : func.params) {
                        declare(Symbol{param, Symbol::Kind::Parameter, 0,
                                       func.loc, {}, {}, std::nullopt});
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
                    for (const auto &param : expr.params) {
                        declare(Symbol{param, Symbol::Kind::Parameter, 0,
                                       expr.loc, {}, {}, std::nullopt});
                    }
                    visitExpression(*expr.expression);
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
    if (!mValidateUses) {
        return;
    }
    std::visit(
        Overload{
            [this](const Value &value) {
                if (value.kind == Value::Kind::Identifier) {
                    expect(value.value, value.loc);
                }
            },
            [this](const CallExpression &call) {
                if (!call.qualifier.empty()) {
                    expectQualified(call.qualifier, call.identifier,
                                    call.params.size(),
                                    JunoSTL::Operations::EXPRESSION, call.loc);
                } else {
                    expect(call.identifier, call.loc);
                }
                for (const auto &param : call.params) {
                    if (param) {
                        visitExpression(*param);
                    }
                }
            },
            [this](const ListIndex &listIndex) {
                expect(listIndex.identifier, listIndex.loc);
                visitExpression(*listIndex.index);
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
                                    {}, docsFromNode(varDecl.docs)});
                 },
                 [this](const VarAssignment &varAssign) {
                     expect(varAssign.identifier, varAssign.loc);
                     if (varAssign.indexExpr) {
                         visitExpression(*varAssign.indexExpr);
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
                                    listDecl.loc, {}, {},
                                    docsFromNode(listDecl.docs)});
                 },
                 [this](const DoInstruction &doInstr) {
                      if (!doInstr.qualifier.empty()) {
                          expectQualified(doInstr.qualifier,
                                          doInstr.identifier,
                                          doInstr.params.size(),
                                          JunoSTL::Operations::INSTRUCTION,
                                          doInstr.loc);
                      } else {
                          expect(doInstr.identifier, doInstr.loc);
                      }
                      for (const auto &param : doInstr.params) {
                         if (param) {
                             visitExpression(*param);
                         }
                     }
                 },
                 [this](const BreakStatement &) {},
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
                     visitBody(repeatLoop.body);
                 },
                 [this](const WhileLoop &whileLoop) {
                     visitExpression(*whileLoop.condition);
                     visitBody(whileLoop.body);
                 },
                 [this](const ForLoop &forLoop) {
                     pushScope(makeRange(forLoop.loc, forLoop.body.endLoc));
                     declare(Symbol{forLoop.iterator,
                                    Symbol::Kind::Variable, 0, forLoop.loc, {},
                                    {}, std::nullopt});
                     visitExpression(*forLoop.start);
                     visitExpression(*forLoop.end);
                     visitExpression(*forLoop.by);
                     for (const auto &statement : forLoop.body.body) {
                         if (statement) {
                             visitStatement(*statement);
                         }
                     }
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
    if (line > end.line || (line == end.line && col > end.colEnd)) {
        return false;
    }
    return true;
}

bool SemanticAnalyzer::declaredAfterCursor(const SourceLocation &loc, int line,
                                           int col) {
    return loc.line > line || (loc.line == line && loc.colStart > col);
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
    int scopeIndex = mCurrentScope;
    while (scopeIndex >= 0) {
        const auto &scope = mScopes[static_cast<std::size_t>(scopeIndex)];
        auto found = scope.symbols.find(name);
        if (found != scope.symbols.end()) {
            return found->second;
        }
        scopeIndex = scope.parent;
    }
    return std::nullopt;
}

bool SemanticAnalyzer::expect(const std::string &name,
                              const SourceLocation &source) {
    if (!mValidateUses) {
        return true;
    }
    if (auto symbol = lookup(name); !symbol.has_value()) {
        mDiagnostics.emplace_back(std::format("'{}' is not defined", name),
                                  source);
        return false;
    }
    return true;
}

bool SemanticAnalyzer::expectQualified(const std::string &qualifier,
                                       const std::string &identifier,
                                       std::size_t argCount,
                                       JunoSTL::Operations op,
                                       const SourceLocation &source) {
    if (!mValidateUses) {
        return true;
    }
    if (auto func = JunoSTL::find(qualifier, identifier, op);
        func.has_value()) {
        if (!func->accepts(argCount)) {
            mDiagnostics.emplace_back(
                std::format("'{}.{}' expects {}, got {}", qualifier, identifier,
                            func->describeArities(), argCount),
                source);
            return false;
        }
        return true;
    }
    mDiagnostics.emplace_back(
        std::format("'{}.{}' is not defined in the standard library", qualifier,
                    identifier),
        source);
    return false;
}

bool SemanticAnalyzer::declare(Symbol symbol) {
    if (symbol.fileName.empty() && symbol.declaredAt.fileId >= 0 &&
        static_cast<std::size_t>(symbol.declaredAt.fileId) <
            mFileNames.size()) {
        symbol.fileName =
            mFileNames[static_cast<std::size_t>(symbol.declaredAt.fileId)];
    }
    auto &scope = mScopes[static_cast<std::size_t>(mCurrentScope)];
    auto &symbols = scope.symbols;
    if (auto existing = symbols.find(symbol.name); existing != symbols.end()) {
        if (mValidateUses) {
            mDiagnostics.emplace_back(
                std::format("'{}' is already declared in this scope",
                            symbol.name),
                symbol.declaredAt);
        }
        return false;
    }
    symbols.emplace(symbol.name, std::move(symbol));
    return true;
}

}
