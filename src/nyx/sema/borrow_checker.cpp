#include "borrow_checker.h"
#include <sstream>

namespace nyx {

BorrowChecker::BorrowChecker(DiagnosticEngine& diag) : diag_(diag) {
    // Initialize global scope
    variableStack_.push_back(std::unordered_map<std::string, VariableInfo>());
    borrowStack_.push_back(std::vector<Borrow>());
}

void BorrowChecker::enterScope(ASTNode* scope) {
    (void)scope;
    variableStack_.push_back(std::unordered_map<std::string, VariableInfo>());
    borrowStack_.push_back(std::vector<Borrow>());
}

void BorrowChecker::exitScope() {
    // Pop scope and validate that all borrows are resolved
    if (variableStack_.size() > 1) {
        // Check for outstanding borrows that outlive their scope
        const auto& borrows = borrowStack_.back();
        for (const auto& borrow : borrows) {
            (void)borrow;
            // In a real implementation, we'd warn about borrows that outlive scope
            // For now, we just pop the scope
        }
        borrowStack_.pop_back();
        variableStack_.pop_back();
    }
}

void BorrowChecker::declareVariable(const std::string& name, TypePtr type, 
                                    bool isMutable, const SourceLocation& loc) {
    if (!variableStack_.empty()) {
        VariableInfo info;
        info.type = type;
        info.isMutable = isMutable;
        info.isMoved = false;
        info.declLoc = loc;
        variableStack_.back()[name] = info;
    }
}

void BorrowChecker::markAsMoved(const std::string& name, const SourceLocation& loc) {
    (void)loc;
    auto [scopeKey, varInfo] = findVariable(name);
    (void)scopeKey;
    if (varInfo) {
        varInfo->isMoved = true;
    }
}

bool BorrowChecker::isMoved(const std::string& name) const {
    // Search from innermost to outermost scope
    for (auto it = variableStack_.rbegin(); it != variableStack_.rend(); ++it) {
        auto varIt = it->find(name);
        if (varIt != it->end()) {
            return varIt->second.isMoved;
        }
    }
    return false;
}

bool BorrowChecker::isBorrowed(const std::string& name) const {
    return hasActiveBorrows(name);
}

bool BorrowChecker::validateBorrow(const std::string& name, bool isMutable,
                                   const SourceLocation& borrowLoc, const SourceLocation& valueLoc) {
    (void)valueLoc;
    // First check if the variable is moved
    if (isMoved(name)) {
        reportUseAfterMove(name, borrowLoc);
        return false;
    }
    
    if (isMutable) {
        return validateMutableBorrow(name, borrowLoc);
    } else {
        return validateImmutableBorrow(name, borrowLoc);
    }
}

bool BorrowChecker::validateMutableBorrow(const std::string& name, const SourceLocation& loc) {
    // Rule: Cannot have mutable borrow if there are any existing borrows
    if (hasImmutableBorrow(name)) {
        reportMutableWhileImmutableBorrowed(name, loc);
        return false;
    }
    
    if (hasMutableBorrow(name)) {
        reportBorrowError("cannot borrow mutably more than once", loc);
        return false;
    }
    
    // Add the mutable borrow
    if (!borrowStack_.empty()) {
        borrowStack_.back().emplace_back(name, true, loc, SourceLocation());
    }
    
    return true;
}

bool BorrowChecker::validateImmutableBorrow(const std::string& name, const SourceLocation& loc) {
    // Rule: Cannot have immutable borrow if there's a mutable borrow
    if (hasMutableBorrow(name)) {
        reportImmutableWhileMutableBorrowed(name, loc);
        return false;
    }
    
    // Add the immutable borrow
    if (!borrowStack_.empty()) {
        borrowStack_.back().emplace_back(name, false, loc, SourceLocation());
    }
    
    return true;
}

bool BorrowChecker::canUseVariable(const std::string& name, const SourceLocation& useLoc) {
    // Check if moved
    if (isMoved(name)) {
        reportUseAfterMove(name, useLoc);
        return false;
    }
    
    // Check if borrowed mutably (can't use while mutably borrowed)
    if (hasMutableBorrow(name)) {
        std::ostringstream msg;
        msg << "cannot use '" << name << "' while it is mutably borrowed";
        reportBorrowError(msg.str(), useLoc);
        return false;
    }
    
    return true;
}

OwnershipKind BorrowChecker::getOwnership(const std::string& name) const {
    for (auto it = variableStack_.rbegin(); it != variableStack_.rend(); ++it) {
        auto varIt = it->find(name);
        if (varIt != it->end()) {
            if (hasMutableBorrow(name)) {
                return OwnershipKind::Mutable;
            }
            if (hasImmutableBorrow(name)) {
                return OwnershipKind::Borrowed;
            }
            return varIt->second.isMutable ? OwnershipKind::Mutable : OwnershipKind::Owned;
        }
    }
    return OwnershipKind::Owned;
}

std::pair<std::string, BorrowChecker::VariableInfo*> 
BorrowChecker::findVariable(const std::string& name) {
    for (auto it = variableStack_.rbegin(); it != variableStack_.rend(); ++it) {
        auto varIt = it->find(name);
        if (varIt != it->end()) {
            return {"", &varIt->second};
        }
    }
    return {"", nullptr};
}

bool BorrowChecker::hasActiveBorrows(const std::string& name) const {
    for (const auto& scope : borrowStack_) {
        for (const auto& borrow : scope) {
            if (borrow.variableName == name) {
                return true;
            }
        }
    }
    return false;
}

bool BorrowChecker::hasMutableBorrow(const std::string& name) const {
    for (const auto& scope : borrowStack_) {
        for (const auto& borrow : scope) {
            if (borrow.variableName == name && borrow.isMutable) {
                return true;
            }
        }
    }
    return false;
}

bool BorrowChecker::hasImmutableBorrow(const std::string& name) const {
    for (const auto& scope : borrowStack_) {
        for (const auto& borrow : scope) {
            if (borrow.variableName == name && borrow.isImmutable) {
                return true;
            }
        }
    }
    return false;
}

void BorrowChecker::reportBorrowError(const std::string& msg, const SourceLocation& loc) {
    diag_.report(DiagnosticLevel::Error, msg, loc);
}

void BorrowChecker::reportUseAfterMove(const std::string& name, const SourceLocation& loc) {
    std::ostringstream msg;
    msg << "use of moved value: '" << name << "'";
    diag_.report(DiagnosticLevel::Error, msg.str(), loc);
}

void BorrowChecker::reportMutableWhileImmutableBorrowed(const std::string& name, 
                                                         const SourceLocation& loc) {
    std::ostringstream msg;
    msg << "cannot borrow '" << name << "' as mutable while immutable borrow exists";
    diag_.report(DiagnosticLevel::Error, msg.str(), loc);
}

void BorrowChecker::reportImmutableWhileMutableBorrowed(const std::string& name, 
                                                         const SourceLocation& loc) {
    std::ostringstream msg;
    msg << "cannot borrow '" << name << "' as immutable while mutable borrow exists";
    diag_.report(DiagnosticLevel::Error, msg.str(), loc);
}

} // namespace nyx
