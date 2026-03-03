#include "task.h"
#include "../interpreter/value.h"

namespace nyx {

uint64_t Task::nextId_ = 0;

Task::Task(std::string name, TaskFunction func)
    : id_(nextId_++), name_(std::move(name)), function_(std::move(func)),
      status_(TaskStatus::Pending), result_(Value::makeNil()) {}

void Task::run() {
    if (status_ != TaskStatus::Pending && status_ != TaskStatus::Suspended) {
        return; // Can't run task that's already completed or failed
    }

    status_ = TaskStatus::Running;
    try {
        result_ = function_();
        status_ = TaskStatus::Completed;
    } catch (const std::exception& e) {
        error_ = e.what();
        status_ = TaskStatus::Failed;
    } catch (...) {
        error_ = "Unknown error";
        status_ = TaskStatus::Failed;
    }
}

void Task::suspend() {
    if (status_ == TaskStatus::Running) {
        status_ = TaskStatus::Suspended;
    }
}

void Task::resume() {
    if (status_ == TaskStatus::Suspended) {
        status_ = TaskStatus::Pending;
        try {
            run();
        } catch (const std::exception& e) {
            error_ = e.what();
            status_ = TaskStatus::Failed;
        } catch (...) {
            error_ = "Unknown error";
            status_ = TaskStatus::Failed;
        }
    }
}

void Task::cancel() {
    if (status_ == TaskStatus::Pending || status_ == TaskStatus::Running ||
        status_ == TaskStatus::Suspended) {
        status_ = TaskStatus::Cancelled;
    }
}

} // namespace nyx
