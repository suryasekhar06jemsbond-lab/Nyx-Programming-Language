#include "executor.h"
#include "../interpreter/value.h"

namespace nyx {

Executor::Executor() : running_(false), nextTaskId_(0) {}

TaskId Executor::spawn(Task::TaskFunction func, std::string name) {
    auto task = std::make_shared<Task>(std::move(name), std::move(func));
    TaskId id = task->getId();
    
    std::lock_guard<std::mutex> lock(mutex_);
    allTasks_[id] = task;
    readyQueue_.push(task);
    return id;
}

void Executor::spawnTask(std::shared_ptr<Task> task) {
    TaskId id = task->getId();
    
    std::lock_guard<std::mutex> lock(mutex_);
    allTasks_[id] = task;
    readyQueue_.push(task);
}

void Executor::run() {
    running_ = true;
    while (running_) {
        std::shared_ptr<Task> task;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            if (readyQueue_.empty()) {
                break;
            }
            task = readyQueue_.front();
            readyQueue_.pop();
        }
        
        activeTasks_.push_back(task);
        task->run();
        activeTasks_.pop_back();

        // Check if task completed or failed
        std::lock_guard<std::mutex> lock(mutex_);
        if (task->isCompleted()) {
            // Task completed successfully - remove from tracking
            allTasks_.erase(task->getId());
        } else if (task->isFailed()) {
            // Task failed - could handle error here
            allTasks_.erase(task->getId());
        } else if (task->isSuspended()) {
            // Task is suspended - save for later
            suspendedTasks_[task->getId()] = task;
        } else {
            // Task is still runnable - re-queue it for continued execution
            readyQueue_.push(task);
        }
    }
    running_ = false;
}

void Executor::runOnce() {
    std::shared_ptr<Task> task;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (readyQueue_.empty()) {
            return;
        }
        task = readyQueue_.front();
        readyQueue_.pop();
    }
    
    activeTasks_.push_back(task);
    task->run();
    activeTasks_.pop_back();

    std::lock_guard<std::mutex> lock(mutex_);
    if (task->isCompleted()) {
        allTasks_.erase(task->getId());
    } else if (task->isFailed()) {
        allTasks_.erase(task->getId());
    } else if (task->isSuspended()) {
        suspendedTasks_[task->getId()] = task;
    } else {
        readyQueue_.push(task);
    }
}

void Executor::tick() {
    std::shared_ptr<Task> task;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (readyQueue_.empty()) {
            return;
        }
        task = readyQueue_.front();
        readyQueue_.pop();
    }

    activeTasks_.push_back(task);
    task->run();
    activeTasks_.pop_back();

    std::lock_guard<std::mutex> lock(mutex_);
    // Check if task completed or failed
    if (task->isCompleted()) {
        // Task completed successfully - remove from tracking
        allTasks_.erase(task->getId());
    } else if (task->isFailed()) {
        // Task failed - could handle error here
        allTasks_.erase(task->getId());
    } else if (task->isSuspended()) {
        // Task is suspended - save for later
        suspendedTasks_[task->getId()] = task;
    } else {
        // Task is still runnable - re-queue it for continued execution
        readyQueue_.push(task);
    }
}

void Executor::stop() {
    std::lock_guard<std::mutex> lock(mutex_);
    running_ = false;
}

void Executor::processAll() {
    run();
}

FuturePtr Executor::createFuture() {
    return std::make_shared<Future>();
}

void Executor::resolveFuture(FuturePtr future, ValuePtr value) {
    future->resolve(std::move(value));
}

// Global executor instance
Executor& getGlobalExecutor() {
    static Executor instance;
    return instance;
}

} // namespace nyx
