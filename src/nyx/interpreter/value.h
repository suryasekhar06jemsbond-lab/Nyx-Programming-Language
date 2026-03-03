#pragma once
#include "../ast/ast.h"
#include "../ast/expressions.h"
#include "../ast/declarations.h"
#include <variant>
#include <string>
#include <vector>
#include <unordered_map>
#include <memory>
#include <functional>
#include <iostream>
#include <sstream>
#include <cmath>
#include <algorithm>

namespace nyx {

// Forward declarations
class Environment;
class Interpreter;

struct Value;
using ValuePtr = std::shared_ptr<Value>;

// ── A callable (function or lambda) ─────────────────────────────────────────

struct NyxCallable {
    std::string name;
    std::vector<std::string> paramNames;
    std::vector<bool> paramMutable;
    FunctionDecl* declaration = nullptr;   // For user-defined functions
    LambdaExpr* lambda = nullptr;          // For lambdas
    std::shared_ptr<Environment> closure;  // Captured environment

    // For built-in functions
    using BuiltinFn = std::function<ValuePtr(Interpreter&, std::vector<ValuePtr>)>;
    BuiltinFn builtin = nullptr;
    int arity = -1;  // -1 means variadic

    bool isBuiltin() const { return builtin != nullptr; }
};

// ── A struct instance ───────────────────────────────────────────────────────

struct NyxStruct {
    std::string typeName;
    std::unordered_map<std::string, ValuePtr> fields;
};

// ── An enum variant instance ────────────────────────────────────────────────

struct NyxEnumVariant {
    std::string enumName;
    std::string variantName;
    std::vector<ValuePtr> tupleValues;
    std::unordered_map<std::string, ValuePtr> structValues;
};

// ── An array ────────────────────────────────────────────────────────────────

struct NyxArray {
    std::vector<ValuePtr> elements;
};

// ── A map ───────────────────────────────────────────────────────────────────

struct NyxMap {
    // Use vector of pairs since ValuePtr isn't easily hashable
    std::vector<std::pair<ValuePtr, ValuePtr>> entries;
};

// ── A tuple ─────────────────────────────────────────────────────────────────

struct NyxTuple {
    std::vector<ValuePtr> elements;
};

// ── The main Value type ─────────────────────────────────────────────────────

struct Value {
    enum class Kind {
        Nil,
        Int,
        Float,
        Bool,
        String,
        Char,
        Array,
        Map,
        Tuple,
        Struct,
        EnumVariant,
        Function,
        Void,
    };

    Kind kind;

    // Storage
    int64_t intVal = 0;
    double floatVal = 0.0;
    bool boolVal = false;
    std::string stringVal;
    char charVal = '\0';
    std::shared_ptr<NyxArray> arrayVal;
    std::shared_ptr<NyxMap> mapVal;
    std::shared_ptr<NyxTuple> tupleVal;
    std::shared_ptr<NyxStruct> structVal;
    std::shared_ptr<NyxEnumVariant> enumVal;
    std::shared_ptr<NyxCallable> callableVal;

    // ── Factory methods ─────────────────────────────────────────────────

    static ValuePtr makeNil() {
        auto v = std::make_shared<Value>();
        v->kind = Kind::Nil;
        return v;
    }

    static ValuePtr makeInt(int64_t val) {
        auto v = std::make_shared<Value>();
        v->kind = Kind::Int;
        v->intVal = val;
        return v;
    }

    static ValuePtr makeFloat(double val) {
        auto v = std::make_shared<Value>();
        v->kind = Kind::Float;
        v->floatVal = val;
        return v;
    }

    static ValuePtr makeBool(bool val) {
        auto v = std::make_shared<Value>();
        v->kind = Kind::Bool;
        v->boolVal = val;
        return v;
    }

    static ValuePtr makeString(const std::string& val) {
        auto v = std::make_shared<Value>();
        v->kind = Kind::String;
        v->stringVal = val;
        return v;
    }

