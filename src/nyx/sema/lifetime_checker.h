#pragma once
#include "../ast/ast.h"
#include "../types/type.h"
#include "../common/diagnostic_engine.h"
#include <string>
#include <vector>
#include <unordered_map>
#include <unordered_set>

namespace nyx {

/// Represents a lifetime scope - where a reference is valid
struct LifetimeScope {
    std::string lifetime;
    ASTNode* startScope;  // Where the lifetime begins
    ASTNode* endScope;    // Where the lifetime ends
    
    LifetimeScope(std::string lt, ASTNode* start, ASTNode* end)
        : lifetime(std::move(lt)), startScope(start), endScope(end) {}
};

/// LifetimeChecker: Validates lifetime relationships
/// 
/// Rules implemented:
/// 1. References don't outlive their referent
/// 2. Lifetime bounds are satisfied ('a: 'b means 'a outlives 'b)
/// 3. Returned references are valid
/// 4. No use-after-free (simplified: scope-based)
class LifetimeChecker {
public:
    explicit LifetimeChecker(DiagnosticEngine& diag);
    
    // Enter/exit scopes for lifetime tracking
    void enterScope(ASTNode* scope);
    void exitScope();
    
    // Register a lifetime parameter (e.g., 'a in fn foo<'a>())
    void declareLifetimeParam(const std::string& name, const SourceLocation& loc);
    
    // Register a reference with its lifetime
    void registerReference(const std::string& lifetime, TypePtr type, const SourceLocation& loc);
    
    // Validate that a lifetime is valid in the current context
    bool isValidLifetime(const std::string& lifetime) const;
    
    // Check if lifetime1 outlives lifetime2
    bool outlives(const std::string& lifetime1, const std::string& lifetime2) const;
    
    // Check if a returned reference is valid
    bool validateReturnLifetime(TypePtr returnType, const SourceLocation& loc);
    
    // Check if a lifetime annotation is valid
    bool validateLifetimeAnnotation(const std::string& lifetime, const SourceLocation& loc);
    
    // Get the diagnostic engine for error reporting
    DiagnosticEngine& getDiagnostics() { return diag_; }

private:
    DiagnosticEngine& diag_;
    
    // Stack of active lifetime parameters in scope
    std::vector<std::unordered_set<std::string>> lifetimeParamStack_;
    
    // Active references with their lifetimes
    std::vector<std::unordered_map<std::string, std::pair<TypePtr, SourceLocation>>> activeReferences_;
    
    // Lifetime bounds: 'a: 'b means 'a outlives 'b
    // Map from lifetime to the set of lifetimes it outlives
    std::vector<std::unordered_map<std::string, std::unordered_set<std::string>>> lifetimeBounds_;
    
    // Error reporting
    void reportLifetimeError(const std::string& msg, const SourceLocation& loc);
    void reportLifetimeMismatch(const std::string& expected, const std::string& actual, 
                                 const SourceLocation& loc);
    void reportUndeclaredLifetime(const std::string& lifetime, const SourceLocation& loc);
};

} // namespace nyx
