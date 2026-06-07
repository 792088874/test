#include "thread_pool.h"
#include <spdlog/spdlog.h>

ThreadPool::ThreadPool(size_t thread_count)
    : task_queue_(4096)
    , running_(true)
{
    if (thread_count == 0) thread_count = 1;
    threads_.reserve(thread_count);
    for (size_t i = 0; i < thread_count; ++i) {
        threads_.emplace_back(&ThreadPool::worker_loop, this, i);
    }
}

ThreadPool::~ThreadPool() {
    stop();
}

void ThreadPool::enqueue(Task task) {
    if (!running_) return;
    if (!task_queue_.push(std::move(task))) {
        spdlog::warn("ThreadPool: task queue full, dropping task");
    }
}

void ThreadPool::start() {
    running_ = true;
}

void ThreadPool::stop() {
    running_ = false;
    task_queue_.stop();
    for (auto& t : threads_) {
        if (t.joinable()) t.join();
    }
}

size_t ThreadPool::pending() const {
    return task_queue_.size();
}

void ThreadPool::worker_loop(size_t index) {
    spdlog::debug("ThreadPool worker {} started", index);
    while (running_) {
        auto task = task_queue_.try_pop_for(std::chrono::milliseconds(100));
        if (task) {
            try {
                (*task)();
            } catch (const std::exception& e) {
                spdlog::error("ThreadPool worker {} exception: {}", index, e.what());
            }
        }
    }
    spdlog::debug("ThreadPool worker {} stopped", index);
}