    static ValuePtr makeChar(char val) {
        auto v = std::make_shared<Value>();
        v->kind = Kind::Char;
        v->charVal = val;
        return v;
    }

    static ValuePtr makeVoid() {
        auto v = std::make_shared<Value>();
        v->kind = Kind::Void;
        return v;
    }

    static ValuePtr makeArray(std::vector<ValuePtr> elements) {
        auto v = std::make_shared<Value>();
        v->kind = Kind::Array;
        v->arrayVal = std::make_shared<NyxArray>();
        v->arrayVal->elements = std::move(elements);
        return v;
    }

    static ValuePtr makeMap(std::vector<std::pair<ValuePtr, ValuePtr>> entries) {
        auto v = std::make_shared<Value>();
        v->kind = Kind::Map;
        v->mapVal = std::make_shared<NyxMap>();
        v->mapVal->entries = std::move(entries);
        return v;
    }

    static ValuePtr makeTuple(std::vector<ValuePtr> elements) {
        auto v = std::make_shared<Value>();
        v->kind = Kind::Tuple;
        v->tupleVal = std::make_shared<NyxTuple>();
        v->tupleVal->elements = std::move(elements);
        return v;
    }

    static ValuePtr makeStruct(const std::string& typeName,
                                std::unordered_map<std::string, ValuePtr> fields) {
        auto v = std::make_shared<Value>();
        v->kind = Kind::Struct;
        v->structVal = std::make_shared<NyxStruct>();
        v->structVal->typeName = typeName;
        v->structVal->fields = std::move(fields);
        return v;
    }

    static ValuePtr makeEnumVariant(const std::string& enumName,
                                     const std::string& variantName,
                                     std::vector<ValuePtr> tupleValues = {},
                                     std::unordered_map<std::string, ValuePtr> structValues = {}) {
        auto v = std::make_shared<Value>();
        v->kind = Kind::EnumVariant;
        v->enumVal = std::make_shared<NyxEnumVariant>();
        v->enumVal->enumName = enumName;
        v->enumVal->variantName = variantName;
        v->enumVal->tupleValues = std::move(tupleValues);
        v->enumVal->structValues = std::move(structValues);
        return v;
    }

    static ValuePtr makeFunction(std::shared_ptr<NyxCallable> callable) {
        auto v = std::make_shared<Value>();
        v->kind = Kind::Function;
        v->callableVal = std::move(callable);
        return v;
    }

    static ValuePtr makeBuiltin(const std::string& name, int arity,
                                 NyxCallable::BuiltinFn fn) {
        auto callable = std::make_shared<NyxCallable>();
        callable->name = name;
        callable->arity = arity;
        callable->builtin = std::move(fn);
        return makeFunction(std::move(callable));
    }

    // ── Type queries ────────────────────────────────────────────────────

    bool isNil() const { return kind == Kind::Nil; }
    bool isInt() const { return kind == Kind::Int; }
    bool isFloat() const { return kind == Kind::Float; }
    bool isNumeric() const { return kind == Kind::Int || kind == Kind::Float; }
    bool isBool() const { return kind == Kind::Bool; }
    bool isString() const { return kind == Kind::String; }
    bool isChar() const { return kind == Kind::Char; }
    bool isArray() const { return kind == Kind::Array; }
    bool isMap() const { return kind == Kind::Map; }
    bool isTuple() const { return kind == Kind::Tuple; }
    bool isStruct() const { return kind == Kind::Struct; }
    bool isEnumVariant() const { return kind == Kind::EnumVariant; }
    bool isCallable() const { return kind == Kind::Function; }
    bool isVoid() const { return kind == Kind::Void; }

    bool isTruthy() const {
        switch (kind) {
            case Kind::Nil:   return false;
            case Kind::Bool:  return boolVal;
            case Kind::Int:   return intVal != 0;
            case Kind::Float: return floatVal != 0.0;
            case Kind::String: return !stringVal.empty();
            case Kind::Array: return arrayVal && !arrayVal->elements.empty();
            default:          return true;
        }
    }

