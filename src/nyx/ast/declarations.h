#pragma once
#include "ast.h"
#include <utility>

namespace nyx {

// ── Helper structs used by declaration nodes ────────────────────────────────

/// A function parameter.
struct Parameter {
    std::string name;
    TypeAnnotationPtr type;       // nullable — may be inferred
    ExprPtr defaultValue;         // nullable — no default
    bool isMutable;

    Parameter() : isMutable(false) {}
    Parameter(std::string name, TypeAnnotationPtr type, ExprPtr defaultValue,
              bool isMutable)
        : name(std::move(name)), type(std::move(type)),
          defaultValue(std::move(defaultValue)), isMutable(isMutable) {}
};

/// A generic type parameter with optional trait bounds.
struct GenericParam {
    std::string name;
    std::vector<TypeAnnotationPtr> bounds;  // e.g. `T: Display + Clone`

    GenericParam() = default;
    GenericParam(std::string name, std::vector<TypeAnnotationPtr> bounds)
        : name(std::move(name)), bounds(std::move(bounds)) {}
};

/// A field in a struct declaration.
struct StructField {
    std::string name;
    TypeAnnotationPtr type;
    bool isPublic;

    StructField() : isPublic(false) {}
    StructField(std::string name, TypeAnnotationPtr type, bool isPublic)
        : name(std::move(name)), type(std::move(type)), isPublic(isPublic) {}
};

/// A variant in an enum declaration.
/// Variants can be unit, tuple-like, or struct-like.
struct EnumVariant {
    std::string name;
    std::vector<TypeAnnotationPtr> tupleFields;   // for tuple variants: `Variant(int, string)`
    std::vector<StructField> structFields;         // for struct variants: `Variant { x: int }`

    EnumVariant() = default;
    EnumVariant(std::string name, std::vector<TypeAnnotationPtr> tupleFields,
                std::vector<StructField> structFields)
        : name(std::move(name)), tupleFields(std::move(tupleFields)),
          structFields(std::move(structFields)) {}
};

// ── Declaration nodes ───────────────────────────────────────────────────────

/// `fn name<T>(params) -> ReturnType { body }`
class FunctionDecl : public Decl {
public:
    std::string name;
    std::vector<GenericParam> genericParams;
    std::vector<Parameter> params;
    TypeAnnotationPtr returnType;  // nullable — may be inferred
    ExprPtr body;                  // typically a BlockExpr
    bool isPublic;
    bool isAsync;

    FunctionDecl(std::string name, std::vector<GenericParam> genericParams,
                 std::vector<Parameter> params, TypeAnnotationPtr returnType,
                 ExprPtr body, bool isPublic, bool isAsync, SourceLocation loc)
        : Decl(std::move(loc)), name(std::move(name)),
          genericParams(std::move(genericParams)),
          params(std::move(params)), returnType(std::move(returnType)),
          body(std::move(body)), isPublic(isPublic), isAsync(isAsync) {}

    void accept(ASTVisitor& v) override { v.visit(*this); }
};

/// `struct Name<T> { fields }`
class StructDecl : public Decl {
public:
    std::string name;
    std::vector<GenericParam> genericParams;
    std::vector<StructField> fields;
    bool isPublic;

    StructDecl(std::string name, std::vector<GenericParam> genericParams,
               std::vector<StructField> fields, bool isPublic,
               SourceLocation loc)
        : Decl(std::move(loc)), name(std::move(name)),
          genericParams(std::move(genericParams)),
          fields(std::move(fields)), isPublic(isPublic) {}

    void accept(ASTVisitor& v) override { v.visit(*this); }
};

/// `enum Name<T> { variants }`
class EnumDecl : public Decl {
public:
    std::string name;
    std::vector<GenericParam> genericParams;
    std::vector<EnumVariant> variants;
    bool isPublic;

    EnumDecl(std::string name, std::vector<GenericParam> genericParams,
             std::vector<EnumVariant> variants, bool isPublic,
             SourceLocation loc)
        : Decl(std::move(loc)), name(std::move(name)),
          genericParams(std::move(genericParams)),
          variants(std::move(variants)), isPublic(isPublic) {}

