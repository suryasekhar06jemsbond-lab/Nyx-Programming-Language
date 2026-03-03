#pragma once
#include <string>
#include <vector>
#include <memory>
#include <unordered_map>

namespace nyx {

enum class TypeKind {
    Int,
    Float,
    Bool,
    String,
    Char,
    Void,
    Never,
    Array,
    Tuple,
    Map,
    Set,
    Optional,
    Function,
    Struct,
    Enum,
    Trait,
    Generic,       // Unresolved generic parameter T
    TypeVariable,  // For type inference — an unknown type to be solved
    Error,         // Sentinel for error recovery
};

class Type;
using TypePtr = std::shared_ptr<Type>;  // shared because types are referenced from many places

class Type {
public:
    TypeKind kind;

    // For named types (struct, enum, trait, generic param)
    std::string name;

    // For compound types
    std::vector<TypePtr> typeArgs;  // Array<T> → [T], Tuple → [T, U, V], Map → [K, V], Function params
    TypePtr returnType;             // For Function types
    TypePtr elementType;            // For Array, Set, Optional

    // For struct types — field name → type
    std::unordered_map<std::string, TypePtr> fields;

    // For enum types — variant name → associated types
    struct EnumVariantInfo {
        std::string name;
        std::vector<TypePtr> tupleTypes;
        std::unordered_map<std::string, TypePtr> structFields;
    };
    std::vector<EnumVariantInfo> variants;

    // For trait types — method signatures
    struct MethodSignature {
        std::string name;
        std::vector<TypePtr> paramTypes;
        TypePtr returnType;
    };
    std::vector<MethodSignature> methods;

    // For generic params — bounds (trait constraints)
    std::vector<TypePtr> bounds;

    // For TypeVariable (inference)
    int typeVarId = -1;

    // For references — lifetime annotation (e.g., 'a, 'static)
    std::string lifetime;

    // Is this type mutable?
    bool isMutable = false;

    // Constructors
    explicit Type(TypeKind kind) : kind(kind) {}
    Type(TypeKind kind, const std::string& name) : kind(kind), name(name) {}

    // Factory methods for common types
    static TypePtr makeInt();
    static TypePtr makeFloat();
    static TypePtr makeBool();
    static TypePtr makeString();
    static TypePtr makeChar();
    static TypePtr makeVoid();
    static TypePtr makeNever();
    static TypePtr makeError();
    static TypePtr makeArray(TypePtr elementType);
    static TypePtr makeTuple(std::vector<TypePtr> elements);
    static TypePtr makeMap(TypePtr keyType, TypePtr valueType);
    static TypePtr makeOptional(TypePtr innerType);
    static TypePtr makeFunction(std::vector<TypePtr> params, TypePtr returnType);
    static TypePtr makeStruct(const std::string& name, std::unordered_map<std::string, TypePtr> fields);
    static TypePtr makeEnum(const std::string& name);
    static TypePtr makeTrait(const std::string& name);
    static TypePtr makeGeneric(const std::string& name, std::vector<TypePtr> bounds = {});
    static TypePtr makeTypeVariable(int id);

    // Type queries
    bool isNumeric() const { return kind == TypeKind::Int || kind == TypeKind::Float; }
    bool isIntegral() const { return kind == TypeKind::Int; }
    bool isPrimitive() const;
    bool isError() const { return kind == TypeKind::Error; }
    bool isNever() const { return kind == TypeKind::Never; }
    bool isVoid() const { return kind == TypeKind::Void; }
    bool isOptional() const { return kind == TypeKind::Optional; }
    bool isCallable() const { return kind == TypeKind::Function; }
    bool hasLifetime() const { return !lifetime.empty(); }
    const std::string& getLifetime() const { return lifetime; }

    // Type comparison
    bool equals(const TypePtr& other) const;
    bool isAssignableTo(const TypePtr& other) const;  // Can this type be assigned to `other`?

    // Pretty printing
    std::string toString() const;
};

} // namespace nyx