    // ── Conversion ──────────────────────────────────────────────────────

    double toFloat() const {
        switch (kind) {
            case Kind::Int:   return static_cast<double>(intVal);
            case Kind::Float: return floatVal;
            case Kind::Bool:  return boolVal ? 1.0 : 0.0;
            default:          return 0.0;
        }
    }

    std::string toString() const {
        switch (kind) {
            case Kind::Nil:
                return "nil";
            case Kind::Int:
                return std::to_string(intVal);
            case Kind::Float: {
                std::ostringstream oss;
                oss << floatVal;
                return oss.str();
            }
            case Kind::Bool:
                return boolVal ? "true" : "false";
            case Kind::String:
                return stringVal;
            case Kind::Char:
                return std::string(1, charVal);
            case Kind::Array: {
                std::ostringstream oss;
                oss << "[";
                if (arrayVal) {
                    for (size_t i = 0; i < arrayVal->elements.size(); ++i) {
                        if (i > 0) oss << ", ";
                        if (arrayVal->elements[i]->isString()) {
                            oss << "\"" << arrayVal->elements[i]->toString() << "\"";
                        } else {
                            oss << arrayVal->elements[i]->toString();
                        }
                    }
                }
                oss << "]";
                return oss.str();
            }
            case Kind::Map: {
                std::ostringstream oss;
                oss << "{";
                if (mapVal) {
                    for (size_t i = 0; i < mapVal->entries.size(); ++i) {
                        if (i > 0) oss << ", ";
                        auto& [k, val] = mapVal->entries[i];
                        if (k->isString()) {
                            oss << "\"" << k->toString() << "\"";
                        } else {
                            oss << k->toString();
                        }
                        oss << ": ";
                        if (val->isString()) {
                            oss << "\"" << val->toString() << "\"";
                        } else {
                            oss << val->toString();
                        }
                    }
                }
                oss << "}";
                return oss.str();
            }
            case Kind::Tuple: {
                std::ostringstream oss;
                oss << "(";
                if (tupleVal) {
                    for (size_t i = 0; i < tupleVal->elements.size(); ++i) {
                        if (i > 0) oss << ", ";
                        oss << tupleVal->elements[i]->toString();
                    }
                }
                oss << ")";
                return oss.str();
            }
            case Kind::Struct: {
                std::ostringstream oss;
                if (structVal) {
                    oss << structVal->typeName << " { ";
                    bool first = true;
                    for (auto& [name, val] : structVal->fields) {
                        if (!first) oss << ", ";
                        first = false;
                        oss << name << ": " << val->toString();
                    }
                    oss << " }";
                }
                return oss.str();
            }
            case Kind::EnumVariant: {
                std::ostringstream oss;
                if (enumVal) {
                    oss << enumVal->variantName;
                    if (!enumVal->tupleValues.empty()) {
                        oss << "(";
                        for (size_t i = 0; i < enumVal->tupleValues.size(); ++i) {
                            if (i > 0) oss << ", ";
                            oss << enumVal->tupleValues[i]->toString();
                        }
                        oss << ")";
                    } else if (!enumVal->structValues.empty()) {
                        oss << " { ";
                        bool first = true;
                        for (auto& [name, val] : enumVal->structValues) {
                            if (!first) oss << ", ";
                            first = false;
                            oss << name << ": " << val->toString();
                        }
                        oss << " }";
                    }
                }
                return oss.str();
            }
            case Kind::Function: {
                if (callableVal) {
                    return "<fn " + callableVal->name + ">";
                }
                return "<fn>";
            }
            case Kind::Void:
                return "void";
        }
        return "<unknown>";
    }

    // ── Comparison ──────────────────────────────────────────────────────

