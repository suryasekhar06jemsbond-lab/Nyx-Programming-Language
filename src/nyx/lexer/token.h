#pragma once
#include "../common/source_location.h"
#include <string>
#include <variant>
#include <cstdint>
#include <ostream>

namespace nyx {

/// Every distinct token type in the Nyx language.
enum class TokenType {
    // ── Keywords (37) ─────────────────────────────────────────────────
    KwLet,
    KwMut,
    KwFn,
    KwReturn,
    KwIf,
    KwElse,
    KwWhile,
    KwFor,
    KwParFor,
    KwIn,
    KwLoop,
    KwBreak,
    KwContinue,
    KwMatch,
    KwStruct,
    KwEnum,
    KwTrait,
    KwImpl,
    KwType,
    KwPub,
    KwMod,
    KwUse,
    KwAs,
    KwTrue,
    KwFalse,
    KwNil,
    KwAnd,
    KwOr,
    KwNot,
    KwAsync,
    KwAwait,
    KwSpawn,
    KwTry,
    KwCatch,
    KwThrow,
    KwConst,
    KwSelf,      // self
    KwSelfType,  // Self

    // ── Literals ──────────────────────────────────────────────────────
    IntLiteral,
    FloatLiteral,
    StringLiteral,
    CharLiteral,
    Identifier,

    // ── Arithmetic operators ──────────────────────────────────────────
    Plus,           // +
    Minus,          // -
    Star,           // *
    Slash,          // /
    Percent,        // %

    // ── Bitwise operators ─────────────────────────────────────────────
    Ampersand,      // &
    Pipe,           // |
    Caret,          // ^
    Tilde,          // ~
    ShiftLeft,      // <<
    ShiftRight,     // >>

    // ── Comparison / equality ─────────────────────────────────────────
    Equal,          // =
    EqualEqual,     // ==
    BangEqual,      // !=
    Less,           // <
    LessEqual,      // <=
    Greater,        // >
    GreaterEqual,   // >=

    // ── Compound assignment ───────────────────────────────────────────
    PlusEqual,      // +=
    MinusEqual,     // -=
    StarEqual,      // *=
    SlashEqual,     // /=
    PercentEqual,   // %=
    AmpersandEqual, // &=
    PipeEqual,      // |=
    CaretEqual,     // ^=
    ShiftLeftEqual, // <<=
    ShiftRightEqual,// >>=

    // ── Arrows ────────────────────────────────────────────────────────
    Arrow,          // ->
    FatArrow,       // =>

    // ── Dots / ranges ─────────────────────────────────────────────────
    Dot,            // .
    DotDot,         // ..
    DotDotEqual,    // ..=
    Spread,         // ...

    // ── Null-safety / optional ────────────────────────────────────────
    QuestionMark,   // ?
    QuestionDot,    // ?.
    DoubleQuestion, // ??

    // ── Pipe operator ─────────────────────────────────────────────────
    PipeGreater,    // |>

    // ── Delimiters ────────────────────────────────────────────────────
    LeftParen,      // (
    RightParen,     // )
    LeftBracket,    // [
    RightBracket,   // ]
    LeftBrace,      // {
    RightBrace,     // }

    // ── Punctuation ───────────────────────────────────────────────────
    Comma,          // ,
    Colon,          // :
    ColonColon,     // ::
    Semicolon,      // ;
    Hash,           // #
    Bang,           // !

