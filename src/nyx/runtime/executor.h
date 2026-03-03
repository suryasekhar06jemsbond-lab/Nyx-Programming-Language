#pragma once
#include <memory>
#include <vector>
#include <queue>
#include <unordered_map>
#include <functional>
#include <mutex>
#include "task.h"
#include "future.h"

namespace nyx {

/// Executor manages the execution of async tasks using a simple event loop
class Executor {
public:
    Executor();
    ~Executor() = default;

    // Task management
    TaskId spawn(Task::TaskFunction func, std::string name = "anonymous");
    void spawnTask(std::shared_ptr<Task> task);
    
    // Execution control
    void run();           // Run the event loop until all tasks complete
    void runOnce();       // Process one task
    void tick();          // Process a single ready task
    void stop();          // Stop the event loop

    // Status
    bool isRunning() const { return running_; }
    size_t getPendingCount() const { return readyQueue_.size() + suspendedTasks_.size(); }
    size_t getActiveCount() const { return activeTasks_.size(); }

    // Future management
    FuturePtr createFuture();
    void resolveFuture(FuturePtr future, ValuePtr value);

    // Main entry point - run all pending tasks
    void processAll();

private:
    bool running_;
    uint64_t nextTaskId_;
    mutable std::mutex mutex_;  // Protects all task queues

    // Task queues
    std::queue<std::shared_ptr<Task>> readyQueue_;
    std::vector<std::shared_ptr<Task>> activeTasks_;
    std::unordered_map<TaskId, std::shared_ptr<Task>> suspendedTasks_;
    std::unordered_map<TaskId, std::shared_ptr<Task>> allTasks_;

    // Futures waiting for resolution
    std::queue<FuturePtr> pendingFutures_;
};

/// Global executor instance
Executor& getGlobalExecutor();

} // namespace nyx