    bool equals(const ValuePtr& other) const {
        if (!other) return false;
        if (kind != other->kind) {
            // Allow int/float cross-comparison
            if (isNumeric() && other->isNumeric()) {
                return toFloat() == other->toFloat();
            }
            return false;
        }
        switch (kind) {
            case Kind::Nil:   return true;
            case Kind::Int:   return intVal == other->intVal;
            case Kind::Float: return floatVal == other->floatVal;
            case Kind::Bool:  return boolVal == other->boolVal;
            case Kind::String: return stringVal == other->stringVal;
            case Kind::Char:  return charVal == other->charVal;
            case Kind::Void:  return true;
            case Kind::Array: {
                if (!arrayVal || !other->arrayVal) return arrayVal == other->arrayVal;
                auto& a = arrayVal->elements;
                auto& b = other->arrayVal->elements;
                if (a.size() != b.size()) return false;
                for (size_t i = 0; i < a.size(); ++i) {
                    if (!a[i]->equals(b[i])) return false;
                }
                return true;
            }
            case Kind::Tuple: {
                if (!tupleVal || !other->tupleVal) return tupleVal == other->tupleVal;
                auto& a = tupleVal->elements;
                auto& b = other->tupleVal->elements;
                if (a.size() != b.size()) return false;
                for (size_t i = 0; i < a.size(); ++i) {
                    if (!a[i]->equals(b[i])) return false;
                }
                return true;
            }
            case Kind::Struct: {
                if (!structVal || !other->structVal) return structVal == other->structVal;
                if (structVal->typeName != other->structVal->typeName) return false;
                if (structVal->fields.size() != other->structVal->fields.size()) return false;
                for (auto& [name, val] : structVal->fields) {
                    auto it = other->structVal->fields.find(name);
                    if (it == other->structVal->fields.end()) return false;
                    if (!val->equals(it->second)) return false;
                }
                return true;
            }
            case Kind::EnumVariant: {
                if (!enumVal || !other->enumVal) return enumVal == other->enumVal;
                if (enumVal->enumName != other->enumVal->enumName) return false;
                if (enumVal->variantName != other->enumVal->variantName) return false;
                if (enumVal->tupleValues.size() != other->enumVal->tupleValues.size()) return false;
                for (size_t i = 0; i < enumVal->tupleValues.size(); ++i) {
                    if (!enumVal->tupleValues[i]->equals(other->enumVal->tupleValues[i])) return false;
                }
                for (auto& [name, val] : enumVal->structValues) {
                    auto it = other->enumVal->structValues.find(name);
                    if (it == other->enumVal->structValues.end()) return false;
                    if (!val->equals(it->second)) return false;
                }
                return true;
            }
            case Kind::Map: {
                if (!mapVal || !other->mapVal) return mapVal == other->mapVal;
                if (mapVal->entries.size() != other->mapVal->entries.size()) return false;
                // O(n^2) comparison since maps are stored as vectors
                for (auto& [k1, v1] : mapVal->entries) {
                    bool found = false;
                    for (auto& [k2, v2] : other->mapVal->entries) {
                        if (k1->equals(k2) && v1->equals(v2)) {
                            found = true;
                            break;
                        }
                    }
                    if (!found) return false;
                }
                return true;
            }
            case Kind::Function:
                // Functions are equal only if they are the same object
                return callableVal == other->callableVal;
        }
        return false;
    }

