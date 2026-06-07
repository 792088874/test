#pragma once
#include <vector>
#include <thread>
#include <functional>
#include <atomic>
#include "data_queue.h"

class ThreadPool {
public:
    using Task = std::function<void()>;

    explicit ThreadPool(size_t thread_count = std::thread::hardware_concurrency());
    ~ThreadPool();

    ThreadPool(const ThreadPool&) = delete;
    ThreadPool& operator=(const ThreadPool&) = delete;

    void enqueue(Task task);
    void start();
    void stop();
    size_t pending() const;
    size_t thread_count() const { return threads_.size(); }

private:
    void worker_loop(size_t index);

    std::vector<std::thread> threads_;
    DataQueue<Task> task_queue_;
    std::atomic<bool> running_{false};
};
