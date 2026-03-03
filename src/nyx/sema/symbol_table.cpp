#include "symbol_table.h"

namespace nyx {

// ── Scope implementation ────────────────────────────────────────────────────

bool Scope::declare(const std::string& name, Symbol symbol) {
    if (symbols_.count(name)) {
        return false;  // Already declared in this scope
    }
    symbols_[name] = std::move(symbol);
    return true;
}

std::optional<Symbol> Scope::lookup(const std::string& name) const {
    auto it = symbols_.find(name);
    if (it != symbols_.end()) {
        return it->second;
    }
    return std::nullopt;
}

std::optional<Symbol> Scope::resolve(const std::string& name) const {
    // Search this scope first
    auto result = lookup(name);
    if (result) return result;

    // Walk up the scope chain
    if (parent) {
        return parent->resolve(name);
    }

    return std::nullopt;
}

bool Scope::exists(const std::string& name) const {
    return symbols_.count(name) > 0;
}

bool Scope::isInsideLoop() const {
    if (kind == Kind::Loop) return true;
    // Don't cross function boundaries when looking for loops
    if (kind == Kind::Function) return false;
    if (parent) return parent->isInsideLoop();
    return false;
}

bool Scope::isInsideFunction() const {
    if (kind == Kind::Function) return true;
    if (parent) return parent->isInsideFunction();
    return false;
}

TypePtr Scope::getEnclosingReturnType() const {
    if (kind == Kind::Function && returnType) {
        return returnType;
    }
    if (parent) return parent->getEnclosingReturnType();
    return nullptr;
}

// ── SymbolTable implementation ──────────────────────────────────────────────

SymbolTable::SymbolTable() {
    // Create the global scope
    scopes_.push_back(std::make_unique<Scope>(Scope::Kind::Global, nullptr, "<global>"));
    current_ = scopes_.back().get();
}

void SymbolTable::pushScope(Scope::Kind kind, const std::string& name) {
    scopes_.push_back(std::make_unique<Scope>(kind, current_, name));
    current_ = scopes_.back().get();
}

void SymbolTable::popScope() {
    if (current_ && current_->parent) {
        current_ = current_->parent;
    }
}

Scope& SymbolTable::currentScope() {
    return *current_;
}

const Scope& SymbolTable::currentScope() const {
    return *current_;
}

bool SymbolTable::declare(const std::string& name, Symbol symbol) {
    return current_->declare(name, std::move(symbol));
}

std::optional<Symbol> SymbolTable::resolve(const std::string& name) const {
    return current_->resolve(name);
}

bool SymbolTable::existsInCurrentScope(const std::string& name) const {
    return current_->exists(name);
}

void SymbolTable::setReturnType(TypePtr type) {
    // Walk up to find the nearest function scope and set its return type
    Scope* scope = current_;
    while (scope) {
        if (scope->kind == Scope::Kind::Function) {
            scope->returnType = std::move(type);
            return;
        }
        scope = scope->parent;
    }
    // If no function scope found, set on current (shouldn't normally happen)
    current_->returnType = std::move(type);
}

TypePtr SymbolTable::getReturnType() const {
    return current_->getEnclosingReturnType();
}

bool SymbolTable::isInsideLoop() const {
    return current_->isInsideLoop();
}

bool SymbolTable::isInsideFunction() const {
    return current_->isInsideFunction();
}

} // namespace nyx
