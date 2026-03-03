#include "environment.h"

namespace nyx {

Environment::Environment()
    : parent_(nullptr) {}

Environment::Environment(std::shared_ptr<Environment> parent)
    : parent_(std::move(parent)) {}

void Environment::define(const std::string& name, ValuePtr value, bool isMutable) {
    variables_[name] = Variable{std::move(value), isMutable};
}

ValuePtr Environment::get(const std::string& name) const {
    auto it = variables_.find(name);
    if (it != variables_.end()) {
        return it->second.value;
    }
    if (parent_) {
        return parent_->get(name);
    }
    throw std::runtime_error("Undefined variable '" + name + "'");
}

void Environment::set(const std::string& name, ValuePtr value) {
    auto it = variables_.find(name);
    if (it != variables_.end()) {
        if (!it->second.isMutable) {
            throw std::runtime_error("Cannot assign to immutable variable '" + name + "'");
        }
        it->second.value = std::move(value);
        return;
    }
    if (parent_) {
        parent_->set(name, std::move(value));
        return;
    }
    throw std::runtime_error("Undefined variable '" + name + "'");
}

bool Environment::has(const std::string& name) const {
    if (variables_.find(name) != variables_.end()) {
        return true;
    }
    if (parent_) {
        return parent_->has(name);
    }
    return false;
}

} // namespace nyx