    void accept(ASTVisitor& v) override { v.visit(*this); }
};

/// `trait Name<T>: SuperTrait { methods }`
class TraitDecl : public Decl {
public:
    std::string name;
    std::vector<GenericParam> genericParams;
    std::vector<TypeAnnotationPtr> superTraits;
    std::vector<std::unique_ptr<FunctionDecl>> methods;
    bool isPublic;

    TraitDecl(std::string name, std::vector<GenericParam> genericParams,
              std::vector<TypeAnnotationPtr> superTraits,
              std::vector<std::unique_ptr<FunctionDecl>> methods,
              bool isPublic, SourceLocation loc)
        : Decl(std::move(loc)), name(std::move(name)),
          genericParams(std::move(genericParams)),
          superTraits(std::move(superTraits)),
          methods(std::move(methods)), isPublic(isPublic) {}

    void accept(ASTVisitor& v) override { v.visit(*this); }
};

/// `impl Type { methods }` or `impl Trait for Type { methods }`
class ImplDecl : public Decl {
public:
    TypeAnnotationPtr targetType;
    TypeAnnotationPtr traitType;  // nullable — plain `impl Type` has no trait
    std::vector<GenericParam> genericParams;
    std::vector<std::unique_ptr<FunctionDecl>> methods;

    ImplDecl(TypeAnnotationPtr targetType, TypeAnnotationPtr traitType,
             std::vector<GenericParam> genericParams,
             std::vector<std::unique_ptr<FunctionDecl>> methods,
             SourceLocation loc)
        : Decl(std::move(loc)), targetType(std::move(targetType)),
          traitType(std::move(traitType)),
          genericParams(std::move(genericParams)),
          methods(std::move(methods)) {}

    void accept(ASTVisitor& v) override { v.visit(*this); }
};

/// `type Alias<T> = TargetType`
class TypeAliasDecl : public Decl {
public:
    std::string name;
    std::vector<GenericParam> genericParams;
    TypeAnnotationPtr type;
    bool isPublic;

    TypeAliasDecl(std::string name, std::vector<GenericParam> genericParams,
                  TypeAnnotationPtr type, bool isPublic, SourceLocation loc)
        : Decl(std::move(loc)), name(std::move(name)),
          genericParams(std::move(genericParams)),
          type(std::move(type)), isPublic(isPublic) {}

    void accept(ASTVisitor& v) override { v.visit(*this); }
};

/// `mod name { body }`
class ModuleDecl : public Decl {
public:
    std::string name;
    std::vector<StmtPtr> body;
    bool isPublic;

    ModuleDecl(std::string name, std::vector<StmtPtr> body, bool isPublic,
               SourceLocation loc)
        : Decl(std::move(loc)), name(std::move(name)),
          body(std::move(body)), isPublic(isPublic) {}

    void accept(ASTVisitor& v) override { v.visit(*this); }
};

/// `use path::to::module` or `use path::to::module as alias` or `use path::*`
class UseDecl : public Decl {
public:
    std::vector<std::string> path;
    std::string alias;  // empty if no alias
    bool isGlob;        // true for `use module::*`

    UseDecl(std::vector<std::string> path, std::string alias, bool isGlob,
            SourceLocation loc)
        : Decl(std::move(loc)), path(std::move(path)),
          alias(std::move(alias)), isGlob(isGlob) {}

    void accept(ASTVisitor& v) override { v.visit(*this); }
};

/// `const NAME: Type = value`
class ConstDecl : public Decl {
public:
    std::string name;
    TypeAnnotationPtr type;
    ExprPtr value;
    bool isPublic;

    ConstDecl(std::string name, TypeAnnotationPtr type, ExprPtr value,
              bool isPublic, SourceLocation loc)
        : Decl(std::move(loc)), name(std::move(name)),
          type(std::move(type)), value(std::move(value)),
          isPublic(isPublic) {}

    void accept(ASTVisitor& v) override { v.visit(*this); }
};

} // namespace nyx
