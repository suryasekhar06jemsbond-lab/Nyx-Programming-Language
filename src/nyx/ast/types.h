#pragma once
#include "ast.h"
#include <utility>

namespace nyx {

// ── Type annotation nodes (syntax-level, NOT semantic types) ────────────────

/// A simple named type: `int`, `bool`, `MyStruct`, `Self`
class SimpleType : public TypeAnnotation {
public:
    std::string name;

    SimpleType(std::string name, SourceLocation loc)
        : TypeAnnotation(std::move(loc)), name(std::move(name)) {}

    void accept(ASTVisitor& v) override { v.visit(*this); }
};

/// An array type: `[int]`
class ArrayType : public TypeAnnotation {
public:
    TypeAnnotationPtr elementType;

    ArrayType(TypeAnnotationPtr elementType, SourceLocation loc)
        : TypeAnnotation(std::move(loc)),
          elementType(std::move(elementType)) {}

    void accept(ASTVisitor& v) override { v.visit(*this); }
};

/// A tuple type: `(int, string, bool)`
class TupleType : public TypeAnnotation {
public:
    std::vector<TypeAnnotationPtr> elementTypes;

    TupleType(std::vector<TypeAnnotationPtr> elementTypes, SourceLocation loc)
        : TypeAnnotation(std::move(loc)),
          elementTypes(std::move(elementTypes)) {}

    void accept(ASTVisitor& v) override { v.visit(*this); }
};

/// A function type: `fn(int, int) -> bool`
class FunctionType : public TypeAnnotation {
public:
    std::vector<TypeAnnotationPtr> paramTypes;
    TypeAnnotationPtr returnType;

    FunctionType(std::vector<TypeAnnotationPtr> paramTypes,
                 TypeAnnotationPtr returnType, SourceLocation loc)
        : TypeAnnotation(std::move(loc)),
          paramTypes(std::move(paramTypes)),
          returnType(std::move(returnType)) {}

    void accept(ASTVisitor& v) override { v.visit(*this); }
};

/// An optional type: `int?`
class OptionalType : public TypeAnnotation {
public:
    TypeAnnotationPtr innerType;

    OptionalType(TypeAnnotationPtr innerType, SourceLocation loc)
        : TypeAnnotation(std::move(loc)),
          innerType(std::move(innerType)) {}

    void accept(ASTVisitor& v) override { v.visit(*this); }
};

/// A generic (parameterized) type: `Map<string, int>`, `Vec<T>`
class GenericType : public TypeAnnotation {
public:
    std::string name;
    std::vector<TypeAnnotationPtr> typeArgs;

    GenericType(std::string name, std::vector<TypeAnnotationPtr> typeArgs,
                SourceLocation loc)
        : TypeAnnotation(std::move(loc)), name(std::move(name)),
          typeArgs(std::move(typeArgs)) {}

    void accept(ASTVisitor& v) override { v.visit(*this); }
};

} // namespace nyx
