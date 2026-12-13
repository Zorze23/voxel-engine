#pragma once
// Fixed-size worker pool. Terrain generation and meshing jobs run here so the
// render thread never stalls while new chunks stream in.
#include <algorithm>
#include <condition_variable>
#include <cstddef>
#include <functional>
#include <mutex>
#include <queue>
#include <thread>
#include <vector>

namespace vox {

class ThreadPool {
public:
    // 0 = pick automatically (hardware threads - 1, at least 1).
    explicit ThreadPool(size_t threads = 0) {
        if (threads == 0) {
            const size_t hw = std::thread::hardware_concurrency();
            threads = hw > 1 ? hw - 1 : 1;
        }
        workers_.reserve(threads);
        for (size_t i = 0; i < threads; ++i) workers_.emplace_back([this] { workerLoop(); });
    }

    ~ThreadPool() {
        {
            std::lock_guard<std::mutex> lock(mutex_);
            stop_ = true;
            std::queue<std::function<void()>>().swap(queue_); // drop unstarted jobs
        }
        cv_.notify_all();
        for (auto& t : workers_) t.join();
    }

    ThreadPool(const ThreadPool&) = delete;
    ThreadPool& operator=(const ThreadPool&) = delete;

    void submit(std::function<void()> job) {
        {
            std::lock_guard<std::mutex> lock(mutex_);
            queue_.push(std::move(job));
        }
        cv_.notify_one();
    }

    // Blocks until the queue is empty and no job is running.
    void waitIdle() {
        std::unique_lock<std::mutex> lock(mutex_);
        idleCv_.wait(lock, [this] { return queue_.empty() && active_ == 0; });
    }

    size_t size() const { return workers_.size(); }

    size_t pending() {
        std::lock_guard<std::mutex> lock(mutex_);
        return queue_.size() + active_;
    }

private:
    void workerLoop() {
        for (;;) {
            std::function<void()> job;
            {
                std::unique_lock<std::mutex> lock(mutex_);
                cv_.wait(lock, [this] { return stop_ || !queue_.empty(); });
                if (stop_ && queue_.empty()) return;
                job = std::move(queue_.front());
                queue_.pop();
                ++active_;
            }
            job();
            {
                std::lock_guard<std::mutex> lock(mutex_);
                --active_;
                if (queue_.empty() && active_ == 0) idleCv_.notify_all();
            }
        }
    }

    std::vector<std::thread> workers_;
    std::queue<std::function<void()>> queue_;
    std::mutex mutex_;
    std::condition_variable cv_, idleCv_;
    size_t active_ = 0;
    bool stop_ = false;
};

} // namespace vox
