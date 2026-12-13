#pragma once
// Job system used for terrain generation and meshing.
//
// Desktop: a fixed-size pool of worker threads, so the render thread never
// stalls while new chunks stream in.
//
// Web (Emscripten without pthreads): browsers can't block on threads without
// special server headers, so jobs are queued and run on the main thread in
// time-sliced batches via pump(), a few milliseconds per frame.
#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <functional>
#include <mutex>
#include <queue>
#include <thread>
#include <vector>

#if defined(__EMSCRIPTEN__) && !defined(__EMSCRIPTEN_PTHREADS__)
#define VOX_SINGLE_THREADED 1
#endif

namespace vox {

class ThreadPool {
public:
    // 0 = pick automatically (hardware threads - 1, at least 1).
    explicit ThreadPool(size_t threads = 0) {
#ifndef VOX_SINGLE_THREADED
        if (threads == 0) {
            const size_t hw = std::thread::hardware_concurrency();
            threads = hw > 1 ? hw - 1 : 1;
        }
        workers_.reserve(threads);
        for (size_t i = 0; i < threads; ++i) workers_.emplace_back([this] { workerLoop(); });
#else
        (void)threads;
#endif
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

    // Single-threaded mode: run queued jobs on the calling thread for up to
    // budgetMs milliseconds. Threaded mode: no-op (workers already run them).
    void pump(double budgetMs) {
#ifdef VOX_SINGLE_THREADED
        using Clock = std::chrono::steady_clock;
        const auto deadline = Clock::now() + std::chrono::duration<double, std::milli>(budgetMs);
        while (!queue_.empty() && Clock::now() < deadline) runOne();
#else
        (void)budgetMs;
#endif
    }

    // Blocks until the queue is empty and no job is running.
    void waitIdle() {
#ifdef VOX_SINGLE_THREADED
        while (!queue_.empty()) runOne();
#else
        std::unique_lock<std::mutex> lock(mutex_);
        idleCv_.wait(lock, [this] { return queue_.empty() && active_ == 0; });
#endif
    }

    size_t size() const { return workers_.size(); }

    size_t pending() {
        std::lock_guard<std::mutex> lock(mutex_);
        return queue_.size() + active_;
    }

private:
#ifdef VOX_SINGLE_THREADED
    void runOne() {
        std::function<void()> job = std::move(queue_.front());
        queue_.pop();
        job();
    }
#endif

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
