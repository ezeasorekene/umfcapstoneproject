#pragma once

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <functional>
#include <mutex>
#include <thread>

namespace fim {

/// Periodic background scan runner (FR4).
///
/// Runs a callback every `interval` on a dedicated worker thread. The
/// destructor stops and joins the thread (RAII), so the Scheduler can be
/// created and destroyed safely at any point in the program.
class Scheduler {
public:
    Scheduler() = default;
    ~Scheduler();

    Scheduler(const Scheduler&) = delete;
    Scheduler& operator=(const Scheduler&) = delete;

    /// Starts the periodic run; a no-op if already running.
    void start(std::chrono::seconds interval, std::function<void()> task);

    /// Stops the periodic run and joins the worker thread.
    void stop();

    bool running() const { return running_; }

private:
    std::thread worker_;
    std::mutex mutex_;
    std::condition_variable cv_;
    bool stopRequested_ = false;
    std::atomic<bool> running_{false};
};

} // namespace fim
