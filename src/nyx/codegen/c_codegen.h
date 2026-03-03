#pragma once
#include "../ast/ast.h"
#include "../ast/expressions.h"
#include "../ast/statements.h"
#include "../ast/declarations.h"
#include "../ast/patterns.h"
#include "../ast/types.h"
#include <string>
#include <sstream>
#include <vector>
#include <unordered_map>
#include <unordered_set>

namespace nyx {

/// Transpiles a Nyx AST into valid C11 code compilable with gcc or clang.
class CCodeGenerator : public ASTVisitor {
public:
    CCodeGenerator();

    /// Generate C11 source code from a parsed Nyx program.
    std::string generate(Program& program);

    // ── Expression visitors (27) ────────────────────────────────────────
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

    // ── Statement visitors (9) ──────────────────────────────────────────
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

    // ── Declaration visitors (9) ────────────────────────────────────────
    void visit(FunctionDecl& node) override;
    void visit(StructDecl& node) override;
    void visit(EnumDecl& node) override;
    void visit(TraitDecl& node) override;
    void visit(ImplDecl& node) override;
    void visit(TypeAliasDecl& node) override;
    void visit(ModuleDecl& node) override;
    void visit(UseDecl& node) override;
    void visit(ConstDecl& node) override;

    // ── Pattern visitors (8) ────────────────────────────────────────────
    void visit(LiteralPattern& node) override;
    void visit(IdentifierPattern& node) override;
    void visit(WildcardPattern& node) override;
    void visit(TuplePattern& node) override;
    void visit(StructPattern& node) override;
    void visit(EnumPattern& node) override;
    void visit(OrPattern& node) override;
    void visit(RangePattern& node) override;

    // ── Type annotation visitors (6) ────────────────────────────────────
    void visit(SimpleType& node) override;
    void visit(ArrayType& node) override;
    void visit(TupleType& node) override;
    void visit(FunctionType& node) override;
    void visit(OptionalType& node) override;
    void visit(GenericType& node) override;

private:
    std::stringstream output_;        ///< Main output (main function body)
    std::stringstream preamble_;      ///< Runtime preamble (types, helpers)
    std::stringstream forwardDecls_;  ///< Forward declarations
    std::stringstream structDefs_;    ///< Struct/enum definitions
    std::stringstream funcDefs_;      ///< Function definitions

    int indentLevel_ = 0;
    int tempVarCounter_ = 0;
    bool inExpression_ = false;       ///< True when generating an expression value

    /// Current impl target type name (set during ImplDecl processing).
    std::string currentImplTarget_;

    /// Current module prefix (set during ModuleDecl processing).
    std::string currentModulePrefix_;

    // Track what's been declared
    std::unordered_set<std::string> declaredStructs_;
    std::unordered_set<std::string> declaredEnums_;
    std::unordered_set<std::string> declaredFunctions_;
    std::unordered_map<std::string, std::string> typeAliases_;

    // ── Helpers ─────────────────────────────────────────────────────────

    /// Write indentation to the current active stream.
    void indent();

    /// Emit raw text to the current active stream.
    void emit(const std::string& code);

    /// Emit text followed by a newline.
    void emitLine(const std::string& code);

    /// Emit indentation then text followed by a newline.
    void emitIndented(const std::string& code);

    /// Generate a unique temporary variable name.
    std::string freshTemp();

    /// Convert a Nyx TypeAnnotation to a C type string.
    std::string mapType(TypeAnnotation* type);

    /// Map a simple Nyx type name to its C equivalent.
    std::string mapSimpleType(const std::string& name);

    /// Convert a TokenType operator to its C string representation.
    std::string operatorToC(TokenType op);

    /// Convert a compound-assignment TokenType to its C string.
    std::string compoundOperatorToC(TokenType op);

    /// Ensure a name is a valid C identifier (prefix C reserved words).
    std::string sanitizeName(const std::string& name);

    /// Escape a string for use in a C string literal.
    std::string escapeString(const std::string& str);

    /// Escape a char for use in a C char literal.
    std::string escapeChar(char c);

    /// Emit the runtime preamble (types, helper functions).
    void generatePreamble();

    /// Extract a simple identifier name from a pattern (for let bindings).
    std::string patternToName(Pattern* pat);

    // ── Expression generation ───────────────────────────────────────────

    /// Visit an expression node and return the generated C code string.
    /// Sets lastExpr_ via the visitor, then returns it.
    std::string generateExpr(Expr& expr);

    /// Generate a match condition for a single arm against a subject variable.
    std::string generateMatchCondition(MatchArm& arm, const std::string& subject);

    /// Infer a C type string from an expression (heuristic, no full type info).
    std::string inferTypeFromExpr(Expr* expr);

    /// The last expression string produced by an expression visitor.
    std::string lastExpr_;

    /// Pointer to the active output stream (switches between sections).
    std::stringstream* activeStream_ = nullptr;

    /// RAII helper: temporarily redirect output to a different stream.
    struct StreamGuard {
        CCodeGenerator& gen;
        std::stringstream* prev;
        StreamGuard(CCodeGenerator& g, std::stringstream& target)
            : gen(g), prev(g.activeStream_) { g.activeStream_ = &target; }
        ~StreamGuard() { gen.activeStream_ = prev; }
    };
};

} // namespace nyx
