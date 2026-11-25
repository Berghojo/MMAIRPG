#pragma once
#include <atomic>
#include <condition_variable>
#include <deque>
#include <functional>
#include <mutex>
#include <thread>
#include <vector>

namespace mm {

/**
 * Small job system: a fixed pool of worker threads and a shared queue.
 * Waiting threads help executing jobs instead of sleeping, so nested parallelism never deadlocks.
 */
class JobSystem {
public:
    using Job = std::function<void()>;
    struct Counter {
        std::atomic<int> pending{0};
        bool done() const { return pending.load(std::memory_order_acquire) == 0; }
    };

    explicit JobSystem(unsigned workers = 0);
    ~JobSystem();
    JobSystem(const JobSystem&) = delete;
    JobSystem& operator=(const JobSystem&) = delete;

    void run(Counter& counter, Job job);
    void runBackground(Counter& counter, Job job);
    /** Blocks until the counter reaches zero; the caller executes queued jobs meanwhile. */
    void wait(Counter& counter);
    /** Splits [0, count) into chunks of `grain` and runs fn(begin, end) in parallel; blocks. */
    void parallelFor(int count, int grain, const std::function<void(int, int)>& fn);
    unsigned workerCount() const { return unsigned(threads_.size()); }

private:
    bool runOne();
    void workerLoop();

    struct Item {
        Job job;
        Counter* counter;
    };
    std::vector<std::thread> threads_;
    std::deque<Item> queue_;
    std::deque<Item> background_;
    std::mutex mutex_;
    std::condition_variable cv_;
    bool stop_ = false;
};

}  // namespace mm
