#include "lexer.h"
#include <charconv>
#include <cstdlib>
#include <algorithm>
#include <sstream>

namespace nyx {

// ── Static keyword map ────────────────────────────────────────────────────────

const std::unordered_map<std::string, TokenType> Lexer::keywords_ = {
    {"let",      TokenType::KwLet},
    {"mut",      TokenType::KwMut},
    {"fn",       TokenType::KwFn},
    {"return",   TokenType::KwReturn},
    {"if",       TokenType::KwIf},
    {"else",     TokenType::KwElse},
    {"while",    TokenType::KwWhile},
    {"for",      TokenType::KwFor},
    {"par_for",  TokenType::KwParFor},
    {"in",       TokenType::KwIn},
    {"loop",     TokenType::KwLoop},
    {"break",    TokenType::KwBreak},
    {"continue", TokenType::KwContinue},
    {"match",    TokenType::KwMatch},
    {"struct",   TokenType::KwStruct},
    {"enum",     TokenType::KwEnum},
    {"trait",    TokenType::KwTrait},
    {"impl",     TokenType::KwImpl},
    {"type",     TokenType::KwType},
    {"pub",      TokenType::KwPub},
    {"mod",      TokenType::KwMod},
    {"use",      TokenType::KwUse},
    {"as",       TokenType::KwAs},
    {"true",     TokenType::KwTrue},
    {"false",    TokenType::KwFalse},
    {"nil",      TokenType::KwNil},
    {"and",      TokenType::KwAnd},
    {"or",       TokenType::KwOr},
    {"not",      TokenType::KwNot},
    {"async",    TokenType::KwAsync},
    {"await",    TokenType::KwAwait},
    {"spawn",    TokenType::KwSpawn},
    {"try",      TokenType::KwTry},
    {"catch",    TokenType::KwCatch},
    {"throw",    TokenType::KwThrow},
    {"const",    TokenType::KwConst},
    {"self",     TokenType::KwSelf},
    {"Self",     TokenType::KwSelfType},
};

// ── Constructor ───────────────────────────────────────────────────────────────

Lexer::Lexer(const std::string& source, const std::string& filename,
             DiagnosticEngine& diag)
    : source_(source), filename_(filename), diag_(diag) {}

// ── Public API ────────────────────────────────────────────────────────────────

std::vector<Token> Lexer::tokenize() {
    tokens_.clear();
    start_ = 0;
    current_ = 0;
    line_ = 1;
    column_ = 1;

    while (!isAtEnd()) {
        // Mark the start of the next token
        start_ = current_;
        startLine_ = line_;
        startColumn_ = column_;
        scanToken();
    }

    // Append EOF token
    start_ = current_;
    startLine_ = line_;
    startColumn_ = column_;
    tokens_.push_back(makeToken(TokenType::Eof));

    return tokens_;
}

// ── Source navigation ─────────────────────────────────────────────────────────

char Lexer::peek() const {
    if (isAtEnd()) return '\0';
    return source_[current_];
}

char Lexer::peekNext() const {
    if (current_ + 1 >= source_.size()) return '\0';
    return source_[current_ + 1];
}

char Lexer::advance() {
    char c = source_[current_];
    ++current_;
    if (c == '\n') {
        ++line_;
        column_ = 1;
    } else {
        ++column_;
    }
    return c;
}

bool Lexer::match(char expected) {
    if (isAtEnd()) return false;
    if (source_[current_] != expected) return false;
    advance();
    return true;
}

bool Lexer::isAtEnd() const {
    return current_ >= source_.size();
}

// ── Token construction ────────────────────────────────────────────────────────

Token Lexer::makeToken(TokenType type) const {
    std::string lexeme = source_.substr(start_, current_ - start_);
    SourceLocation loc(filename_, startLine_, startColumn_, start_,
                       current_ - start_);
    return Token(type, lexeme, loc);
}

Token Lexer::makeToken(TokenType type, LiteralValue value) const {
    std::string lexeme = source_.substr(start_, current_ - start_);
    SourceLocation loc(filename_, startLine_, startColumn_, start_,
                       current_ - start_);
    return Token(type, lexeme, loc, std::move(value));
}

Token Lexer::errorToken(const std::string& message) {
    std::string lexeme = source_.substr(start_, current_ - start_);
    SourceLocation loc(filename_, startLine_, startColumn_, start_,
                       current_ - start_);
    diag_.report(DiagnosticLevel::Error, message, loc);
    return Token(TokenType::Error, lexeme, loc);
}

// ── Main dispatch ─────────────────────────────────────────────────────────────

void Lexer::scanToken() {
    char c = advance();

    switch (c) {
        // ── Single-character tokens ───────────────────────────────────
        case '(': tokens_.push_back(makeToken(TokenType::LeftParen));    return;
        case ')': tokens_.push_back(makeToken(TokenType::RightParen));   return;
        case '[': tokens_.push_back(makeToken(TokenType::LeftBracket));  return;
        case ']': tokens_.push_back(makeToken(TokenType::RightBracket)); return;
        case '{': tokens_.push_back(makeToken(TokenType::LeftBrace));    return;
        case '}': tokens_.push_back(makeToken(TokenType::RightBrace));   return;
        case ',': tokens_.push_back(makeToken(TokenType::Comma));        return;
        case ';': tokens_.push_back(makeToken(TokenType::Semicolon));    return;
        case '~': tokens_.push_back(makeToken(TokenType::Tilde));        return;
        case '#': tokens_.push_back(makeToken(TokenType::Hash));         return;

        // ── Potentially multi-character tokens ────────────────────────

        case '+':
            tokens_.push_back(makeToken(match('=') ? TokenType::PlusEqual
                                                    : TokenType::Plus));
            return;

        case '-':
            if (match('>'))      tokens_.push_back(makeToken(TokenType::Arrow));
            else if (match('=')) tokens_.push_back(makeToken(TokenType::MinusEqual));
            else                 tokens_.push_back(makeToken(TokenType::Minus));
            return;

        case '*':
            tokens_.push_back(makeToken(match('=') ? TokenType::StarEqual
                                                    : TokenType::Star));
            return;

        case '/':
            if (peek() == '/') {
                skipLineComment();
            } else if (peek() == '*') {
                skipBlockComment();
            } else {
                tokens_.push_back(makeToken(match('=') ? TokenType::SlashEqual
                                                        : TokenType::Slash));
            }
            return;

        case '%':
            tokens_.push_back(makeToken(match('=') ? TokenType::PercentEqual
                                                    : TokenType::Percent));
            return;

        case '&':
            tokens_.push_back(makeToken(match('=') ? TokenType::AmpersandEqual
                                                    : TokenType::Ampersand));
            return;

        case '|':
            if (match('>'))      tokens_.push_back(makeToken(TokenType::PipeGreater));
            else if (match('=')) tokens_.push_back(makeToken(TokenType::PipeEqual));
            else                 tokens_.push_back(makeToken(TokenType::Pipe));
            return;

        case '^':
            tokens_.push_back(makeToken(match('=') ? TokenType::CaretEqual
                                                    : TokenType::Caret));
            return;

        case '=':
            if (match('='))      tokens_.push_back(makeToken(TokenType::EqualEqual));
            else if (match('>')) tokens_.push_back(makeToken(TokenType::FatArrow));
            else                 tokens_.push_back(makeToken(TokenType::Equal));
            return;

        case '!':
            tokens_.push_back(makeToken(match('=') ? TokenType::BangEqual
                                                    : TokenType::Bang));
            return;

        case '<':
            if (match('<')) {
                // << or <<=
                tokens_.push_back(makeToken(match('=') ? TokenType::ShiftLeftEqual
                                                        : TokenType::ShiftLeft));
            } else if (match('=')) {
                tokens_.push_back(makeToken(TokenType::LessEqual));
            } else {
                tokens_.push_back(makeToken(TokenType::Less));
            }
            return;

        case '>':
            if (match('>')) {
                // >> or >>=
                tokens_.push_back(makeToken(match('=') ? TokenType::ShiftRightEqual
                                                        : TokenType::ShiftRight));
            } else if (match('=')) {
                tokens_.push_back(makeToken(TokenType::GreaterEqual));
            } else {
                tokens_.push_back(makeToken(TokenType::Greater));
            }
            return;

        case '.':
            if (match('.')) {
                if (match('='))      tokens_.push_back(makeToken(TokenType::DotDotEqual));
                else if (match('.')) tokens_.push_back(makeToken(TokenType::Spread));
                else                 tokens_.push_back(makeToken(TokenType::DotDot));
            } else {
                tokens_.push_back(makeToken(TokenType::Dot));
            }
            return;

        case '?':
            if (match('.'))      tokens_.push_back(makeToken(TokenType::QuestionDot));
            else if (match('?')) tokens_.push_back(makeToken(TokenType::DoubleQuestion));
            else                 tokens_.push_back(makeToken(TokenType::QuestionMark));
            return;

        case ':':
            tokens_.push_back(makeToken(match(':') ? TokenType::ColonColon
                                                    : TokenType::Colon));
            return;

        // ── Whitespace ────────────────────────────────────────────────
        case ' ':
        case '\t':
        case '\r':
            // Skip whitespace — no token emitted
            return;

        case '\n':
            // Track newlines (no token emitted for now)
            return;

        // ── String / char literals ────────────────────────────────────
        case '"':
            scanString();
            return;

        case '\'':
            scanChar();
            return;

        default:
            // ── Numbers ───────────────────────────────────────────────
            if (isDigit(c)) {
                scanNumber();
                return;
            }

            // ── Identifiers / keywords ────────────────────────────────
            if (isAlpha(c)) {
                scanIdentifierOrKeyword();
                return;
            }

            // ── Unknown character ─────────────────────────────────────
            tokens_.push_back(errorToken(
                std::string("unexpected character '") + c + "'"));
            return;
    }
}

// ── Comments ──────────────────────────────────────────────────────────────────

void Lexer::skipLineComment() {
    // We've already consumed '/', now consume the second '/'
    advance(); // consume second '/'
    while (!isAtEnd() && peek() != '\n') {
        advance();
    }
    // Don't consume the newline — it will be handled by scanToken
}

void Lexer::skipBlockComment() {
    // We've already consumed '/', now consume '*'
    advance(); // consume '*'
    int depth = 1;

    while (!isAtEnd() && depth > 0) {
        if (peek() == '/' && peekNext() == '*') {
            advance(); // '/'
            advance(); // '*'
            ++depth;
        } else if (peek() == '*' && peekNext() == '/') {
            advance(); // '*'
            advance(); // '/'
            --depth;
        } else {
            advance();
        }
    }

    if (depth > 0) {
        SourceLocation loc(filename_, startLine_, startColumn_, start_,
                           current_ - start_);
        diag_.report(DiagnosticLevel::Error, "unterminated block comment", loc);
    }
}

// ── Identifiers & keywords ────────────────────────────────────────────────────

void Lexer::scanIdentifierOrKeyword() {
    while (!isAtEnd() && isAlphaNumeric(peek())) {
        advance();
    }

    std::string text = source_.substr(start_, current_ - start_);

    // Check keyword map
    auto it = keywords_.find(text);
    if (it != keywords_.end()) {
        TokenType kwType = it->second;
        // For true/false, store the boolean value
        if (kwType == TokenType::KwTrue) {
            tokens_.push_back(makeToken(kwType, static_cast<int64_t>(1)));
        } else if (kwType == TokenType::KwFalse) {
            tokens_.push_back(makeToken(kwType, static_cast<int64_t>(0)));
        } else {
            tokens_.push_back(makeToken(kwType));
        }
    } else {
        tokens_.push_back(makeToken(TokenType::Identifier));
    }
}

// ── Number literals ───────────────────────────────────────────────────────────

void Lexer::scanNumber() {
    // We've already consumed the first digit.
    // Check for hex, binary, octal prefixes (0x, 0b, 0o)
    char first = source_[start_];

    if (first == '0' && !isAtEnd()) {
        char prefix = peek();

        // ── Hexadecimal: 0x / 0X ─────────────────────────────────────
        if (prefix == 'x' || prefix == 'X') {
            advance(); // consume 'x'
            if (isAtEnd() || (!isHexDigit(peek()) && peek() != '_')) {
                tokens_.push_back(errorToken("expected hex digits after '0x'"));
                return;
            }
            while (!isAtEnd() && (isHexDigit(peek()) || peek() == '_')) {
                advance();
            }
            // Parse the value (strip underscores)
            std::string raw = source_.substr(start_ + 2, current_ - start_ - 2);
            raw.erase(std::remove(raw.begin(), raw.end(), '_'), raw.end());
            int64_t val = 0;
            try {
                val = static_cast<int64_t>(std::stoull(raw, nullptr, 16));
            } catch (...) {
                tokens_.push_back(errorToken("hex literal out of range"));
                return;
            }
            tokens_.push_back(makeToken(TokenType::IntLiteral, val));
            return;
        }

        // ── Binary: 0b / 0B ──────────────────────────────────────────
        if (prefix == 'b' || prefix == 'B') {
            advance(); // consume 'b'
            if (isAtEnd() || (!isBinaryDigit(peek()) && peek() != '_')) {
                tokens_.push_back(errorToken("expected binary digits after '0b'"));
                return;
            }
            while (!isAtEnd() && (isBinaryDigit(peek()) || peek() == '_')) {
                advance();
            }
            std::string raw = source_.substr(start_ + 2, current_ - start_ - 2);
            raw.erase(std::remove(raw.begin(), raw.end(), '_'), raw.end());
            int64_t val = 0;
            try {
                val = static_cast<int64_t>(std::stoull(raw, nullptr, 2));
            } catch (...) {
                tokens_.push_back(errorToken("binary literal out of range"));
                return;
            }
            tokens_.push_back(makeToken(TokenType::IntLiteral, val));
            return;
        }

        // ── Octal: 0o / 0O ───────────────────────────────────────────
        if (prefix == 'o' || prefix == 'O') {
            advance(); // consume 'o'
            if (isAtEnd() || (!isOctalDigit(peek()) && peek() != '_')) {
                tokens_.push_back(errorToken("expected octal digits after '0o'"));
                return;
            }
            while (!isAtEnd() && (isOctalDigit(peek()) || peek() == '_')) {
                advance();
            }
            std::string raw = source_.substr(start_ + 2, current_ - start_ - 2);
            raw.erase(std::remove(raw.begin(), raw.end(), '_'), raw.end());
            int64_t val = 0;
            try {
                val = static_cast<int64_t>(std::stoull(raw, nullptr, 8));
            } catch (...) {
                tokens_.push_back(errorToken("octal literal out of range"));
                return;
            }
            tokens_.push_back(makeToken(TokenType::IntLiteral, val));
            return;
        }
    }

    // ── Decimal integer or float ──────────────────────────────────────
    while (!isAtEnd() && (isDigit(peek()) || peek() == '_')) {
        advance();
    }

    bool isFloat = false;

    // Check for fractional part: '.' followed by a digit (not '..' range)
    if (!isAtEnd() && peek() == '.' && peekNext() != '.' && isDigit(peekNext())) {
        isFloat = true;
        advance(); // consume '.'
        while (!isAtEnd() && (isDigit(peek()) || peek() == '_')) {
            advance();
        }
    }

    // Check for exponent: e/E followed by optional +/- and digits
    if (!isAtEnd() && (peek() == 'e' || peek() == 'E')) {
        isFloat = true;
        advance(); // consume 'e'/'E'
        if (!isAtEnd() && (peek() == '+' || peek() == '-')) {
            advance(); // consume sign
        }
        if (isAtEnd() || !isDigit(peek())) {
            tokens_.push_back(errorToken("expected digits in exponent"));
            return;
        }
        while (!isAtEnd() && (isDigit(peek()) || peek() == '_')) {
            advance();
        }
    }

    // Extract the raw text and strip underscores
    std::string raw = source_.substr(start_, current_ - start_);
    raw.erase(std::remove(raw.begin(), raw.end(), '_'), raw.end());

    if (isFloat) {
        double val = 0.0;
        try {
            val = std::stod(raw);
        } catch (...) {
            tokens_.push_back(errorToken("float literal out of range"));
            return;
        }
        tokens_.push_back(makeToken(TokenType::FloatLiteral, val));
    } else {
        int64_t val = 0;
        try {
            val = static_cast<int64_t>(std::stoull(raw, nullptr, 10));
        } catch (...) {
            tokens_.push_back(errorToken("integer literal out of range"));
            return;
        }
        tokens_.push_back(makeToken(TokenType::IntLiteral, val));
    }
}

// ── String literals ───────────────────────────────────────────────────────────

void Lexer::scanString() {
    // Opening '"' has already been consumed.
    std::string value;

    while (!isAtEnd() && peek() != '"') {
        if (peek() == '\n') {
            // Allow multi-line strings but track the newline
            value += advance();
            continue;
        }
        if (peek() == '\\') {
            advance(); // consume backslash
            if (isAtEnd()) {
                tokens_.push_back(errorToken("unterminated string literal"));
                return;
            }

            // Check for string interpolation: \{
            if (peek() == '{') {
                // For now, include the interpolation marker literally as \{
                // A future parser pass will handle interpolation expansion.
                value += "\\{";
                advance(); // consume '{'
                continue;
            }

            value += processEscapeSequence();
        } else {
            value += advance();
        }
    }

    if (isAtEnd()) {
        tokens_.push_back(errorToken("unterminated string literal"));
        return;
    }

    advance(); // consume closing '"'
    tokens_.push_back(makeToken(TokenType::StringLiteral, value));
}

// ── Char literals ─────────────────────────────────────────────────────────────

void Lexer::scanChar() {
    // Opening '\'' has already been consumed.
    if (isAtEnd() || peek() == '\'') {
        if (!isAtEnd()) advance(); // consume closing quote
        tokens_.push_back(errorToken("empty character literal"));
        return;
    }

    std::string value;

    if (peek() == '\\') {
        advance(); // consume backslash
        if (isAtEnd()) {
            tokens_.push_back(errorToken("unterminated character literal"));
            return;
        }
        value += processEscapeSequence();
    } else {
        value += advance();
    }

    if (isAtEnd() || peek() != '\'') {
        // Consume until we find a closing quote or end of line
        while (!isAtEnd() && peek() != '\'' && peek() != '\n') {
            advance();
        }
        if (!isAtEnd() && peek() == '\'') advance();
        tokens_.push_back(errorToken("character literal must contain exactly one character"));
        return;
    }

    advance(); // consume closing '\''
    tokens_.push_back(makeToken(TokenType::CharLiteral, value));
}

// ── Escape sequence processing ────────────────────────────────────────────────

char Lexer::processEscapeSequence() {
    char c = advance();
    switch (c) {
        case '\\': return '\\';
        case '"':  return '"';
        case '\'': return '\'';
        case 'n':  return '\n';
        case 'r':  return '\r';
        case 't':  return '\t';
        case '0':  return '\0';
        default: {
            SourceLocation loc(filename_, line_, column_ - 2, current_ - 2, 2);
            diag_.report(DiagnosticLevel::Warning,
                         std::string("unknown escape sequence '\\") + c + "'", loc);
            return c;
        }
    }
}

// ── Character classification helpers ──────────────────────────────────────────

bool Lexer::isDigit(char c) {
    return c >= '0' && c <= '9';
}

bool Lexer::isHexDigit(char c) {
    return (c >= '0' && c <= '9') ||
           (c >= 'a' && c <= 'f') ||
           (c >= 'A' && c <= 'F');
}

bool Lexer::isBinaryDigit(char c) {
    return c == '0' || c == '1';
}

bool Lexer::isOctalDigit(char c) {
    return c >= '0' && c <= '7';
}

bool Lexer::isAlpha(char c) {
    return (c >= 'a' && c <= 'z') ||
           (c >= 'A' && c <= 'Z') ||
           c == '_';
}

bool Lexer::isAlphaNumeric(char c) {
    return isAlpha(c) || isDigit(c);
}

} // namespace nyx