    /// Compare two values. Returns -1, 0, or 1.
    int compare(const ValuePtr& other) const {
        if (!other) return 1;

        // Numeric cross-comparison
        if (isNumeric() && other->isNumeric()) {
            double a = toFloat();
            double b = other->toFloat();
            if (a < b) return -1;
            if (a > b) return 1;
            return 0;
        }

        if (kind != other->kind) {
            return static_cast<int>(kind) < static_cast<int>(other->kind) ? -1 : 1;
        }

        switch (kind) {
            case Kind::Int:
                if (intVal < other->intVal) return -1;
                if (intVal > other->intVal) return 1;
                return 0;
            case Kind::Float:
                if (floatVal < other->floatVal) return -1;
                if (floatVal > other->floatVal) return 1;
                return 0;
            case Kind::String:
                if (stringVal < other->stringVal) return -1;
                if (stringVal > other->stringVal) return 1;
                return 0;
            case Kind::Char:
                if (charVal < other->charVal) return -1;
                if (charVal > other->charVal) return 1;
                return 0;
            case Kind::Bool:
                if (boolVal == other->boolVal) return 0;
                return boolVal ? 1 : -1;
            default:
                // Non-comparable types
                return 0;
        }
    }

    // ── Deep copy ───────────────────────────────────────────────────────

    ValuePtr clone() const {
        switch (kind) {
            case Kind::Nil:    return makeNil();
            case Kind::Int:    return makeInt(intVal);
            case Kind::Float:  return makeFloat(floatVal);
            case Kind::Bool:   return makeBool(boolVal);
            case Kind::String: return makeString(stringVal);
            case Kind::Char:   return makeChar(charVal);
            case Kind::Void:   return makeVoid();
            case Kind::Array: {
                std::vector<ValuePtr> elems;
                if (arrayVal) {
                    for (auto& e : arrayVal->elements) {
                        elems.push_back(e->clone());
                    }
                }
                return makeArray(std::move(elems));
            }
            case Kind::Tuple: {
                std::vector<ValuePtr> elems;
                if (tupleVal) {
                    for (auto& e : tupleVal->elements) {
                        elems.push_back(e->clone());
                    }
                }
                return makeTuple(std::move(elems));
            }
            case Kind::Map: {
                std::vector<std::pair<ValuePtr, ValuePtr>> entries;
                if (mapVal) {
                    for (auto& [k, v] : mapVal->entries) {
                        entries.emplace_back(k->clone(), v->clone());
                    }
                }
                return makeMap(std::move(entries));
            }
            case Kind::Struct: {
                std::unordered_map<std::string, ValuePtr> fields;
                if (structVal) {
                    for (auto& [name, val] : structVal->fields) {
                        fields[name] = val->clone();
                    }
                    return makeStruct(structVal->typeName, std::move(fields));
                }
                return makeStruct("", std::move(fields));
            }
            case Kind::EnumVariant: {
                std::vector<ValuePtr> tupleVals;
                std::unordered_map<std::string, ValuePtr> structVals;
                if (enumVal) {
                    for (auto& v : enumVal->tupleValues) {
                        tupleVals.push_back(v->clone());
                    }
                    for (auto& [name, val] : enumVal->structValues) {
                        structVals[name] = val->clone();
                    }
                    return makeEnumVariant(enumVal->enumName, enumVal->variantName,
                                           std::move(tupleVals), std::move(structVals));
                }
                return makeEnumVariant("", "", std::move(tupleVals), std::move(structVals));
            }
            case Kind::Function:
                // Functions share their callable — no deep copy of closures
                return makeFunction(callableVal);
        }
        return makeNil();
    }

    // ── Type name for typeof() ──────────────────────────────────────────

    std::string typeName() const {
        switch (kind) {
            case Kind::Nil:         return "nil";
            case Kind::Int:         return "int";
            case Kind::Float:       return "float";
            case Kind::Bool:        return "bool";
            case Kind::String:      return "string";
            case Kind::Char:        return "char";
            case Kind::Array:       return "array";
            case Kind::Map:         return "map";
            case Kind::Tuple:       return "tuple";
            case Kind::Struct:
                return structVal ? structVal->typeName : "struct";
            case Kind::EnumVariant:
                return enumVal ? enumVal->enumName : "enum";
            case Kind::Function:    return "function";
            case Kind::Void:        return "void";
        }
        return "unknown";
    }
};

} // namespace nyx
