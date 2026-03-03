#pragma once
#include "value.h"
#include <string>
#include <unordered_map>
#include <memory>
#include <stdexcept>

namespace nyx {

/// Runtime environment with lexical scoping.
/// Each scope holds variable bindings and a pointer to its enclosing scope.
class Environment : public std::enable_shared_from_this<Environment> {
public:
    /// Create the global (root) environment.
    Environment();

    /// Create a nested scope with the given parent.
    explicit Environment(std::shared_ptr<Environment> parent);

    /// Define a new variable in the current scope.
    /// Allows shadowing of variables in outer scopes.
    void define(const std::string& name, ValuePtr value, bool isMutable = false);

    /// Look up a variable by name, walking up the scope chain.
    /// Throws std::runtime_error if not found.
    ValuePtr get(const std::string& name) const;

    /// Assign a new value to an existing variable.
    /// Walks up the scope chain to find the variable.
    /// Throws std::runtime_error if not found or if the variable is immutable.
    void set(const std::string& name, ValuePtr value);

    /// Check if a variable exists in this scope or any parent scope.
    bool has(const std::string& name) const;

    /// Get the parent environment.
    std::shared_ptr<Environment> parent() const { return parent_; }

private:
    struct Variable {
        ValuePtr value;
        bool isMutable;
    };

    std::unordered_map<std::string, Variable> variables_;
    std::shared_ptr<Environment> parent_;
};

} // namespace nyx
