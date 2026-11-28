#include "fim/scheduler.h"

namespace fim {

Scheduler::~Scheduler() {
    stop();
}

void Scheduler::start(std::chrono::seconds interval,
                      std::function<void()> task) {
    if (running_) return;
    stopRequested_ = false;
    running_ = true;
    worker_ = std::thread([this, interval, task = std::move(task)] {
        std::unique_lock<std::mutex> lock(mutex_);
        while (!stopRequested_) {
            // Wait for the interval, waking early if stop() is requested.
            if (cv_.wait_for(lock, interval, [&] { return stopRequested_; })) {
                break; // stop was requested during the wait
            }
            lock.unlock();
            task();
            lock.lock();
        }
        running_ = false;
    });
}

void Scheduler::stop() {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        stopRequested_ = true;
    }
    cv_.notify_all();
    if (worker_.joinable()) {
        worker_.join();
    }
}

} // namespace fim
