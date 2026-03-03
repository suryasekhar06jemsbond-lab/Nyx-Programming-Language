#include "parser.h"
#include <stdexcept>
#include <cassert>
#include <algorithm>
#include <optional>
#include <unordered_set>

namespace nyx {

// ═══════════════════════════════════════════════════════════════════════════════
// Construction
// ═══════════════════════════════════════════════════════════════════════════════

Parser::Parser(const std::vector<Token>& tokens, DiagnosticEngine& diagnostics)
    : tokens_(tokens), diag_(diagnostics) {}

// ═══════════════════════════════════════════════════════════════════════════════
// Token navigation
// ═══════════════════════════════════════════════════════════════════════════════

const Token& Parser::peek() const {
    return tokens_[current_];
}

const Token& Parser::peekNext() const {
    if (current_ + 1 < tokens_.size()) {
        return tokens_[current_ + 1];
    }
    return tokens_.back(); // EOF
}

const Token& Parser::previous() const {
    return tokens_[current_ - 1];
}

const Token& Parser::advance() {
    if (!isAtEnd()) {
        current_++;
    }
    return previous();
}

bool Parser::check(TokenType type) const {
    if (isAtEnd()) return false;
    return peek().type == type;
}

bool Parser::match(TokenType type) {
    if (check(type)) {
        advance();
        return true;
    }
    return false;
}

bool Parser::match(std::initializer_list<TokenType> types) {
    for (auto type : types) {
        if (check(type)) {
            advance();
            return true;
        }
    }
    return false;
}

Token Parser::consume(TokenType type, const std::string& errorMsg) {
    if (check(type)) {
        return advance();
    }
    error(errorMsg, peek().location);
    // Return a synthetic token to allow the parser to continue
    return Token(type, "", peek().location);
}

bool Parser::isAtEnd() const {
    return peek().type == TokenType::Eof;
}

// ═══════════════════════════════════════════════════════════════════════════════
// Error recovery
// ═══════════════════════════════════════════════════════════════════════════════

void Parser::synchronize() {
    // Panic-mode error recovery: discard tokens until we find a synchronization point
    advance();
    
    while (!isAtEnd()) {
        // Synchronization points:
        // 1. After a semicolon (statement boundary)
        if (previous().type == TokenType::Semicolon) {
            return;
        }
        
        // 2. After closing braces (block/statement boundary)
        if (previous().type == TokenType::RightBrace) {
            return;
        }
        
        // 3. After closing parens (expression/statement boundary)  
        if (previous().type == TokenType::RightParen) {
            return;
        }
        
        // 4. Statement-starting keywords
        switch (peek().type) {
            case TokenType::KwLet:
            case TokenType::KwFn:
            case TokenType::KwStruct:
            case TokenType::KwEnum:
            case TokenType::KwTrait:
            case TokenType::KwImpl:
            case TokenType::KwIf:
            case TokenType::KwWhile:
            case TokenType::KwFor:
            case TokenType::KwParFor:
            case TokenType::KwLoop:
            case TokenType::KwReturn:
            case TokenType::KwBreak:
            case TokenType::KwContinue:
            case TokenType::KwMatch:
            case TokenType::KwMod:
            case TokenType::KwUse:
            case TokenType::KwPub:
            case TokenType::KwConst:
            case TokenType::KwType:
            case TokenType::KwThrow:
            // Also sync on 'else' to recover from malformed if-else
            case TokenType::KwElse:
                return;
            default:
                break;
        }
        advance();
    }
}

void Parser::error(const std::string& msg) {
    error(msg, peek().location);
}

void Parser::error(const std::string& msg, const SourceLocation& loc) {
    diag_.report(DiagnosticLevel::Error, msg, loc);
}

ExprPtr Parser::createErrorExpr(const std::string& message) {
    return std::make_unique<ErrorExpr>(message, peek().location);
}

StmtPtr Parser::createErrorStmt(const std::string& message) {
    return std::make_unique<ErrorStmt>(message, peek().location);
}

// Calculate Levenshtein distance for "Did you mean" suggestions
static int levenshteinDistance(const std::string& s1, const std::string& s2) {
    int m = static_cast<int>(s1.size());
    int n = static_cast<int>(s2.size());
    
    std::vector<std::vector<int>> dp(m + 1, std::vector<int>(n + 1));
    
    for (int i = 0; i <= m; i++) dp[i][0] = i;
    for (int j = 0; j <= n; j++) dp[0][j] = j;
    
    for (int i = 1; i <= m; i++) {
        for (int j = 1; j <= n; j++) {
            int cost = (s1[i-1] == s2[j-1]) ? 0 : 1;
            dp[i][j] = std::min({
                dp[i-1][j] + 1,       // deletion
                dp[i][j-1] + 1,       // insertion
                dp[i-1][j-1] + cost   // substitution
            });
        }
    }
    
    return dp[m][n];
}

std::optional<std::string> Parser::suggestSimilarKeyword(const std::string& token) {
    // List of all keywords for suggestion
    static const std::vector<std::pair<std::string, std::vector<std::string>>> keywordGroups = {
        {"let", {"let", "mut", "const"}},
        {"fn", {"fn", "for", "if"}},
        {"struct", {"struct", "trait", "strict"}},
        {"enum", {"enum", "impl", "in"}},
        {"trait", {"trait", "type", "struct"}},
        {"impl", {"impl", "enum", "type"}},
        {"type", {"type", "trait", "struct"}},
        {"return", {"return", "throw", "break"}},
        {"if", {"if", "in", "is"}},
        {"else", {"else", "enum", "impl"}},
        {"while", {"while", "where", "when"}},
        {"for", {"for", "fn", "from"}},
        {"match", {"match", "catch", "patch"}},
        {"throw", {"throw", "through", "true"}},
        {"true", {"true", "try", "throw"}},
        {"false", {"false", "fill", "fall"}},
        {"mut", {"mut", "let", "met"}},
        {"pub", {"pub", "use", "put"}},
        {"mod", {"mod", "use", "mut"}},
        {"use", {"use", "mod", "pub"}},
        {"const", {"const", "continue"}},
        {"continue", {"continue", "const"}},
        {"break", {"break", "return"}},
        {"loop", {"loop", "for", "look"}},
        {"self", {"self", "Self"}},
        {"Self", {"Self", "self"}}
    };
    
    for (const auto& group : keywordGroups) {
        for (const auto& keyword : group.second) {
            int dist = levenshteinDistance(token, keyword);
            // Suggest if distance is small enough (1-2 edits) and token is similar length
            if (dist <= 2 && std::abs(static_cast<int>(token.size()) - static_cast<int>(keyword.size())) <= 2) {
                return keyword;
            }
        }
    }
    
    return std::nullopt;
}

std::optional<std::string> Parser::suggestSimilarIdentifier(const std::string& token) {
    // Common identifiers and common typos
    static const std::vector<std::pair<std::string, std::vector<std::string>>> identifierGroups = {
        {"println", {"print", "printf", "println"}},
        {"print", {"println", "print", "write"}},
        {"len", {"len", "length", "size"}},
        {"length", {"length", "len", "size"}},
        {"size", {"size", "len", "length"}},
        {"push", {"push", "pop", "put"}},
        {"pop", {"pop", "push", "pot"}},
        {"get", {"get", "set", "got"}},
        {"set", {"set", "get", "let"}},
        {"new", {"new", "now", "nil"}},
        {"nil", {"nil", "new", "null"}},
        {"result", {"result", "return"}},
        {"error", {"error", "err"}},
        {"value", {"value", "val"}},
        {"val", {"val", "value", "var"}},
        {"var", {"var", "val", "let"}}
    };
    
    for (const auto& group : identifierGroups) {
        for (const auto& ident : group.second) {
            int dist = levenshteinDistance(token, ident);
            if (dist <= 2 && std::abs(static_cast<int>(token.size()) - static_cast<int>(ident.size())) <= 2) {
                return ident;
            }
        }
    }
    
    return std::nullopt;
}

void Parser::reportExpectedTokenError(TokenType expected, const std::string& context) {
    std::string expectedStr = tokenTypeToString(expected);
    std::string msg = "Expected '" + expectedStr + "' " + context;
    
    // Check if current token might be a typo
    const Token& curr = peek();
    if (curr.isKeyword()) {
        auto suggestion = suggestSimilarKeyword(curr.lexeme);
        if (suggestion) {
            msg += ". Did you mean '" + *suggestion + "'?";
        }
    } else if (curr.is(TokenType::Identifier)) {
        auto suggestion = suggestSimilarIdentifier(curr.lexeme);
        if (suggestion) {
            msg += ". Did you mean '" + *suggestion + "'?";
        }
    }
    
    error(msg, curr.location);
}

// ═══════════════════════════════════════════════════════════════════════════════
// Top-level parsing
// ═══════════════════════════════════════════════════════════════════════════════

std::unique_ptr<Program> Parser::parse() {
    auto program = std::make_unique<Program>();
    if (!tokens_.empty()) {
        program->location = tokens_.front().location;
    }

    while (!isAtEnd()) {
        auto stmt = parseDeclarationOrStatement();
        if (stmt) {
            program->statements.push_back(std::move(stmt));
        } else {
            // Error recovery: skip to next statement boundary
            synchronize();
        }
    }

    return program;
}

StmtPtr Parser::parseStatement() {
    return parseDeclarationOrStatement();
}

StmtPtr Parser::parseDeclarationOrStatement() {
    // Handle `pub` modifier
    if (check(TokenType::KwPub)) {
        auto pubLoc = peek().location;
        advance(); // consume 'pub'

        switch (peek().type) {
            case TokenType::KwFn:
                return parseFunctionDecl(true);
            case TokenType::KwStruct:
                return parseStructDecl(true);
            case TokenType::KwEnum:
                return parseEnumDecl(true);
            case TokenType::KwTrait:
                return parseTraitDecl(true);
            case TokenType::KwType:
                return parseTypeAliasDecl(true);
            case TokenType::KwConst:
                return parseConstDecl(true);
            case TokenType::KwMod:
                return parseModuleDecl(true);
            default:
                error("Expected declaration after 'pub'", pubLoc);
                return nullptr;
        }
    }

    switch (peek().type) {
        case TokenType::KwFn:       return parseFunctionDecl();
        case TokenType::KwStruct:   return parseStructDecl();
        case TokenType::KwEnum:     return parseEnumDecl();
        case TokenType::KwTrait:    return parseTraitDecl();
        case TokenType::KwImpl:     return parseImplDecl();
        case TokenType::KwType:     return parseTypeAliasDecl();
        case TokenType::KwMod:      return parseModuleDecl();
        case TokenType::KwUse:      return parseUseDecl();
        case TokenType::KwConst:    return parseConstDecl();
        case TokenType::KwLet:      return parseLetStmt();
        case TokenType::KwReturn:   return parseReturnStmt();
        case TokenType::KwWhile:    return parseWhileStmt();
        case TokenType::KwFor:      return parseForStmt();
        case TokenType::KwParFor:   return parseParForStmt();
        case TokenType::KwLoop:     return parseLoopStmt();
        case TokenType::KwBreak:    return parseBreakStmt();
        case TokenType::KwContinue: return parseContinueStmt();
        case TokenType::KwThrow:    return parseThrowStmt();
        default:                    return parseExpressionStmt();
    }
}

// ═══════════════════════════════════════════════════════════════════════════════
// Declarations
// ═══════════════════════════════════════════════════════════════════════════════

// fn name<T>(params) -> ReturnType { body }
std::unique_ptr<FunctionDecl> Parser::parseFunctionDecl(bool isPublic) {
    auto loc = peek().location;
    consume(TokenType::KwFn, "Expected 'fn'");

    bool isAsync = false; // future: handle async fn

    Token nameToken = consume(TokenType::Identifier, "Expected function name");
    std::string name = nameToken.lexeme;

    // Optional generic parameters
    std::vector<GenericParam> generics;
    if (check(TokenType::Less)) {
        generics = parseGenericParams();
    }

    // Parameter list
    std::vector<Parameter> params = parseParameters();

    // Optional return type
    TypeAnnotationPtr returnType = nullptr;
    if (match(TokenType::Arrow)) {
        returnType = parseTypeAnnotation();
    }

    // Body (block expression)
    ExprPtr body = parseBlockExpr();

    return std::make_unique<FunctionDecl>(
        std::move(name), std::move(generics), std::move(params),
        std::move(returnType), std::move(body), isPublic, isAsync, loc);
}

// struct Name<T> { fields }
std::unique_ptr<StructDecl> Parser::parseStructDecl(bool isPublic) {
    auto loc = peek().location;
    consume(TokenType::KwStruct, "Expected 'struct'");

    Token nameToken = consume(TokenType::Identifier, "Expected struct name");
    std::string name = nameToken.lexeme;

    // Optional generic parameters
    std::vector<GenericParam> generics;
    if (check(TokenType::Less)) {
        generics = parseGenericParams();
    }

    consume(TokenType::LeftBrace, "Expected '{' after struct name");

    std::vector<StructField> fields;
    while (!check(TokenType::RightBrace) && !isAtEnd()) {
        bool fieldPublic = false;
        if (match(TokenType::KwPub)) {
            fieldPublic = true;
        }

        Token fieldName = consume(TokenType::Identifier, "Expected field name");
        consume(TokenType::Colon, "Expected ':' after field name");
        TypeAnnotationPtr fieldType = parseTypeAnnotation();

        fields.emplace_back(fieldName.lexeme, std::move(fieldType), fieldPublic);

        if (!match(TokenType::Comma)) {
            break; // trailing comma is optional
        }
    }

    consume(TokenType::RightBrace, "Expected '}' after struct fields");

    return std::make_unique<StructDecl>(
        std::move(name), std::move(generics), std::move(fields), isPublic, loc);
}

// enum Name<T> { variants }
std::unique_ptr<EnumDecl> Parser::parseEnumDecl(bool isPublic) {
    auto loc = peek().location;
    consume(TokenType::KwEnum, "Expected 'enum'");

    Token nameToken = consume(TokenType::Identifier, "Expected enum name");
    std::string name = nameToken.lexeme;

    // Optional generic parameters
    std::vector<GenericParam> generics;
    if (check(TokenType::Less)) {
        generics = parseGenericParams();
    }

    consume(TokenType::LeftBrace, "Expected '{' after enum name");

    std::vector<EnumVariant> variants;
    while (!check(TokenType::RightBrace) && !isAtEnd()) {
        Token variantName = consume(TokenType::Identifier, "Expected variant name");

        std::vector<TypeAnnotationPtr> tupleFields;
        std::vector<StructField> structFields;

        if (match(TokenType::LeftParen)) {
            // Tuple variant: Variant(Type1, Type2)
            if (!check(TokenType::RightParen)) {
                do {
                    tupleFields.push_back(parseTypeAnnotation());
                } while (match(TokenType::Comma));
            }
            consume(TokenType::RightParen, "Expected ')' after tuple variant fields");
        } else if (match(TokenType::LeftBrace)) {
            // Struct variant: Variant { field: Type }
            while (!check(TokenType::RightBrace) && !isAtEnd()) {
                bool fieldPublic = false;
                if (match(TokenType::KwPub)) {
                    fieldPublic = true;
                }
                Token fieldName = consume(TokenType::Identifier, "Expected field name");
                consume(TokenType::Colon, "Expected ':' after field name");
                TypeAnnotationPtr fieldType = parseTypeAnnotation();
                structFields.emplace_back(fieldName.lexeme, std::move(fieldType), fieldPublic);
                if (!match(TokenType::Comma)) break;
            }
            consume(TokenType::RightBrace, "Expected '}' after struct variant fields");
        }

        variants.emplace_back(variantName.lexeme, std::move(tupleFields), std::move(structFields));

        if (!match(TokenType::Comma)) {
            break;
        }
    }

    consume(TokenType::RightBrace, "Expected '}' after enum variants");

    return std::make_unique<EnumDecl>(
        std::move(name), std::move(generics), std::move(variants), isPublic, loc);
}

// trait Name<T>: SuperTrait { methods }
std::unique_ptr<TraitDecl> Parser::parseTraitDecl(bool isPublic) {
    auto loc = peek().location;
    consume(TokenType::KwTrait, "Expected 'trait'");

    Token nameToken = consume(TokenType::Identifier, "Expected trait name");
    std::string name = nameToken.lexeme;

    // Optional generic parameters
    std::vector<GenericParam> generics;
    if (check(TokenType::Less)) {
        generics = parseGenericParams();
    }

    // Optional super traits: `: Trait1 + Trait2`
    std::vector<TypeAnnotationPtr> superTraits;
    if (match(TokenType::Colon)) {
        superTraits.push_back(parseTypeAnnotation());
        while (match(TokenType::Plus)) {
            superTraits.push_back(parseTypeAnnotation());
        }
    }

    consume(TokenType::LeftBrace, "Expected '{' after trait declaration");

    std::vector<std::unique_ptr<FunctionDecl>> methods;
    while (!check(TokenType::RightBrace) && !isAtEnd()) {
        bool methodPublic = false;
        if (match(TokenType::KwPub)) {
            methodPublic = true;
        }
        methods.push_back(parseFunctionDecl(methodPublic));
    }

    consume(TokenType::RightBrace, "Expected '}' after trait body");

    return std::make_unique<TraitDecl>(
        std::move(name), std::move(generics), std::move(superTraits),
        std::move(methods), isPublic, loc);
}

// impl GenericParams? Type (for Trait)? { methods }
std::unique_ptr<ImplDecl> Parser::parseImplDecl() {
    auto loc = peek().location;
    consume(TokenType::KwImpl, "Expected 'impl'");

    // Optional generic parameters
    std::vector<GenericParam> generics;
    if (check(TokenType::Less)) {
        generics = parseGenericParams();
    }

    // Parse the first type (could be target or trait)
    TypeAnnotationPtr firstType = parseTypeAnnotation();
    TypeAnnotationPtr traitType = nullptr;
    TypeAnnotationPtr targetType = nullptr;

    if (match(TokenType::KwFor)) {
        // `impl Trait for Type`
        traitType = std::move(firstType);
        targetType = parseTypeAnnotation();
    } else {
        // `impl Type`
        targetType = std::move(firstType);
    }

    consume(TokenType::LeftBrace, "Expected '{' after impl declaration");

    std::vector<std::unique_ptr<FunctionDecl>> methods;
    while (!check(TokenType::RightBrace) && !isAtEnd()) {
        bool methodPublic = false;
        if (match(TokenType::KwPub)) {
            methodPublic = true;
        }
        methods.push_back(parseFunctionDecl(methodPublic));
    }

    consume(TokenType::RightBrace, "Expected '}' after impl body");

    return std::make_unique<ImplDecl>(
        std::move(targetType), std::move(traitType), std::move(generics),
        std::move(methods), loc);
}

// type Alias<T> = TargetType ;
std::unique_ptr<TypeAliasDecl> Parser::parseTypeAliasDecl(bool isPublic) {
    auto loc = peek().location;
    consume(TokenType::KwType, "Expected 'type'");

    Token nameToken = consume(TokenType::Identifier, "Expected type alias name");
    std::string name = nameToken.lexeme;

    // Optional generic parameters
    std::vector<GenericParam> generics;
    if (check(TokenType::Less)) {
        generics = parseGenericParams();
    }

    consume(TokenType::Equal, "Expected '=' in type alias");
    TypeAnnotationPtr type = parseTypeAnnotation();
    consume(TokenType::Semicolon, "Expected ';' after type alias");

    return std::make_unique<TypeAliasDecl>(
        std::move(name), std::move(generics), std::move(type), isPublic, loc);
}

// mod name { body }
std::unique_ptr<ModuleDecl> Parser::parseModuleDecl(bool isPublic) {
    auto loc = peek().location;
    consume(TokenType::KwMod, "Expected 'mod'");

    Token nameToken = consume(TokenType::Identifier, "Expected module name");
    std::string name = nameToken.lexeme;

    consume(TokenType::LeftBrace, "Expected '{' after module name");

    std::vector<StmtPtr> body;
    while (!check(TokenType::RightBrace) && !isAtEnd()) {
        auto stmt = parseDeclarationOrStatement();
        if (stmt) {
            body.push_back(std::move(stmt));
        } else {
            synchronize();
        }
    }

    consume(TokenType::RightBrace, "Expected '}' after module body");

    return std::make_unique<ModuleDecl>(
        std::move(name), std::move(body), isPublic, loc);
}

// use path::to::module (:: * | :: { idents } | as alias)? ;
std::unique_ptr<UseDecl> Parser::parseUseDecl() {
    auto loc = peek().location;
    consume(TokenType::KwUse, "Expected 'use'");

    std::vector<std::string> path;
    std::string alias;
    bool isGlob = false;

    // Parse the first path segment
    Token first = consume(TokenType::Identifier, "Expected module path");
    path.push_back(first.lexeme);

    // Parse remaining path segments
    while (match(TokenType::ColonColon)) {
        if (match(TokenType::Star)) {
            // use path::*
            isGlob = true;
            break;
        } else if (check(TokenType::LeftBrace)) {
            // use path::{a, b, c} — for now, treat as glob-like
            // We'll just consume the braced list and store the path
            advance(); // consume '{'
            while (!check(TokenType::RightBrace) && !isAtEnd()) {
                Token ident = consume(TokenType::Identifier, "Expected identifier in use list");
                path.push_back(ident.lexeme);
                if (!match(TokenType::Comma)) break;
            }
            consume(TokenType::RightBrace, "Expected '}' in use declaration");
            break;
        } else {
            Token segment = consume(TokenType::Identifier, "Expected path segment");
            path.push_back(segment.lexeme);
        }
    }

    // Optional alias: `as name`
    if (match(TokenType::KwAs)) {
        Token aliasToken = consume(TokenType::Identifier, "Expected alias name");
        alias = aliasToken.lexeme;
    }

    consume(TokenType::Semicolon, "Expected ';' after use declaration");

    return std::make_unique<UseDecl>(
        std::move(path), std::move(alias), isGlob, loc);
}

// const NAME: Type = value ;
std::unique_ptr<ConstDecl> Parser::parseConstDecl(bool isPublic) {
    auto loc = peek().location;
    consume(TokenType::KwConst, "Expected 'const'");

    Token nameToken = consume(TokenType::Identifier, "Expected constant name");
    std::string name = nameToken.lexeme;

    consume(TokenType::Colon, "Expected ':' after constant name");
    TypeAnnotationPtr type = parseTypeAnnotation();

    consume(TokenType::Equal, "Expected '=' in constant declaration");
    ExprPtr value = parseExpression();

    consume(TokenType::Semicolon, "Expected ';' after constant declaration");

    return std::make_unique<ConstDecl>(
        std::move(name), std::move(type), std::move(value), isPublic, loc);
}

// ═══════════════════════════════════════════════════════════════════════════════
// Statements
// ═══════════════════════════════════════════════════════════════════════════════

// let mut? pattern (: type)? = expression ;
StmtPtr Parser::parseLetStmt() {
    auto loc = peek().location;
    consume(TokenType::KwLet, "Expected 'let'");

    bool isMutable = false;
    if (match(TokenType::KwMut)) {
        isMutable = true;
    }

    PatternPtr pattern = parsePattern();

    TypeAnnotationPtr type = nullptr;
    if (match(TokenType::Colon)) {
        type = parseTypeAnnotation();
    }

    consume(TokenType::Equal, "Expected '=' in let statement");
    ExprPtr initializer = parseExpression();

    consume(TokenType::Semicolon, "Expected ';' after let statement");

    return std::make_unique<LetStmt>(
        std::move(pattern), std::move(type), std::move(initializer),
        isMutable, loc);
}

// return expression? ;
StmtPtr Parser::parseReturnStmt() {
    auto loc = peek().location;
    consume(TokenType::KwReturn, "Expected 'return'");

    ExprPtr value = nullptr;
    if (!check(TokenType::Semicolon) && !isAtEnd()) {
        value = parseExpression();
    }

    consume(TokenType::Semicolon, "Expected ';' after return statement");

    return std::make_unique<ReturnStmt>(std::move(value), loc);
}

// while expression blockExpr
StmtPtr Parser::parseWhileStmt() {
    auto loc = peek().location;
    consume(TokenType::KwWhile, "Expected 'while'");

    ExprPtr condition = parseExpression();
    ExprPtr body = parseBlockExpr();

    // Wrap the block expression in an ExpressionStmt for the body
    auto bodyStmt = std::make_unique<ExpressionStmt>(std::move(body), loc);

    return std::make_unique<WhileStmt>(
        std::move(condition), std::move(bodyStmt), loc);
}

// for pattern in expression blockExpr
StmtPtr Parser::parseForStmt() {
    auto loc = peek().location;
    consume(TokenType::KwFor, "Expected 'for'");

    PatternPtr pattern = parsePattern();
    consume(TokenType::KwIn, "Expected 'in' after for pattern");
    ExprPtr iterable = parseExpression();
    ExprPtr body = parseBlockExpr();

    auto bodyStmt = std::make_unique<ExpressionStmt>(std::move(body), loc);

    return std::make_unique<ForStmt>(
        std::move(pattern), std::move(iterable), std::move(bodyStmt), loc);
}

// par_for pattern in expression blockExpr
StmtPtr Parser::parseParForStmt() {
    auto loc = peek().location;
    consume(TokenType::KwParFor, "Expected 'par_for'");

    PatternPtr pattern = parsePattern();
    consume(TokenType::KwIn, "Expected 'in' after par_for pattern");
    ExprPtr iterable = parseExpression();
    ExprPtr body = parseBlockExpr();

    auto bodyStmt = std::make_unique<ExpressionStmt>(std::move(body), loc);

    return std::make_unique<ParForStmt>(
        std::move(pattern), std::move(iterable), std::move(bodyStmt), loc);
}

// (LABEL ":")? loop blockExpr
StmtPtr Parser::parseLoopStmt() {
    auto loc = peek().location;
    std::string label;

    // Check for label: if we see an identifier followed by ':' followed by 'loop'
    // This is handled at the caller level — for now just parse `loop { ... }`
    consume(TokenType::KwLoop, "Expected 'loop'");

    ExprPtr body = parseBlockExpr();
    auto bodyStmt = std::make_unique<ExpressionStmt>(std::move(body), loc);

    return std::make_unique<LoopStmt>(std::move(bodyStmt), std::move(label), loc);
}

// break label? value? ;
StmtPtr Parser::parseBreakStmt() {
    auto loc = peek().location;
    consume(TokenType::KwBreak, "Expected 'break'");

    std::string label;
    ExprPtr value = nullptr;

    // Check for optional value (not a semicolon or end)
    if (!check(TokenType::Semicolon) && !isAtEnd()) {
        value = parseExpression();
    }

    consume(TokenType::Semicolon, "Expected ';' after break statement");

    return std::make_unique<BreakStmt>(std::move(label), std::move(value), loc);
}

// continue label? ;
StmtPtr Parser::parseContinueStmt() {
    auto loc = peek().location;
    consume(TokenType::KwContinue, "Expected 'continue'");

    std::string label;

    consume(TokenType::Semicolon, "Expected ';' after continue statement");

    return std::make_unique<ContinueStmt>(std::move(label), loc);
}

// throw expression ;
StmtPtr Parser::parseThrowStmt() {
    auto loc = peek().location;
    consume(TokenType::KwThrow, "Expected 'throw'");

    ExprPtr value = parseExpression();
    consume(TokenType::Semicolon, "Expected ';' after throw statement");

    return std::make_unique<ThrowStmt>(std::move(value), loc);
}

// expression ;
StmtPtr Parser::parseExpressionStmt() {
    auto loc = peek().location;
    ExprPtr expr = parseExpression();

    if (!expr) {
        error("Expected expression");
        // Try to recover by creating an error statement
        return createErrorStmt("Expected expression");
    }

    // Semicolons are required for expression statements, but block-like
    // expressions (if, match, block, loop constructs) don't need them
    // when used as statements.
    if (!match(TokenType::Semicolon)) {
        // If no semicolon but we're at a statement boundary, that's okay
        // Otherwise report missing semicolon
        if (!peek().isOneOf(TokenType::RightBrace, TokenType::KwElse, TokenType::Eof)) {
            // Try to recover by inserting semicolon
            error("Expected ';' after expression. Inserting semicolon automatically.");
        }
    }

    return std::make_unique<ExpressionStmt>(std::move(expr), loc);
}

// ═══════════════════════════════════════════════════════════════════════════════
// Expression Parsing — Pratt Parser
// ═══════════════════════════════════════════════════════════════════════════════

ExprPtr Parser::parseExpression() {
    return parsePrecedence(1);
}

ExprPtr Parser::parsePrecedence(int minPrecedence) {
    ExprPtr left = parsePrefix();
    if (!left) return nullptr;

    while (!isAtEnd()) {
        // Check for postfix operators first (highest precedence)
        int postfixPrec = getPostfixPrecedence(peek().type);
        if (postfixPrec > 0 && postfixPrec >= minPrecedence) {
            left = parsePostfix(std::move(left));
            if (!left) return nullptr;
            continue;
        }

        int infixPrec = getInfixPrecedence(peek().type);
        if (infixPrec < minPrecedence) break;

        left = parseInfix(std::move(left), infixPrec);
        if (!left) return nullptr;
    }

    return left;
}

ExprPtr Parser::parsePrefix() {
    if (match({TokenType::Minus, TokenType::KwNot, TokenType::Bang, TokenType::Tilde})) {
        Token op = previous();
        ExprPtr operand = parsePrecedence(15); // unary precedence
        if (!operand) return nullptr;
        return std::make_unique<UnaryExpr>(op.type, std::move(operand), true, op.location);
    }
    return parsePrimary();
}

ExprPtr Parser::parseInfix(ExprPtr left, int precedence) {
    Token op = advance();

    // Assignment operators (right-associative)
    if (isAssignmentOp(op.type)) {
        ExprPtr right = parsePrecedence(precedence); // right-assoc: same precedence
        if (!right) return nullptr;

        if (op.type == TokenType::Equal) {
            return std::make_unique<AssignExpr>(
                std::move(left), std::move(right), op.location);
        } else {
            return std::make_unique<CompoundAssignExpr>(
                std::move(left), op.type, std::move(right), op.location);
        }
    }

    // Pipe operator
    if (op.type == TokenType::PipeGreater) {
        ExprPtr right = parsePrecedence(precedence + 1);
        if (!right) return nullptr;
        return std::make_unique<PipeExpr>(
            std::move(left), std::move(right), op.location);
    }

    // Range operators
    if (op.type == TokenType::DotDot || op.type == TokenType::DotDotEqual) {
        bool inclusive = (op.type == TokenType::DotDotEqual);
        ExprPtr right = parsePrecedence(precedence + 1);
        if (!right) return nullptr;
        return std::make_unique<RangeExpr>(
            std::move(left), std::move(right), inclusive, op.location);
    }

    // Regular binary operator (left-associative)
    ExprPtr right = parsePrecedence(precedence + 1);
    if (!right) return nullptr;
    return std::make_unique<BinaryExpr>(
        std::move(left), op.type, std::move(right), op.location);
}

ExprPtr Parser::parsePostfix(ExprPtr left) {
    auto loc = peek().location;

    // Function call: expr(args)
    if (match(TokenType::LeftParen)) {
        std::vector<ExprPtr> args;
        std::vector<std::string> argNames;

        if (!check(TokenType::RightParen)) {
            do {
                // Check for named argument: `name: value`
                // But not `name::path` (which is a path expression)
                if (check(TokenType::Identifier) &&
                    peekNext().type == TokenType::Colon) {
                    // Named argument
                    Token name = advance();
                    advance(); // consume ':'
                    argNames.push_back(name.lexeme);
                    args.push_back(parseExpression());
                } else {
                    argNames.emplace_back(""); // unnamed
                    args.push_back(parseExpression());
                }
            } while (match(TokenType::Comma));
        }

        consume(TokenType::RightParen, "Expected ')' after arguments");

        return std::make_unique<CallExpr>(
            std::move(left), std::move(args), std::move(argNames), loc);
    }

    // Index: expr[index]
    if (match(TokenType::LeftBracket)) {
        ExprPtr index = parseExpression();
        consume(TokenType::RightBracket, "Expected ']' after index");
        return std::make_unique<IndexExpr>(
            std::move(left), std::move(index), loc);
    }

    // Member access / method call: expr.member or expr.method(args)
    if (match(TokenType::Dot) || match(TokenType::QuestionDot)) {
        Token memberToken = consume(TokenType::Identifier, "Expected member name after '.'");
        std::string member = memberToken.lexeme;

        // Check if it's a method call: member followed by '('
        if (match(TokenType::LeftParen)) {
            std::vector<ExprPtr> args;
            if (!check(TokenType::RightParen)) {
                do {
                    args.push_back(parseExpression());
                } while (match(TokenType::Comma));
            }
            consume(TokenType::RightParen, "Expected ')' after method arguments");
            return std::make_unique<MethodCallExpr>(
                std::move(left), std::move(member), std::move(args), loc);
        }

        return std::make_unique<MemberAccessExpr>(
            std::move(left), std::move(member), loc);
    }

    // Type cast: expr as Type
    if (match(TokenType::KwAs)) {
        TypeAnnotationPtr targetType = parseTypeAnnotation();
        return std::make_unique<CastExpr>(
            std::move(left), std::move(targetType), loc);
    }

    // Should not reach here if getPostfixPrecedence returned > 0
    return left;
}

// ═══════════════════════════════════════════════════════════════════════════════
// Primary expressions
// ═══════════════════════════════════════════════════════════════════════════════

ExprPtr Parser::parsePrimary() {
    auto loc = peek().location;

    // Integer literal
    if (check(TokenType::IntLiteral)) {
        Token tok = advance();
        int64_t val = 0;
        if (auto* pval = std::get_if<int64_t>(&tok.value)) {
            val = *pval;
        }
        return std::make_unique<NumberLiteral>(val, tok.location);
    }

    // Float literal
    if (check(TokenType::FloatLiteral)) {
        Token tok = advance();
        double val = 0.0;
        if (auto* pval = std::get_if<double>(&tok.value)) {
            val = *pval;
        }
        return std::make_unique<FloatLiteral>(val, tok.location);
    }

    // Boolean literals
    if (match(TokenType::KwTrue)) {
        return std::make_unique<BoolLiteral>(true, previous().location);
    }
    if (match(TokenType::KwFalse)) {
        return std::make_unique<BoolLiteral>(false, previous().location);
    }

    // String literal
    if (check(TokenType::StringLiteral)) {
        Token tok = advance();
        std::string val;
        if (auto* pval = std::get_if<std::string>(&tok.value)) {
            val = *pval;
        }
        return std::make_unique<StringLiteral>(std::move(val), false, tok.location);
    }

    // Char literal
    if (check(TokenType::CharLiteral)) {
        Token tok = advance();
        char val = '\0';
        if (auto* pval = std::get_if<std::string>(&tok.value)) {
            if (!pval->empty()) val = (*pval)[0];
        }
        return std::make_unique<CharLiteral>(val, tok.location);
    }

    // Nil literal
    if (match(TokenType::KwNil)) {
        return std::make_unique<NilLiteral>(previous().location);
    }

    // self keyword (treated as identifier)
    if (match(TokenType::KwSelf)) {
        return std::make_unique<IdentifierExpr>("self", previous().location);
    }

    // Self type keyword (treated as identifier)
    if (match(TokenType::KwSelfType)) {
        return std::make_unique<IdentifierExpr>("Self", previous().location);
    }

    // Identifier — possibly struct literal
    if (check(TokenType::Identifier)) {
        Token tok = advance();
        std::string name = tok.lexeme;

        // Check for struct literal: `Name { field: value, ... }`
        if (isStructLiteralStart()) {
            return parseStructLiteral(name, tok.location);
        }

        return std::make_unique<IdentifierExpr>(std::move(name), tok.location);
    }

    // Grouped expression or tuple: (expr) or (expr, expr, ...)
    if (check(TokenType::LeftParen)) {
        return parseTupleOrGroupedExpr();
    }

    // Array literal: [expr, expr, ...]
    if (check(TokenType::LeftBracket)) {
        return parseArrayOrMapLiteral();
    }

    // Block expression: { ... }
    if (check(TokenType::LeftBrace)) {
        return parseBlockExpr();
    }

    // If expression
    if (check(TokenType::KwIf)) {
        return parseIfExpr();
    }

    // Match expression
    if (check(TokenType::KwMatch)) {
        return parseMatchExpr();
    }

    // Lambda expression: |params| body
    if (check(TokenType::Pipe)) {
        return parseLambdaExpr();
    }

    // Try expression
    if (check(TokenType::KwTry)) {
        return parseTryExpr();
    }

    // Spread expression: ...expr
    if (match(TokenType::Spread)) {
        auto spreadLoc = previous().location;
        ExprPtr expr = parsePrecedence(15); // high precedence
        if (!expr) return nullptr;
        return std::make_unique<SpreadExpr>(std::move(expr), spreadLoc);
    }

    error("Expected expression, got '" + peek().lexeme + "'", peek().location);
    // Create an error expression and try to recover
    auto errExpr = createErrorExpr("Expected expression, got '" + peek().lexeme + "'");
    // Try to skip the problematic token
    advance();
    // Try to parse the rest
    ExprPtr recovery = parseExpression();
    if (recovery) {
        return recovery;
    }
    return errExpr;
}

// ═══════════════════════════════════════════════════════════════════════════════
// Specific expression parsers
// ═══════════════════════════════════════════════════════════════════════════════

// if expression blockExpr (else (ifExpr | blockExpr))?
ExprPtr Parser::parseIfExpr() {
    auto loc = peek().location;
    consume(TokenType::KwIf, "Expected 'if'");

    ExprPtr condition = parseExpression();
    ExprPtr thenBranch = parseBlockExpr();

    ExprPtr elseBranch = nullptr;
    if (match(TokenType::KwElse)) {
        if (check(TokenType::KwIf)) {
            elseBranch = parseIfExpr();
        } else {
            elseBranch = parseBlockExpr();
        }
    }

    return std::make_unique<IfExpr>(
        std::move(condition), std::move(thenBranch),
        std::move(elseBranch), loc);
}

// match expression { matchArm* }
ExprPtr Parser::parseMatchExpr() {
    auto loc = peek().location;
    consume(TokenType::KwMatch, "Expected 'match'");

    ExprPtr subject = parseExpression();
    consume(TokenType::LeftBrace, "Expected '{' after match subject");

    std::vector<MatchArm> arms;
    while (!check(TokenType::RightBrace) && !isAtEnd()) {
        PatternPtr pattern = parsePattern();

        // Optional guard: `if condition`
        ExprPtr guard = nullptr;
        if (match(TokenType::KwIf)) {
            guard = parseExpression();
        }

        consume(TokenType::FatArrow, "Expected '=>' in match arm");

        ExprPtr body = parseExpression();

        arms.emplace_back(std::move(pattern), std::move(guard), std::move(body));

        // Optional comma between arms
        match(TokenType::Comma);
    }

    consume(TokenType::RightBrace, "Expected '}' after match arms");

    return std::make_unique<MatchExpr>(
        std::move(subject), std::move(arms), loc);
}

// { statement* expression? }
ExprPtr Parser::parseBlockExpr() {
    auto loc = peek().location;
    consume(TokenType::LeftBrace, "Expected '{'");

    std::vector<StmtPtr> statements;
    ExprPtr finalExpr = nullptr;

    while (!check(TokenType::RightBrace) && !isAtEnd()) {
        // Try to determine if this is the final expression (no semicolon)
        // or a statement.

        // If the next token starts a declaration or statement keyword,
        // parse it as a statement.
        bool isStmtKeyword = false;
        switch (peek().type) {
            case TokenType::KwLet:
            case TokenType::KwReturn:
            case TokenType::KwWhile:
            case TokenType::KwFor:
            case TokenType::KwLoop:
            case TokenType::KwBreak:
            case TokenType::KwContinue:
            case TokenType::KwThrow:
            case TokenType::KwFn:
            case TokenType::KwStruct:
            case TokenType::KwEnum:
            case TokenType::KwTrait:
            case TokenType::KwImpl:
            case TokenType::KwType:
            case TokenType::KwMod:
            case TokenType::KwUse:
            case TokenType::KwConst:
            case TokenType::KwPub:
                isStmtKeyword = true;
                break;
            default:
                break;
        }

        if (isStmtKeyword) {
            auto stmt = parseDeclarationOrStatement();
            if (stmt) {
                statements.push_back(std::move(stmt));
            } else {
                synchronize();
            }
        } else {
            // Parse an expression
            ExprPtr expr = parseExpression();
            if (!expr) {
                synchronize();
                continue;
            }

            // If followed by ';', it's an expression statement
            if (match(TokenType::Semicolon)) {
                auto exprStmt = std::make_unique<ExpressionStmt>(
                    std::move(expr), loc);
                statements.push_back(std::move(exprStmt));
            } else if (check(TokenType::RightBrace)) {
                // This is the final expression (implicit return)
                finalExpr = std::move(expr);
            } else {
                // No semicolon and not at end of block — could be a
                // block-like expression used as statement (if, match, etc.)
                // Treat as expression statement without requiring semicolon
                auto exprStmt = std::make_unique<ExpressionStmt>(
                    std::move(expr), loc);
                statements.push_back(std::move(exprStmt));
            }
        }
    }

    consume(TokenType::RightBrace, "Expected '}'");

    return std::make_unique<BlockExpr>(
        std::move(statements), std::move(finalExpr), loc);
}

// |params| (-> type)? expression
ExprPtr Parser::parseLambdaExpr() {
    auto loc = peek().location;
    consume(TokenType::Pipe, "Expected '|' to start lambda");

    std::vector<LambdaParam> params;
    if (!check(TokenType::Pipe)) {
        do {
            Token paramName = consume(TokenType::Identifier, "Expected parameter name");
            TypeAnnotationPtr paramType = nullptr;
            if (match(TokenType::Colon)) {
                paramType = parseTypeAnnotation();
            }
            params.emplace_back(paramName.lexeme, std::move(paramType));
        } while (match(TokenType::Comma));
    }

    consume(TokenType::Pipe, "Expected '|' after lambda parameters");

    // Optional return type
    TypeAnnotationPtr returnType = nullptr;
    if (match(TokenType::Arrow)) {
        returnType = parseTypeAnnotation();
    }

    ExprPtr body = parseExpression();

    return std::make_unique<LambdaExpr>(
        std::move(params), std::move(returnType), std::move(body), loc);
}

// try blockExpr (catch pattern blockExpr)*
ExprPtr Parser::parseTryExpr() {
    auto loc = peek().location;
    consume(TokenType::KwTry, "Expected 'try'");

    ExprPtr tryBody = parseBlockExpr();

    std::vector<CatchClause> catches;
    while (match(TokenType::KwCatch)) {
        PatternPtr pattern = parsePattern();
        ExprPtr catchBody = parseBlockExpr();
        catches.emplace_back(std::move(pattern), std::move(catchBody));
    }

    return std::make_unique<TryExpr>(
        std::move(tryBody), std::move(catches), loc);
}

// [expr, expr, ...]
ExprPtr Parser::parseArrayOrMapLiteral() {
    auto loc = peek().location;
    consume(TokenType::LeftBracket, "Expected '['");

    std::vector<ExprPtr> elements;

    if (!check(TokenType::RightBracket)) {
        do {
            if (check(TokenType::RightBracket)) break; // trailing comma
            elements.push_back(parseExpression());
        } while (match(TokenType::Comma));
    }

    consume(TokenType::RightBracket, "Expected ']' after array elements");

    return std::make_unique<ArrayLiteral>(std::move(elements), loc);
}

// (expr) or (expr, expr, ...) or ()
ExprPtr Parser::parseTupleOrGroupedExpr() {
    auto loc = peek().location;
    consume(TokenType::LeftParen, "Expected '('");

    // Empty tuple: ()
    if (match(TokenType::RightParen)) {
        std::vector<ExprPtr> empty;
        return std::make_unique<TupleLiteral>(std::move(empty), loc);
    }

    ExprPtr first = parseExpression();

    // If followed by comma, it's a tuple
    if (match(TokenType::Comma)) {
        std::vector<ExprPtr> elements;
        elements.push_back(std::move(first));

        if (!check(TokenType::RightParen)) {
            do {
                if (check(TokenType::RightParen)) break; // trailing comma
                elements.push_back(parseExpression());
            } while (match(TokenType::Comma));
        }

        consume(TokenType::RightParen, "Expected ')' after tuple elements");
        return std::make_unique<TupleLiteral>(std::move(elements), loc);
    }

    // Otherwise it's a grouped expression
    consume(TokenType::RightParen, "Expected ')'");
    return first;
}

// Name { field: value, ... }
ExprPtr Parser::parseStructLiteral(const std::string& name, SourceLocation loc) {
    consume(TokenType::LeftBrace, "Expected '{' for struct literal");

    std::vector<std::pair<std::string, ExprPtr>> fields;

    while (!check(TokenType::RightBrace) && !isAtEnd()) {
        Token fieldName = consume(TokenType::Identifier, "Expected field name");
        consume(TokenType::Colon, "Expected ':' after field name in struct literal");
        ExprPtr value = parseExpression();

        fields.emplace_back(fieldName.lexeme, std::move(value));

        if (!match(TokenType::Comma)) break;
    }

    consume(TokenType::RightBrace, "Expected '}' after struct literal");

    return std::make_unique<StructLiteral>(
        name, std::move(fields), loc);
}

// ═══════════════════════════════════════════════════════════════════════════════
// Pattern parsing
// ═══════════════════════════════════════════════════════════════════════════════

// pattern → primaryPattern ("|" primaryPattern)*
PatternPtr Parser::parsePattern() {
    PatternPtr left = parsePrimaryPattern();
    if (!left) return nullptr;

    if (check(TokenType::Pipe)) {
        std::vector<PatternPtr> alternatives;
        alternatives.push_back(std::move(left));

        while (match(TokenType::Pipe)) {
            PatternPtr alt = parsePrimaryPattern();
            if (alt) {
                alternatives.push_back(std::move(alt));
            }
        }

        auto loc = alternatives.front()->location;
        return std::make_unique<OrPattern>(std::move(alternatives), loc);
    }

    return left;
}

PatternPtr Parser::parsePrimaryPattern() {
    auto loc = peek().location;

    // Wildcard: _
    if (check(TokenType::Identifier) && peek().lexeme == "_") {
        advance();
        return std::make_unique<WildcardPattern>(loc);
    }

    // Literal patterns: true, false, nil
    if (match(TokenType::KwTrue)) {
        auto lit = std::make_unique<BoolLiteral>(true, previous().location);
        return std::make_unique<LiteralPattern>(std::move(lit), loc);
    }
    if (match(TokenType::KwFalse)) {
        auto lit = std::make_unique<BoolLiteral>(false, previous().location);
        return std::make_unique<LiteralPattern>(std::move(lit), loc);
    }
    if (match(TokenType::KwNil)) {
        auto lit = std::make_unique<NilLiteral>(previous().location);
        return std::make_unique<LiteralPattern>(std::move(lit), loc);
    }

    // Integer literal pattern (possibly with range)
    if (check(TokenType::IntLiteral)) {
        Token tok = advance();
        int64_t val = 0;
        if (auto* pval = std::get_if<int64_t>(&tok.value)) {
            val = *pval;
        }
        auto lit = std::make_unique<NumberLiteral>(val, tok.location);

        // Check for range pattern: 1..10 or 1..=10
        if (check(TokenType::DotDot) || check(TokenType::DotDotEqual)) {
            bool inclusive = (peek().type == TokenType::DotDotEqual);
            advance(); // consume .. or ..=

            Token endTok = consume(TokenType::IntLiteral, "Expected integer in range pattern");
            int64_t endVal = 0;
            if (auto* pval = std::get_if<int64_t>(&endTok.value)) {
                endVal = *pval;
            }
            auto endLit = std::make_unique<NumberLiteral>(endVal, endTok.location);

            return std::make_unique<RangePattern>(
                std::move(lit), std::move(endLit), inclusive, loc);
        }

        return std::make_unique<LiteralPattern>(std::move(lit), loc);
    }

    // Float literal pattern
    if (check(TokenType::FloatLiteral)) {
        Token tok = advance();
        double val = 0.0;
        if (auto* pval = std::get_if<double>(&tok.value)) {
            val = *pval;
        }
        auto lit = std::make_unique<FloatLiteral>(val, tok.location);
        return std::make_unique<LiteralPattern>(std::move(lit), loc);
    }

    // String literal pattern
    if (check(TokenType::StringLiteral)) {
        Token tok = advance();
        std::string val;
        if (auto* pval = std::get_if<std::string>(&tok.value)) {
            val = *pval;
        }
        auto lit = std::make_unique<StringLiteral>(std::move(val), false, tok.location);
        return std::make_unique<LiteralPattern>(std::move(lit), loc);
    }

    // Char literal pattern
    if (check(TokenType::CharLiteral)) {
        Token tok = advance();
        char val = '\0';
        if (auto* pval = std::get_if<std::string>(&tok.value)) {
            if (!pval->empty()) val = (*pval)[0];
        }
        auto lit = std::make_unique<CharLiteral>(val, tok.location);
        return std::make_unique<LiteralPattern>(std::move(lit), loc);
    }

    // Mutable identifier pattern: mut x
    if (match(TokenType::KwMut)) {
        Token name = consume(TokenType::Identifier, "Expected identifier after 'mut'");
        return std::make_unique<IdentifierPattern>(name.lexeme, true, loc);
    }

    // Tuple pattern: (pattern, pattern, ...)
    if (match(TokenType::LeftParen)) {
        std::vector<PatternPtr> elements;
        if (!check(TokenType::RightParen)) {
            do {
                elements.push_back(parsePattern());
            } while (match(TokenType::Comma));
        }
        consume(TokenType::RightParen, "Expected ')' after tuple pattern");
        return std::make_unique<TuplePattern>(std::move(elements), loc);
    }

    // Identifier-based patterns
    if (check(TokenType::Identifier)) {
        Token name = advance();

        // Enum pattern: Name::Variant or Name::Variant(patterns)
        if (match(TokenType::ColonColon)) {
            Token variant = consume(TokenType::Identifier, "Expected variant name after '::'");

            std::vector<PatternPtr> fields;
            if (match(TokenType::LeftParen)) {
                if (!check(TokenType::RightParen)) {
                    do {
                        fields.push_back(parsePattern());
                    } while (match(TokenType::Comma));
                }
                consume(TokenType::RightParen, "Expected ')' after enum pattern fields");
            }

            return std::make_unique<EnumPattern>(
                name.lexeme, variant.lexeme, std::move(fields), loc);
        }

        // Struct pattern: Name { field: pattern, ... }
        if (check(TokenType::LeftBrace) &&
            current_ + 1 < tokens_.size() &&
            (tokens_[current_ + 1].type == TokenType::Identifier ||
             tokens_[current_ + 1].type == TokenType::DotDot)) {
            advance(); // consume '{'

            std::vector<std::pair<std::string, PatternPtr>> fields;
            bool hasRest = false;

            while (!check(TokenType::RightBrace) && !isAtEnd()) {
                // Check for rest pattern: ..
                if (match(TokenType::DotDot)) {
                    hasRest = true;
                    break;
                }

                Token fieldName = consume(TokenType::Identifier, "Expected field name in struct pattern");

                PatternPtr fieldPattern = nullptr;
                if (match(TokenType::Colon)) {
                    fieldPattern = parsePattern();
                } else {
                    // Shorthand: `{ x }` is equivalent to `{ x: x }`
                    fieldPattern = std::make_unique<IdentifierPattern>(
                        fieldName.lexeme, false, fieldName.location);
                }

                fields.emplace_back(fieldName.lexeme, std::move(fieldPattern));

                if (!match(TokenType::Comma)) break;
            }

            consume(TokenType::RightBrace, "Expected '}' after struct pattern");

            return std::make_unique<StructPattern>(
                name.lexeme, std::move(fields), hasRest, loc);
        }

        // Simple identifier pattern
        return std::make_unique<IdentifierPattern>(name.lexeme, false, loc);
    }

    // Negative number literal pattern: -42
    if (match(TokenType::Minus)) {
        if (check(TokenType::IntLiteral)) {
            Token tok = advance();
            int64_t val = 0;
            if (auto* pval = std::get_if<int64_t>(&tok.value)) {
                val = -(*pval);
            }
            auto lit = std::make_unique<NumberLiteral>(val, loc);
            return std::make_unique<LiteralPattern>(std::move(lit), loc);
        }
        if (check(TokenType::FloatLiteral)) {
            Token tok = advance();
            double val = 0.0;
            if (auto* pval = std::get_if<double>(&tok.value)) {
                val = -(*pval);
            }
            auto lit = std::make_unique<FloatLiteral>(val, loc);
            return std::make_unique<LiteralPattern>(std::move(lit), loc);
        }
        error("Expected number after '-' in pattern", loc);
        return nullptr;
    }

    error("Expected pattern, got '" + peek().lexeme + "'", peek().location);
    // Try to recover by creating an error expression and skipping
    advance();
    return nullptr;
}

// ═══════════════════════════════════════════════════════════════════════════════
// Type annotation parsing
// ═══════════════════════════════════════════════════════════════════════════════

// type → primaryType ("?" → OptionalType)*
TypeAnnotationPtr Parser::parseTypeAnnotation() {
    TypeAnnotationPtr type = parsePrimaryType();
    if (!type) return nullptr;

    // Optional type suffix: Type?
    while (match(TokenType::QuestionMark)) {
        auto loc = previous().location;
        type = std::make_unique<OptionalType>(std::move(type), loc);
    }

    return type;
}

TypeAnnotationPtr Parser::parsePrimaryType() {
    auto loc = peek().location;

    // Function type: fn(Type, Type) -> Type
    if (match(TokenType::KwFn)) {
        consume(TokenType::LeftParen, "Expected '(' in function type");

        std::vector<TypeAnnotationPtr> paramTypes;
        if (!check(TokenType::RightParen)) {
            do {
                paramTypes.push_back(parseTypeAnnotation());
            } while (match(TokenType::Comma));
        }

        consume(TokenType::RightParen, "Expected ')' in function type");
        consume(TokenType::Arrow, "Expected '->' in function type");

        TypeAnnotationPtr returnType = parseTypeAnnotation();

        return std::make_unique<FunctionType>(
            std::move(paramTypes), std::move(returnType), loc);
    }

    // Array type: [Type]
    if (match(TokenType::LeftBracket)) {
        TypeAnnotationPtr elementType = parseTypeAnnotation();
        consume(TokenType::RightBracket, "Expected ']' after array type");
        return std::make_unique<ArrayType>(std::move(elementType), loc);
    }

    // Tuple type: (Type, Type, ...)
    if (match(TokenType::LeftParen)) {
        std::vector<TypeAnnotationPtr> types;
        if (!check(TokenType::RightParen)) {
            do {
                types.push_back(parseTypeAnnotation());
            } while (match(TokenType::Comma));
        }
        consume(TokenType::RightParen, "Expected ')' after tuple type");
        return std::make_unique<TupleType>(std::move(types), loc);
    }

    // Named type: Identifier, possibly generic: Identifier<Type, Type>
    // Also handle Self keyword as a type
    if (check(TokenType::Identifier) || check(TokenType::KwSelfType)) {
        Token name = advance();

        // Check for generic type arguments: Name<T, U>
        if (match(TokenType::Less)) {
            std::vector<TypeAnnotationPtr> typeArgs;
            if (!check(TokenType::Greater)) {
                do {
                    typeArgs.push_back(parseTypeAnnotation());
                } while (match(TokenType::Comma));
            }
            consume(TokenType::Greater, "Expected '>' after type arguments");
            return std::make_unique<GenericType>(
                name.lexeme, std::move(typeArgs), loc);
        }

        return std::make_unique<SimpleType>(name.lexeme, loc);
    }

    error("Expected type annotation, got '" + peek().lexeme + "'", peek().location);
    // Create an error type and try to recover
    auto errExpr = createErrorExpr("Expected type annotation, got '" + peek().lexeme + "'");
    // Try to skip the problematic token
    advance();
    return nullptr;
}

// ═══════════════════════════════════════════════════════════════════════════════
// Helpers
// ═══════════════════════════════════════════════════════════════════════════════

// <T, U: Trait1 + Trait2>
std::vector<GenericParam> Parser::parseGenericParams() {
    std::vector<GenericParam> params;

    consume(TokenType::Less, "Expected '<' for generic parameters");

    if (!check(TokenType::Greater)) {
        do {
            Token name = consume(TokenType::Identifier, "Expected generic parameter name");

            std::vector<TypeAnnotationPtr> bounds;
            if (match(TokenType::Colon)) {
                bounds.push_back(parseTypeAnnotation());
                while (match(TokenType::Plus)) {
                    bounds.push_back(parseTypeAnnotation());
                }
            }

            params.emplace_back(name.lexeme, std::move(bounds));
        } while (match(TokenType::Comma));
    }

    consume(TokenType::Greater, "Expected '>' after generic parameters");

    return params;
}

// (param, param, ...)
std::vector<Parameter> Parser::parseParameters() {
    std::vector<Parameter> params;

    consume(TokenType::LeftParen, "Expected '(' for parameter list");

    if (!check(TokenType::RightParen)) {
        do {
            params.push_back(parseParameter());
        } while (match(TokenType::Comma));
    }

    consume(TokenType::RightParen, "Expected ')' after parameter list");

    return params;
}

// mut? IDENTIFIER (: type)? (= defaultValue)?
Parameter Parser::parseParameter() {
    bool isMutable = false;
    if (match(TokenType::KwMut)) {
        isMutable = true;
    }

    // Handle `self` parameter
    if (match(TokenType::KwSelf)) {
        return Parameter("self", nullptr, nullptr, isMutable);
    }

    Token name = consume(TokenType::Identifier, "Expected parameter name");

    TypeAnnotationPtr type = nullptr;
    if (match(TokenType::Colon)) {
        type = parseTypeAnnotation();
    }

    ExprPtr defaultValue = nullptr;
    if (match(TokenType::Equal)) {
        defaultValue = parseExpression();
    }

    return Parameter(name.lexeme, std::move(type), std::move(defaultValue), isMutable);
}

// Precedence table for infix operators
int Parser::getInfixPrecedence(TokenType type) const {
    switch (type) {
        // Assignment (precedence 1, right-associative)
        case TokenType::Equal:
        case TokenType::PlusEqual:
        case TokenType::MinusEqual:
        case TokenType::StarEqual:
        case TokenType::SlashEqual:
        case TokenType::PercentEqual:
        case TokenType::AmpersandEqual:
        case TokenType::PipeEqual:
        case TokenType::CaretEqual:
        case TokenType::ShiftLeftEqual:
        case TokenType::ShiftRightEqual:
            return 1;

        // Pipe operator
        case TokenType::PipeGreater:
            return 2;

        // Range
        case TokenType::DotDot:
        case TokenType::DotDotEqual:
            return 3;

        // Logical or
        case TokenType::KwOr:
            return 4;

        // Logical and
        case TokenType::KwAnd:
            return 5;

        // Equality
        case TokenType::EqualEqual:
        case TokenType::BangEqual:
            return 6;

        // Comparison
        case TokenType::Less:
        case TokenType::LessEqual:
        case TokenType::Greater:
        case TokenType::GreaterEqual:
            return 7;

        // Null coalesce
        case TokenType::DoubleQuestion:
            return 8;

        // Bitwise or
        case TokenType::Pipe:
            return 9;

        // Bitwise xor
        case TokenType::Caret:
            return 10;

        // Bitwise and
        case TokenType::Ampersand:
            return 11;

        // Shift
        case TokenType::ShiftLeft:
        case TokenType::ShiftRight:
            return 12;

        // Addition
        case TokenType::Plus:
        case TokenType::Minus:
            return 13;

        // Multiplication
        case TokenType::Star:
        case TokenType::Slash:
        case TokenType::Percent:
            return 14;

        default:
            return 0; // Not an infix operator
    }
}

int Parser::getPostfixPrecedence(TokenType type) const {
    switch (type) {
        case TokenType::LeftParen:    // function call
        case TokenType::LeftBracket:  // index
        case TokenType::Dot:          // member access
        case TokenType::QuestionDot:  // optional chaining
        case TokenType::KwAs:         // type cast
            return 16;
        default:
            return 0;
    }
}

int Parser::getPrefixPrecedence(TokenType type) const {
    switch (type) {
        case TokenType::Minus:
        case TokenType::KwNot:
        case TokenType::Bang:
        case TokenType::Tilde:
            return 15;
        default:
            return 0;
    }
}

bool Parser::isAssignmentOp(TokenType type) const {
    switch (type) {
        case TokenType::Equal:
        case TokenType::PlusEqual:
        case TokenType::MinusEqual:
        case TokenType::StarEqual:
        case TokenType::SlashEqual:
        case TokenType::PercentEqual:
        case TokenType::AmpersandEqual:
        case TokenType::PipeEqual:
        case TokenType::CaretEqual:
        case TokenType::ShiftLeftEqual:
        case TokenType::ShiftRightEqual:
            return true;
        default:
            return false;
    }
}

bool Parser::isCompoundAssignOp(TokenType type) const {
    switch (type) {
        case TokenType::PlusEqual:
        case TokenType::MinusEqual:
        case TokenType::StarEqual:
        case TokenType::SlashEqual:
        case TokenType::PercentEqual:
        case TokenType::AmpersandEqual:
        case TokenType::PipeEqual:
        case TokenType::CaretEqual:
        case TokenType::ShiftLeftEqual:
        case TokenType::ShiftRightEqual:
            return true;
        default:
            return false;
    }
}

// Heuristic to detect struct literal: Identifier { ident: ...
// Called after consuming the identifier, when peek() is '{'
bool Parser::isStructLiteralStart() const {
    if (!check(TokenType::LeftBrace)) return false;

    // Look ahead: { Identifier : (not ::)
    if (current_ + 2 < tokens_.size()) {
        const Token& afterBrace = tokens_[current_ + 1];
        const Token& afterIdent = tokens_[current_ + 2];

        if (afterBrace.type == TokenType::Identifier &&
            afterIdent.type == TokenType::Colon) {
            return true;
        }

        // Empty struct literal: Name { }
        if (afterBrace.type == TokenType::RightBrace) {
            return true;
        }
    }

    return false;
}

} // namespace nyx
