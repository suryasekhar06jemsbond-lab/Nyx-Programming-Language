#pragma once
#include "token.h"
#include "../common/diagnostic_engine.h"
#include <string>
#include <vector>
#include <unordered_map>

namespace nyx {

/// Hand-written lexer/tokenizer for the Nyx programming language.
///
/// Usage:
///   DiagnosticEngine diag;
///   Lexer lexer(source, "main.nyx", diag);
///   auto tokens = lexer.tokenize();
class Lexer {
public:
    /// Construct a lexer for the given source code.
    /// @param source   The full source text.
    /// @param filename The filename (used in diagnostics).
    /// @param diag     The diagnostic engine to report errors to.
    Lexer(const std::string& source, const std::string& filename,
          DiagnosticEngine& diag);

    /// Tokenize the entire source and return the token stream.
    /// The last token is always TokenType::Eof.
    std::vector<Token> tokenize();

private:
    // ── Source navigation ─────────────────────────────────────────────
    char peek() const;
    char peekNext() const;
    char advance();
    bool match(char expected);
    bool isAtEnd() const;

    // ── Token construction ────────────────────────────────────────────
    Token makeToken(TokenType type) const;
    Token makeToken(TokenType type, LiteralValue value) const;
    Token errorToken(const std::string& message);

    // ── Scanning ──────────────────────────────────────────────────────
    void scanToken();
    void skipWhitespace();
    void skipLineComment();
    void skipBlockComment();

    void scanIdentifierOrKeyword();
    void scanNumber();
    void scanString();
    void scanChar();

    // ── Helpers ───────────────────────────────────────────────────────
    static bool isDigit(char c);
    static bool isHexDigit(char c);
    static bool isBinaryDigit(char c);
    static bool isOctalDigit(char c);
    static bool isAlpha(char c);
    static bool isAlphaNumeric(char c);

    char processEscapeSequence();

    // ── State ─────────────────────────────────────────────────────────
    std::string source_;
    std::string filename_;
    DiagnosticEngine& diag_;

    uint32_t start_ = 0;       // Start of current token being scanned
    uint32_t current_ = 0;     // Current position in source
    uint32_t line_ = 1;        // Current line (1-based)
    uint32_t column_ = 1;      // Current column (1-based)
    uint32_t startLine_ = 1;   // Line at start of current token
    uint32_t startColumn_ = 1; // Column at start of current token

    std::vector<Token> tokens_;

    // ── Keyword lookup table ──────────────────────────────────────────
    static const std::unordered_map<std::string, TokenType> keywords_;
};

} // namespace nyx
