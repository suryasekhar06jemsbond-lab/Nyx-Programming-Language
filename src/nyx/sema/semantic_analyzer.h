#pragma once
#include "../ast/ast.h"
#include "../ast/expressions.h"
#include "../ast/statements.h"
#include "../ast/declarations.h"
#include "../ast/patterns.h"
#include "../ast/types.h"
#include "../common/diagnostic_engine.h"
#include "../types/type.h"
#include "symbol_table.h"
#include <unordered_map>

namespace nyx {

class SemanticAnalyzer : public ASTVisitor {
public:
    explicit SemanticAnalyzer(DiagnosticEngine& diagnostics);

    void analyze(Program& program);

    // Retrieve the resolved type for an expression node
    TypePtr getType(ASTNode* node) const;

    // ── Visitor implementations for all 53 node types ───────────────────

    // Expressions (27)
    void visit(NumberLiteral& node) override;
    void visit(FloatLiteral& node) override;
    void visit(BoolLiteral& node) override;
    void visit(StringLiteral& node) override;
    void visit(CharLiteral& node) override;
    void visit(NilLiteral& node) override;
    void visit(IdentifierExpr& node) override;
    void visit(BinaryExpr& node) override;
    void visit(UnaryExpr& node) override;
    void visit(CallExpr& node) override;
    void visit(IndexExpr& node) override;
    void visit(MemberAccessExpr& node) override;
    void visit(MethodCallExpr& node) override;
    void visit(AssignExpr& node) override;
    void visit(CompoundAssignExpr& node) override;
    void visit(ArrayLiteral& node) override;
    void visit(MapLiteral& node) override;
    void visit(TupleLiteral& node) override;
    void visit(LambdaExpr& node) override;
    void visit(IfExpr& node) override;
    void visit(MatchExpr& node) override;
    void visit(BlockExpr& node) override;
    void visit(RangeExpr& node) override;
    void visit(SpreadExpr& node) override;
    void visit(TryExpr& node) override;
    void visit(PipeExpr& node) override;
    void visit(StructLiteral& node) override;
    void visit(CastExpr& node) override;

    // Statements (9)
    void visit(ExpressionStmt& node) override;
    void visit(LetStmt& node) override;
    void visit(ReturnStmt& node) override;
    void visit(BreakStmt& node) override;
    void visit(ContinueStmt& node) override;
    void visit(WhileStmt& node) override;
    void visit(ForStmt& node) override;
    void visit(ParForStmt& node) override;
    void visit(LoopStmt& node) override;
    void visit(ThrowStmt& node) override;

    // Declarations (9)
    void visit(FunctionDecl& node) override;
    void visit(StructDecl& node) override;
    void visit(EnumDecl& node) override;
    void visit(TraitDecl& node) override;
    void visit(ImplDecl& node) override;
    void visit(TypeAliasDecl& node) override;
    void visit(ModuleDecl& node) override;
    void visit(UseDecl& node) override;
    void visit(ConstDecl& node) override;

    // Patterns (8)
    void visit(LiteralPattern& node) override;
    void visit(IdentifierPattern& node) override;
    void visit(WildcardPattern& node) override;
    void visit(TuplePattern& node) override;
    void visit(StructPattern& node) override;
    void visit(EnumPattern& node) override;
    void visit(OrPattern& node) override;
    void visit(RangePattern& node) override;

    // Type annotations (6)
    void visit(SimpleType& node) override;
    void visit(ArrayType& node) override;
    void visit(TupleType& node) override;
    void visit(FunctionType& node) override;
    void visit(OptionalType& node) override;
    void visit(GenericType& node) override;

private:
    DiagnosticEngine& diag_;
    SymbolTable symbols_;

    // Map from AST node to its resolved semantic type
    std::unordered_map<ASTNode*, TypePtr> typeMap_;

    // Type currently being matched against in pattern contexts
    TypePtr currentMatchType_;

    // Counter for generating unique type variable IDs
    int nextTypeVarId_ = 0;

    // Borrow checker: track affine moves
    std::unordered_map<std::string, bool> movedVariables_;

    // ── Internal helpers ────────────────────────────────────────────────

    void setType(ASTNode* node, TypePtr type);
    void checkBorrow(const std::string& name, const SourceLocation& loc);
    TypePtr resolveTypeAnnotation(TypeAnnotation* annotation);
    TypePtr inferType(Expr* expr);

    void checkBinaryOp(BinaryExpr& node, TypePtr leftType, TypePtr rightType);
    void checkUnaryOp(UnaryExpr& node, TypePtr operandType);

    // Bind variables from a pattern, given the type being matched
    void bindPattern(Pattern* pattern, TypePtr type, bool isMutable = false);

    // Register built-in types and functions in the global scope
    void registerBuiltins();

    // Error helpers
    void typeError(const std::string& msg, const SourceLocation& loc);
    void nameError(const std::string& msg, const SourceLocation& loc);
    void error(const std::string& msg, const SourceLocation& loc);
    void warning(const std::string& msg, const SourceLocation& loc);
};

} // namespace nyx
