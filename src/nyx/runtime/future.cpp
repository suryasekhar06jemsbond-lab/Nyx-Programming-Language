#include "future.h"
#include "../interpreter/value.h"
#include <stdexcept>

namespace nyx {

Future::Future() : state_(FutureState::Pending), value_(Value::makeNil()) {}

Future::Future(ValuePtr value) 
    : state_(FutureState::Ready), value_(std::move(value)) {}

void Future::resolve(ValuePtr value) {
    value_ = std::move(value);
    state_ = FutureState::Ready;
}

void Future::fail(std::string error) {
    error_ = std::move(error);
    state_ = FutureState::Error;
}

ValuePtr Future::await() {
    // For now, we use a simple polling approach
    // In a more sophisticated implementation, this would use threads or callbacks
    // If the future is not ready, return the current value and let caller try again later
    if (state_ == FutureState::Pending) {
        return value_;  // Return current value, not ready yet
    }

    if (state_ == FutureState::Error) {
        // Throw an exception to properly propagate the error
        throw std::runtime_error("Future error: " + error_);
    }

    return value_;
}

} // namespace nyx
