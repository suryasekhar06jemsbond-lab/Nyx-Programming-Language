#pragma once
#include <memory>
#include <functional>
#include <variant>
#include "../interpreter/value.h"

namespace nyx {

// Forward declaration
class Task;

/// FutureState represents the state of a Future
enum class FutureState {
    Pending,    // Future created but not yet resolved
    Ready,      // Future has a value
    Error       // Future has an error
};

/// Future represents a value that will be available in the future
/// Used for awaiting async operations
class Future {
public:
    Future();
    explicit Future(ValuePtr value);
    ~Future() = default;

    // State queries
    FutureState getState() const { return state_; }
    bool isReady() const { return state_ == FutureState::Ready; }
    bool isPending() const { return state_ == FutureState::Pending; }
    bool hasError() const { return state_ == FutureState::Error; }

    // Value access
    const ValuePtr& getValue() const { return value_; }
    ValuePtr& getValue() { return value_; }
    const std::string& getError() const { return error_; }

    // Resolution
    void resolve(ValuePtr value);
    void fail(std::string error);

    // Await support - block until ready and return the value
    ValuePtr await();

private:
    FutureState state_;
    ValuePtr value_;
    std::string error_;
};

/// Shared pointer to a Future
using FuturePtr = std::shared_ptr<Future>;

} // namespace nyx