    // ── Special ───────────────────────────────────────────────────────
    Eof,
    Error,
    Newline,        // for future use
};

/// Return a human-readable name for a TokenType.
inline const char* tokenTypeToString(TokenType type) {
    switch (type) {
        // Keywords
        case TokenType::KwLet:        return "let";
        case TokenType::KwMut:        return "mut";
        case TokenType::KwFn:         return "fn";
        case TokenType::KwReturn:     return "return";
        case TokenType::KwIf:         return "if";
        case TokenType::KwElse:       return "else";
        case TokenType::KwWhile:      return "while";
        case TokenType::KwFor:        return "for";
        case TokenType::KwParFor:     return "par_for";
        case TokenType::KwIn:         return "in";
        case TokenType::KwLoop:       return "loop";
        case TokenType::KwBreak:      return "break";
        case TokenType::KwContinue:   return "continue";
        case TokenType::KwMatch:      return "match";
        case TokenType::KwStruct:     return "struct";
        case TokenType::KwEnum:       return "enum";
        case TokenType::KwTrait:      return "trait";
        case TokenType::KwImpl:       return "impl";
        case TokenType::KwType:       return "type";
        case TokenType::KwPub:        return "pub";
        case TokenType::KwMod:        return "mod";
        case TokenType::KwUse:        return "use";
        case TokenType::KwAs:         return "as";
        case TokenType::KwTrue:       return "true";
        case TokenType::KwFalse:      return "false";
        case TokenType::KwNil:        return "nil";
        case TokenType::KwAnd:        return "and";
        case TokenType::KwOr:         return "or";
        case TokenType::KwNot:        return "not";
        case TokenType::KwAsync:      return "async";
        case TokenType::KwAwait:      return "await";
        case TokenType::KwSpawn:      return "spawn";
        case TokenType::KwTry:        return "try";
        case TokenType::KwCatch:      return "catch";
        case TokenType::KwThrow:      return "throw";
        case TokenType::KwConst:      return "const";
        case TokenType::KwSelf:       return "self";
        case TokenType::KwSelfType:   return "Self";

        // Literals
        case TokenType::IntLiteral:    return "IntLiteral";
        case TokenType::FloatLiteral:  return "FloatLiteral";
        case TokenType::StringLiteral: return "StringLiteral";
        case TokenType::CharLiteral:   return "CharLiteral";
        case TokenType::Identifier:    return "Identifier";

        // Operators
        case TokenType::Plus:           return "+";
        case TokenType::Minus:          return "-";
        case TokenType::Star:           return "*";
        case TokenType::Slash:          return "/";
        case TokenType::Percent:        return "%";
        case TokenType::Ampersand:      return "&";
        case TokenType::Pipe:           return "|";
        case TokenType::Caret:          return "^";
        case TokenType::Tilde:          return "~";
        case TokenType::ShiftLeft:      return "<<";
        case TokenType::ShiftRight:     return ">>";
        case TokenType::Equal:          return "=";
        case TokenType::EqualEqual:     return "==";
        case TokenType::BangEqual:      return "!=";
        case TokenType::Less:           return "<";
        case TokenType::LessEqual:      return "<=";
        case TokenType::Greater:        return ">";
        case TokenType::GreaterEqual:   return ">=";
        case TokenType::PlusEqual:      return "+=";
        case TokenType::MinusEqual:     return "-=";
        case TokenType::StarEqual:      return "*=";
        case TokenType::SlashEqual:     return "/=";
        case TokenType::PercentEqual:   return "%=";
        case TokenType::AmpersandEqual: return "&=";
        case TokenType::PipeEqual:      return "|=";
        case TokenType::CaretEqual:     return "^=";
        case TokenType::ShiftLeftEqual: return "<<=";
        case TokenType::ShiftRightEqual:return ">>=";
        case TokenType::Arrow:          return "->";
        case TokenType::FatArrow:       return "=>";
        case TokenType::Dot:            return ".";
        case TokenType::DotDot:         return "..";
        case TokenType::DotDotEqual:    return "..=";
        case TokenType::Spread:         return "...";
        case TokenType::QuestionMark:   return "?";
        case TokenType::QuestionDot:    return "?.";
        case TokenType::DoubleQuestion: return "??";
        case TokenType::PipeGreater:    return "|>";

        // Delimiters
        case TokenType::LeftParen:      return "(";
        case TokenType::RightParen:     return ")";
        case TokenType::LeftBracket:    return "[";
        case TokenType::RightBracket:   return "]";
        case TokenType::LeftBrace:      return "{";
        case TokenType::RightBrace:     return "}";

        // Punctuation
        case TokenType::Comma:          return ",";
        case TokenType::Colon:          return ":";
        case TokenType::ColonColon:     return "::";
        case TokenType::Semicolon:      return ";";
        case TokenType::Hash:           return "#";
        case TokenType::Bang:           return "!";

        // Special
        case TokenType::Eof:            return "EOF";
        case TokenType::Error:          return "Error";
        case TokenType::Newline:        return "Newline";
    }
    return "<unknown>";
}

/// Holds the parsed value of a literal token.
/// - std::monostate for non-literal tokens
/// - int64_t for IntLiteral
/// - double for FloatLiteral
/// - std::string for StringLiteral / CharLiteral
using LiteralValue = std::variant<std::monostate, int64_t, double, std::string>;

/// A single token produced by the lexer.
struct Token {
    TokenType type;
    std::string lexeme;          // The raw source text of this token
    SourceLocation location;
    LiteralValue value;          // Parsed literal value (if applicable)

    Token()
        : type(TokenType::Eof) {}

    Token(TokenType type, const std::string& lexeme, SourceLocation loc,
          LiteralValue val = {})
        : type(type), lexeme(lexeme), location(loc), value(std::move(val)) {}

    /// Check if this token is of a given type.
    bool is(TokenType t) const { return type == t; }

    /// Check if this token is any of the given types.
    template <typename... Ts>
    bool isOneOf(Ts... types) const {
        return (... || is(types));
    }

    /// Check if this token is a keyword.
    bool isKeyword() const {
        return type >= TokenType::KwLet && type <= TokenType::KwSelfType;
    }

    /// Check if this token is a literal.
    bool isLiteral() const {
        return type >= TokenType::IntLiteral && type <= TokenType::Identifier;
    }
};

/// Stream output for Token (for debugging).
inline std::ostream& operator<<(std::ostream& os, const Token& tok) {
    os << "Token(" << tokenTypeToString(tok.type);
    if (!tok.lexeme.empty()) {
        os << ", \"" << tok.lexeme << "\"";
    }
    if (tok.location.isValid()) {
        os << ", " << tok.location.toString();
    }
    os << ")";
    return os;
}

} // namespace nyx
