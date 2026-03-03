#include "lifetime_checker.h"
#include <sstream>

namespace nyx {

LifetimeChecker::LifetimeChecker(DiagnosticEngine& diag) : diag_(diag) {
    // Add built-in lifetimes
    lifetimeParamStack_.push_back(std::unordered_set<std::string>());
    lifetimeParamStack_[0].insert("'static");
    
    // Initialize lifetime bounds
    lifetimeBounds_.push_back(std::unordered_map<std::string, std::unordered_set<std::string>>());
    // 'static outlives everything
    lifetimeBounds_[0]["'static"].insert("'static");
}

void LifetimeChecker::enterScope(ASTNode* scope) {
    (void)scope;
    lifetimeParamStack_.push_back(std::unordered_set<std::string>());
    activeReferences_.push_back(std::unordered_map<std::string, std::pair<TypePtr, SourceLocation>>());
    lifetimeBounds_.push_back(std::unordered_map<std::string, std::unordered_set<std::string>>());
}

void LifetimeChecker::exitScope() {
    // Don't pop the global scope (first entry) - keep at least one scope
    if (lifetimeParamStack_.size() > 1) {
        lifetimeParamStack_.pop_back();
    }
    if (activeReferences_.size() > 1) {
        activeReferences_.pop_back();
    }
    if (lifetimeBounds_.size() > 1) {
        lifetimeBounds_.pop_back();
    }
}

void LifetimeChecker::declareLifetimeParam(const std::string& name, const SourceLocation& loc) {
    (void)loc;
    if (!lifetimeParamStack_.empty()) {
        lifetimeParamStack_.back().insert(name);
    }
}

void LifetimeChecker::registerReference(const std::string& lifetime, TypePtr type, 
                                       const SourceLocation& loc) {
    if (!activeReferences_.empty() && !lifetime.empty() && lifetime != "'static") {
        activeReferences_.back()[lifetime] = {type, loc};
    }
}

bool LifetimeChecker::isValidLifetime(const std::string& lifetime) const {
    if (lifetime.empty()) return false;
    
    // 'static is always valid
    if (lifetime == "'static") return true;
    
    // Check if the lifetime is declared in any enclosing scope
    for (const auto& scope : lifetimeParamStack_) {
        if (scope.count(lifetime) > 0) {
            return true;
        }
    }
    
    return false;
}

bool LifetimeChecker::outlives(const std::string& lifetime1, const std::string& lifetime2) const {
    // 'static outlives everything
    if (lifetime1 == "'static") return true;
    
    // A lifetime outlives itself
    if (lifetime1 == lifetime2) return true;
    
    // Check lifetime bounds in all scopes
    for (const auto& scopeBounds : lifetimeBounds_) {
        auto it = scopeBounds.find(lifetime1);
        if (it != scopeBounds.end()) {
            if (it->second.count(lifetime2) > 0) {
                return true;
            }
        }
    }
    
    return false;
}

bool LifetimeChecker::validateReturnLifetime(TypePtr returnType, const SourceLocation& loc) {
    if (!returnType) return true;
    
    // Check if return type has a lifetime annotation
    if (returnType->hasLifetime()) {
        const std::string& returnLifetime = returnType->getLifetime();
        
        // Validate that the lifetime is declared
        if (!isValidLifetime(returnLifetime)) {
            reportUndeclaredLifetime(returnLifetime, loc);
            return false;
        }
        
        // Check if there's at least one active reference with a shorter lifetime
        // The return must not outlive any active reference's lifetime
        for (const auto& scopeRefs : activeReferences_) {
            for (const auto& [refLifetime, refInfo] : scopeRefs) {
                // If we have a reference with lifetime 'a and return with lifetime 'a,
                // we need to ensure 'a outlives the reference's lifetime
                // (or the return lifetime must be at least as long as the reference)
                if (refLifetime != "'static" && refLifetime != returnLifetime) {
                    // Return lifetime must outlive the reference's lifetime
                    if (!outlives(returnLifetime, refLifetime)) {
                        std::ostringstream msg;
                        msg << "cannot return reference with lifetime '" << returnLifetime
                            << "' that outlives borrowed content with lifetime '" << refLifetime << "'";
                        reportLifetimeError(msg.str(), loc);
                        return false;
                    }
                }
            }
        }
        
        return true;
    }
    
    // For function types, check the return type recursively
    if (returnType->kind == TypeKind::Function && returnType->returnType) {
        return validateReturnLifetime(returnType->returnType, loc);
    }
    
    // For compound types, check element types
    if (!returnType->typeArgs.empty()) {
        for (const auto& arg : returnType->typeArgs) {
            if (!validateReturnLifetime(arg, loc)) {
                return false;
            }
        }
    }
    if (returnType->elementType && !validateReturnLifetime(returnType->elementType, loc)) {
        return false;
    }
    
    return true;
}

bool LifetimeChecker::validateLifetimeAnnotation(const std::string& lifetime, 
                                                const SourceLocation& loc) {
    if (lifetime.empty() || lifetime == "'static") {
        return true;
    }
    
    if (!isValidLifetime(lifetime)) {
        reportUndeclaredLifetime(lifetime, loc);
        return false;
    }
    
    return true;
}

void LifetimeChecker::reportLifetimeError(const std::string& msg, const SourceLocation& loc) {
    diag_.report(DiagnosticLevel::Error, msg, loc);
}

void LifetimeChecker::reportLifetimeMismatch(const std::string& expected, 
                                            const std::string& actual, 
                                            const SourceLocation& loc) {
    std::ostringstream msg;
    msg << "lifetime mismatch: expected '" << expected << "' but found '" << actual << "'";
    diag_.report(DiagnosticLevel::Error, msg.str(), loc);
}

void LifetimeChecker::reportUndeclaredLifetime(const std::string& lifetime, 
                                               const SourceLocation& loc) {
    std::ostringstream msg;
    msg << "undeclared lifetime '" << lifetime << "'";
    diag_.report(DiagnosticLevel::Error, msg.str(), loc);
}

} // namespace nyx
