#pragma once
#include "ast.h"
#include <utility>

namespace nyx {

// ── Pattern nodes ───────────────────────────────────────────────────────────

/// Matches a literal value: `42`, `"hello"`, `true`, etc.
class LiteralPattern : public Pattern {
public:
    ExprPtr literal;  // NumberLiteral, StringLiteral, BoolLiteral, etc.

    LiteralPattern(ExprPtr literal, SourceLocation loc)
        : Pattern(std::move(loc)), literal(std::move(literal)) {}

    void accept(ASTVisitor& v) override { v.visit(*this); }
};

/// Binds a value to a name: `x` or `mut x`
class IdentifierPattern : public Pattern {
public:
    std::string name;
    bool isMutable;

    IdentifierPattern(std::string name, bool isMutable, SourceLocation loc)
        : Pattern(std::move(loc)), name(std::move(name)),
          isMutable(isMutable) {}

    void accept(ASTVisitor& v) override { v.visit(*this); }
};

/// Matches anything without binding: `_`
class WildcardPattern : public Pattern {
public:
    explicit WildcardPattern(SourceLocation loc)
        : Pattern(std::move(loc)) {}

    void accept(ASTVisitor& v) override { v.visit(*this); }
};

/// Destructures a tuple: `(a, b, c)`
class TuplePattern : public Pattern {
public:
    std::vector<PatternPtr> elements;

    TuplePattern(std::vector<PatternPtr> elements, SourceLocation loc)
        : Pattern(std::move(loc)), elements(std::move(elements)) {}

    void accept(ASTVisitor& v) override { v.visit(*this); }
};

/// Destructures a struct: `Point { x, y, .. }`
class StructPattern : public Pattern {
public:
    std::string structName;
    std::vector<std::pair<std::string, PatternPtr>> fields;
    bool hasRest;  // true if `..` is present

    StructPattern(std::string structName,
                  std::vector<std::pair<std::string, PatternPtr>> fields,
                  bool hasRest, SourceLocation loc)
        : Pattern(std::move(loc)), structName(std::move(structName)),
          fields(std::move(fields)), hasRest(hasRest) {}

    void accept(ASTVisitor& v) override { v.visit(*this); }
};

/// Matches an enum variant: `Option::Some(x)` or `Color::Red`
class EnumPattern : public Pattern {
public:
    std::string enumName;
    std::string variantName;
    std::vector<PatternPtr> fields;

    EnumPattern(std::string enumName, std::string variantName,
                std::vector<PatternPtr> fields, SourceLocation loc)
        : Pattern(std::move(loc)), enumName(std::move(enumName)),
          variantName(std::move(variantName)),
          fields(std::move(fields)) {}

    void accept(ASTVisitor& v) override { v.visit(*this); }
};

/// Matches any of several alternatives: `1 | 2 | 3`
class OrPattern : public Pattern {
public:
    std::vector<PatternPtr> alternatives;

    OrPattern(std::vector<PatternPtr> alternatives, SourceLocation loc)
        : Pattern(std::move(loc)), alternatives(std::move(alternatives)) {}

    void accept(ASTVisitor& v) override { v.visit(*this); }
};

/// Matches a range of values: `1..10` or `1..=10`
class RangePattern : public Pattern {
public:
    ExprPtr start;
    ExprPtr end;
    bool inclusive;  // true for ..=, false for ..

    RangePattern(ExprPtr start, ExprPtr end, bool inclusive, SourceLocation loc)
        : Pattern(std::move(loc)), start(std::move(start)),
          end(std::move(end)), inclusive(inclusive) {}

    void accept(ASTVisitor& v) override { v.visit(*this); }
};

} // namespace nyx
