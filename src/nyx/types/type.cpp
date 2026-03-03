#include "type.h"
#include <sstream>

namespace nyx {

// ── Factory methods ─────────────────────────────────────────────────────────

TypePtr Type::makeInt() {
    return std::make_shared<Type>(TypeKind::Int, "int");
}

TypePtr Type::makeFloat() {
    return std::make_shared<Type>(TypeKind::Float, "float");
}

TypePtr Type::makeBool() {
    return std::make_shared<Type>(TypeKind::Bool, "bool");
}

TypePtr Type::makeString() {
    return std::make_shared<Type>(TypeKind::String, "string");
}

TypePtr Type::makeChar() {
    return std::make_shared<Type>(TypeKind::Char, "char");
}

TypePtr Type::makeVoid() {
    return std::make_shared<Type>(TypeKind::Void, "void");
}

TypePtr Type::makeNever() {
    return std::make_shared<Type>(TypeKind::Never, "never");
}

TypePtr Type::makeError() {
    return std::make_shared<Type>(TypeKind::Error, "<error>");
}

TypePtr Type::makeArray(TypePtr elemType) {
    auto t = std::make_shared<Type>(TypeKind::Array);
    t->elementType = std::move(elemType);
    return t;
}

TypePtr Type::makeTuple(std::vector<TypePtr> elements) {
    auto t = std::make_shared<Type>(TypeKind::Tuple);
    t->typeArgs = std::move(elements);
    return t;
}

TypePtr Type::makeMap(TypePtr keyType, TypePtr valueType) {
    auto t = std::make_shared<Type>(TypeKind::Map);
    t->typeArgs.push_back(std::move(keyType));
    t->typeArgs.push_back(std::move(valueType));
    return t;
}

TypePtr Type::makeOptional(TypePtr innerType) {
    auto t = std::make_shared<Type>(TypeKind::Optional);
    t->elementType = std::move(innerType);
    return t;
}

TypePtr Type::makeFunction(std::vector<TypePtr> params, TypePtr retType) {
    auto t = std::make_shared<Type>(TypeKind::Function);
    t->typeArgs = std::move(params);
    t->returnType = std::move(retType);
    return t;
}

TypePtr Type::makeStruct(const std::string& name,
                         std::unordered_map<std::string, TypePtr> fields) {
    auto t = std::make_shared<Type>(TypeKind::Struct, name);
    t->fields = std::move(fields);
    return t;
}

TypePtr Type::makeEnum(const std::string& name) {
    return std::make_shared<Type>(TypeKind::Enum, name);
}

TypePtr Type::makeTrait(const std::string& name) {
    return std::make_shared<Type>(TypeKind::Trait, name);
}

TypePtr Type::makeGeneric(const std::string& name, std::vector<TypePtr> bounds) {
    auto t = std::make_shared<Type>(TypeKind::Generic, name);
    t->bounds = std::move(bounds);
    return t;
}

TypePtr Type::makeTypeVariable(int id) {
    auto t = std::make_shared<Type>(TypeKind::TypeVariable);
    t->typeVarId = id;
    t->name = "?" + std::to_string(id);
    return t;
}

// ── Type queries ────────────────────────────────────────────────────────────

bool Type::isPrimitive() const {
    switch (kind) {
        case TypeKind::Int:
        case TypeKind::Float:
        case TypeKind::Bool:
        case TypeKind::String:
        case TypeKind::Char:
        case TypeKind::Void:
            return true;
        default:
            return false;
    }
}

// ── Type comparison ─────────────────────────────────────────────────────────

bool Type::equals(const TypePtr& other) const {
    if (!other) return false;
    if (kind != other->kind) return false;

    switch (kind) {
        case TypeKind::Int:
        case TypeKind::Float:
        case TypeKind::Bool:
        case TypeKind::String:
        case TypeKind::Char:
        case TypeKind::Void:
        case TypeKind::Never:
            return true;

        case TypeKind::Error:
            return true;  // All error types are considered equal

        case TypeKind::Array:
            return elementType && other->elementType &&
                   elementType->equals(other->elementType);

        case TypeKind::Tuple:
            if (typeArgs.size() != other->typeArgs.size()) return false;
            for (size_t i = 0; i < typeArgs.size(); ++i) {
                if (!typeArgs[i]->equals(other->typeArgs[i])) return false;
            }
            return true;

        case TypeKind::Map:
            if (typeArgs.size() != 2 || other->typeArgs.size() != 2) return false;
            return typeArgs[0]->equals(other->typeArgs[0]) &&
                   typeArgs[1]->equals(other->typeArgs[1]);

        case TypeKind::Set:
            return elementType && other->elementType &&
                   elementType->equals(other->elementType);

        case TypeKind::Optional:
            return elementType && other->elementType &&
                   elementType->equals(other->elementType);

        case TypeKind::Function: {
            if (typeArgs.size() != other->typeArgs.size()) return false;
            for (size_t i = 0; i < typeArgs.size(); ++i) {
                if (!typeArgs[i]->equals(other->typeArgs[i])) return false;
            }
            if (!returnType && !other->returnType) return true;
            if (!returnType || !other->returnType) return false;
            return returnType->equals(other->returnType);
        }

        case TypeKind::Struct:
        case TypeKind::Enum:
        case TypeKind::Trait:
            return name == other->name;

        case TypeKind::Generic:
            return name == other->name;

        case TypeKind::TypeVariable:
            return typeVarId == other->typeVarId;
    }

    return false;
}

bool Type::isAssignableTo(const TypePtr& target) const {
    if (!target) return false;

    // Error types are assignable to anything (error recovery)
    if (kind == TypeKind::Error || target->kind == TypeKind::Error) return true;

    // Never is assignable to anything (it never produces a value)
    if (kind == TypeKind::Never) return true;

    // Exact match
    if (equals(target)) return true;

    // Numeric widening: int → float
    if (kind == TypeKind::Int && target->kind == TypeKind::Float) return true;

    // T is assignable to T? (optional promotion)
    if (target->kind == TypeKind::Optional && target->elementType) {
        if (equals(target->elementType)) return true;
        if (isAssignableTo(target->elementType)) return true;
    }

    // nil is assignable to any optional type
    // (nil is represented as Void in some contexts, but we handle it via Optional)

    return false;
}

// ── Pretty printing ─────────────────────────────────────────────────────────

std::string Type::toString() const {
    switch (kind) {
        case TypeKind::Int:     return "int";
        case TypeKind::Float:   return "float";
        case TypeKind::Bool:    return "bool";
        case TypeKind::String:  return "string";
        case TypeKind::Char:    return "char";
        case TypeKind::Void:    return "void";
        case TypeKind::Never:   return "never";
        case TypeKind::Error:   return "<error>";

        case TypeKind::Array: {
            std::string result = "[";
            if (elementType) result += elementType->toString();
            result += "]";
            return result;
        }

        case TypeKind::Tuple: {
            std::string result = "(";
            for (size_t i = 0; i < typeArgs.size(); ++i) {
                if (i > 0) result += ", ";
                result += typeArgs[i]->toString();
            }
            result += ")";
            return result;
        }

        case TypeKind::Map: {
            std::string result = "Map<";
            if (typeArgs.size() >= 2) {
                result += typeArgs[0]->toString() + ", " + typeArgs[1]->toString();
            }
            result += ">";
            return result;
        }

        case TypeKind::Set: {
            std::string result = "Set<";
            if (elementType) result += elementType->toString();
            result += ">";
            return result;
        }

        case TypeKind::Optional: {
            if (elementType) return elementType->toString() + "?";
            return "?";
        }

        case TypeKind::Function: {
            std::string result = "fn(";
            for (size_t i = 0; i < typeArgs.size(); ++i) {
                if (i > 0) result += ", ";
                result += typeArgs[i]->toString();
            }
            result += ") -> ";
            result += returnType ? returnType->toString() : "void";
            return result;
        }

        case TypeKind::Struct:
            return name;

        case TypeKind::Enum:
            return name;

        case TypeKind::Trait:
            return name;

        case TypeKind::Generic:
            return name;

        case TypeKind::TypeVariable:
            return name;  // "?0", "?1", etc.
    }

    return "<unknown>";
}

} // namespace nyx
