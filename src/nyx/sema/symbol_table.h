#pragma once
#include "../types/type.h"
#include "../common/source_location.h"
#include <string>
#include <unordered_map>
#include <vector>
#include <memory>
#include <optional>

namespace nyx {

struct Symbol {
    std::string name;
    TypePtr type;
    bool isMutable;
    bool isInitialized;
    SourceLocation declLocation;

    // For functions
    bool isFunction = false;

    // For types (struct, enum, trait)
    bool isType = false;

    // For modules
    bool isModule = false;

    Symbol() : isMutable(false), isInitialized(false) {}
    Symbol(const std::string& name, TypePtr type, bool isMutable, SourceLocation loc)
        : name(name), type(type), isMutable(isMutable), isInitialized(true), declLocation(loc) {}
};

class Scope {
public:
    enum class Kind {
        Global,
        Function,
        Block,
        Loop,
        Module,
        Struct,
        Enum,
        Trait,
        Impl,
    };

    Kind kind;
    Scope* parent;
    std::string name;  // For named scopes (functions, modules, etc.)
    TypePtr returnType; // For function scopes — expected return type

    Scope(Kind kind, Scope* parent, const std::string& name = "")
        : kind(kind), parent(parent), name(name) {}

    bool declare(const std::string& name, Symbol symbol);
    std::optional<Symbol> lookup(const std::string& name) const;  // This scope only
    std::optional<Symbol> resolve(const std::string& name) const; // Walk up scope chain
    bool exists(const std::string& name) const;

    // Check if we're inside a loop (for break/continue validation)
    bool isInsideLoop() const;
    // Check if we're inside a function (for return validation)
    bool isInsideFunction() const;
    // Get the enclosing function's return type
    TypePtr getEnclosingReturnType() const;

private:
    std::unordered_map<std::string, Symbol> symbols_;
};

class SymbolTable {
public:
    SymbolTable();

    void pushScope(Scope::Kind kind, const std::string& name = "");
    void popScope();
    
    // Aliases for enterScope/exitScope compatibility
    void enterScope() { pushScope(Scope::Kind::Block); }
    void exitScope() { popScope(); }
    
    Scope& currentScope();
    const Scope& currentScope() const;

    bool declare(const std::string& name, Symbol symbol);
    std::optional<Symbol> resolve(const std::string& name) const;
    bool existsInCurrentScope(const std::string& name) const;

    // Set/get the return type for the current function scope
    void setReturnType(TypePtr type);
    TypePtr getReturnType() const;

    bool isInsideLoop() const;
    bool isInsideFunction() const;

private:
    std::vector<std::unique_ptr<Scope>> scopes_;
    Scope* current_ = nullptr;
};

} // namespace nyx
