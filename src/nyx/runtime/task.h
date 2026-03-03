#pragma once
#include <memory>
#include <functional>
#include <variant>
#include "../interpreter/value.h"

namespace nyx {

// Forward declaration
class Task;

/// TaskStatus represents the current state of an async task
enum class TaskStatus {
    Pending,    // Task created but not yet started
    Running,    // Task is currently executing
    Suspended,  // Task is suspended (awaiting another future)
    Completed,  // Task completed successfully
    Failed,     // Task failed with an error
    Cancelled   // Task was cancelled
};

/// Task represents an async operation that can be executed
class Task {
public:
    using TaskFunction = std::function<ValuePtr()>;

    Task(std::string name, TaskFunction func);
    ~Task() = default;

    // Task control
    void run();
    void suspend();
    void resume();
    void cancel();

    // Status queries
    TaskStatus getStatus() const { return status_; }
    bool isCompleted() const { return status_ == TaskStatus::Completed; }
    bool isFailed() const { return status_ == TaskStatus::Failed; }
    bool isPending() const { return status_ == TaskStatus::Pending; }
    bool isSuspended() const { return status_ == TaskStatus::Suspended; }

    // Result access
    const ValuePtr& getResult() const { return result_; }
    ValuePtr& getResult() { return result_; }
    const std::string& getError() const { return error_; }

    // Task identification
    const std::string& getName() const { return name_; }
    uint64_t getId() const { return id_; }

private:
    uint64_t id_;
    std::string name_;
    TaskFunction function_;
    TaskStatus status_;
    ValuePtr result_;
    std::string error_;

    static uint64_t nextId_;
};

/// TaskId represents a reference to a running task
using TaskId = uint64_t;

} // namespace nyx
