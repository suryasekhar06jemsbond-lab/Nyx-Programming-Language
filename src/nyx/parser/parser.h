#pragma once
#include "../lexer/token.h"
#include "../ast/ast.h"
#include "../ast/expressions.h"
#include "../ast/statements.h"
#include "../ast/declarations.h"
#include "../ast/patterns.h"
#include "../ast/types.h"
#include "../common/diagnostic_engine.h"
#include <vector>
#include <memory>
#include <initializer_list>

namespace nyx {

class Parser {
public:
    Parser(const std::vector<Token>& tokens, DiagnosticEngine& diagnostics);

    std::unique_ptr<Program> parse();

private:
    const std::vector<Token>& tokens_;
    DiagnosticEngine& diag_;
    size_t current_ = 0;

    // === Token navigation ===
    const Token& peek() const;
    const Token& peekNext() const;
    const Token& previous() const;
    const Token& advance();
    bool check(TokenType type) const;
    bool match(TokenType type);
    bool match(std::initializer_list<TokenType> types);
    Token consume(TokenType type, const std::string& errorMsg);
    bool isAtEnd() const;

    // === Error recovery ===
    void synchronize();
    void error(const std::string& msg);
    void error(const std::string& msg, const SourceLocation& loc);
    ExprPtr createErrorExpr(const std::string& message);
    StmtPtr createErrorStmt(const std::string& message);
    
    // === "Did you mean" suggestions ===
    std::optional<std::string> suggestSimilarKeyword(const std::string& token);
    std::optional<std::string> suggestSimilarIdentifier(const std::string& token);
    void reportExpectedTokenError(TokenType expected, const std::string& context);

    // === Top-level parsing ===
    StmtPtr parseStatement();
    StmtPtr parseDeclarationOrStatement();

    // === Declarations ===
    std::unique_ptr<FunctionDecl> parseFunctionDecl(bool isPublic = false);
    std::unique_ptr<StructDecl> parseStructDecl(bool isPublic = false);
    std::unique_ptr<EnumDecl> parseEnumDecl(bool isPublic = false);
    std::unique_ptr<TraitDecl> parseTraitDecl(bool isPublic = false);
    std::unique_ptr<ImplDecl> parseImplDecl();
    std::unique_ptr<TypeAliasDecl> parseTypeAliasDecl(bool isPublic = false);
    std::unique_ptr<ModuleDecl> parseModuleDecl(bool isPublic = false);
    std::unique_ptr<UseDecl> parseUseDecl();
    std::unique_ptr<ConstDecl> parseConstDecl(bool isPublic = false);

    // === Statements ===
    StmtPtr parseLetStmt();
    StmtPtr parseReturnStmt();
    StmtPtr parseWhileStmt();
    StmtPtr parseForStmt();
    StmtPtr parseParForStmt();
    StmtPtr parseLoopStmt();
    StmtPtr parseBreakStmt();
    StmtPtr parseContinueStmt();
    StmtPtr parseThrowStmt();
    StmtPtr parseExpressionStmt();

    // === Expressions (Pratt parsing) ===
    ExprPtr parseExpression();
    ExprPtr parsePrecedence(int minPrecedence);
    ExprPtr parsePrimary();
    ExprPtr parsePrefix();
    ExprPtr parseInfix(ExprPtr left, int precedence);
    ExprPtr parsePostfix(ExprPtr left);

    // === Specific expression parsers ===
    ExprPtr parseIfExpr();
    ExprPtr parseMatchExpr();
    ExprPtr parseBlockExpr();
    ExprPtr parseLambdaExpr();
    ExprPtr parseTryExpr();
    ExprPtr parseArrayOrMapLiteral();
    ExprPtr parseTupleOrGroupedExpr();
    ExprPtr parseStructLiteral(const std::string& name, SourceLocation loc);

    // === Patterns ===
    PatternPtr parsePattern();
    PatternPtr parsePrimaryPattern();

    // === Types ===
    TypeAnnotationPtr parseTypeAnnotation();
    TypeAnnotationPtr parsePrimaryType();

    // === Helpers ===
    std::vector<GenericParam> parseGenericParams();
    std::vector<Parameter> parseParameters();
    Parameter parseParameter();
    int getInfixPrecedence(TokenType type) const;
    int getPostfixPrecedence(TokenType type) const;
    int getPrefixPrecedence(TokenType type) const;
    bool isAssignmentOp(TokenType type) const;
    bool isCompoundAssignOp(TokenType type) const;
    bool isStructLiteralStart() const;
};

} // namespace nyx
