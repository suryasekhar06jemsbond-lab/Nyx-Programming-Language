#pragma once
#include "../ast/ast.h"
#include "../types/type.h"
#include "../common/diagnostic_engine.h"
#include <string>
#include <vector>
#include <unordered_map>
#include <unordered_set>
#include <memory>

namespace nyx {

/// Classification of ownership kinds for values
enum class OwnershipKind {
    Owned,      // Unique owner, can move
    Borrowed,   // Non-owning reference
    Shared,     // Reference-counted (Arc<T>)
    Mutable,    // Mutable access
};

/// Represents an active borrow in the current scope
struct Borrow {
    std::string variableName;  // The variable being borrowed
    bool isMutable;            // Whether this is a mutable borrow
    bool isImmutable;          // Whether this is an immutable borrow
    SourceLocation borrowLoc;  // Where the borrow occurs
    SourceLocation valueLoc;   // Location of the borrowed value
    
    Borrow(std::string name, bool mutableBorrow, SourceLocation loc, SourceLocation valLoc)
        : variableName(std::move(name)), 
          isMutable(mutableBorrow), 
          isImmutable(!mutableBorrow),
          borrowLoc(loc),
          valueLoc(valLoc) {}
};

/// BorrowChecker: Validates ownership and borrowing rules
/// 
/// Rules implemented:
/// 1. At any point: either zero+ immutable references OR exactly one mutable reference (never both)
/// 2. A reference must not outlive its referent
/// 3. Mutable reference provides exclusive access (no other references while &mut exists)
/// 4. Cannot use a value after it has been moved
class BorrowChecker {
public:
    explicit BorrowChecker(DiagnosticEngine& diag);
    
    // Scope management
    void enterScope(ASTNode* scope);
    void exitScope();
    
    // Ownership tracking
    void declareVariable(const std::string& name, TypePtr type, bool isMutable, const SourceLocation& loc);
    void markAsMoved(const std::string& name, const SourceLocation& loc);
    bool isMoved(const std::string& name) const;
    bool isBorrowed(const std::string& name) const;
    
    // Borrow validation
    bool validateBorrow(const std::string& name, bool isMutable, 
                        const SourceLocation& borrowLoc, const SourceLocation& valueLoc);
    bool validateMutableBorrow(const std::string& name, const SourceLocation& loc);
    bool validateImmutableBorrow(const std::string& name, const SourceLocation& loc);
    
    // Check if a variable can be used in the current scope
    bool canUseVariable(const std::string& name, const SourceLocation& useLoc);
    
    // Get ownership kind for a variable
    OwnershipKind getOwnership(const std::string& name) const;
    
    // Get diagnostic engine
    DiagnosticEngine& getDiagnostics() { return diag_; }

private:
    DiagnosticEngine& diag_;
    
    // Variables in scope: name -> {type, isMutable, isMoved, declaration location}
    struct VariableInfo {
        TypePtr type;
        bool isMutable;
        bool isMoved;
        SourceLocation declLoc;
    };
    std::vector<std::unordered_map<std::string, VariableInfo>> variableStack_;
    
    // Active borrows in each scope
    std::vector<std::vector<Borrow>> borrowStack_;
    
    // Error reporting
    void reportBorrowError(const std::string& msg, const SourceLocation& loc);
    void reportUseAfterMove(const std::string& name, const SourceLocation& loc);
    void reportMutableWhileImmutableBorrowed(const std::string& name, const SourceLocation& loc);
    void reportImmutableWhileMutableBorrowed(const std::string& name, const SourceLocation& loc);
    
    // Helper: find a variable in enclosing scopes
    std::pair<std::string, VariableInfo*> findVariable(const std::string& name);
    
    // Helper: check if there are any active borrows on a variable
    bool hasActiveBorrows(const std::string& name) const;
    
    // Helper: check if there's a mutable borrow
    bool hasMutableBorrow(const std::string& name) const;
    
    // Helper: check if there are immutable borrows
    bool hasImmutableBorrow(const std::string& name) const;
};

} // namespace nyx
