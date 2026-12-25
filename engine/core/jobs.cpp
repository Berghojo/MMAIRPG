#include "engine/core/jobs.hpp"

#include <algorithm>

namespace mm {

JobSystem::JobSystem(unsigned workers) {
    if (workers == 0) workers = std::max(1u, std::thread::hardware_concurrency() - 1);
    for (unsigned i = 0; i < workers; ++i) threads_.emplace_back([this] { workerLoop(); });
}

JobSystem::~JobSystem() {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        stop_ = true;
    }
    cv_.notify_all();
    for (std::thread& t : threads_) t.join();
}

void JobSystem::run(Counter& counter, Job job) {
    counter.pending.fetch_add(1, std::memory_order_relaxed);
    {
        std::lock_guard<std::mutex> lock(mutex_);
        queue_.push_back({std::move(job), &counter});
    }
    cv_.notify_one();
}

void JobSystem::runBackground(Counter& counter, Job job) {
    counter.pending.fetch_add(1, std::memory_order_relaxed);
    {
        std::lock_guard<std::mutex> lock(mutex_);
        background_.push_back({std::move(job), &counter});
    }
    cv_.notify_one();
}

bool JobSystem::runOne() {
    Item item;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (queue_.empty()) return false;
        item = std::move(queue_.front());
        queue_.pop_front();
    }
    item.job();
    item.counter->pending.fetch_sub(1, std::memory_order_acq_rel);
    return true;
}

void JobSystem::wait(Counter& counter) {
    while (!counter.done())
        if (!runOne()) std::this_thread::yield();
}

void JobSystem::workerLoop() {
    for (;;) {
        Item item;
        {
            std::unique_lock<std::mutex> lock(mutex_);
            cv_.wait(lock, [this] { return stop_ || !queue_.empty() || !background_.empty(); });
            if (queue_.empty() && background_.empty()) return;
            std::deque<Item>& source = queue_.empty() ? background_ : queue_;
            item = std::move(source.front());
            source.pop_front();
        }
        item.job();
        item.counter->pending.fetch_sub(1, std::memory_order_acq_rel);
    }
}

void JobSystem::parallelFor(int count, int grain, const std::function<void(int, int)>& fn) {
    if (count <= 0) return;
    grain = std::max(1, grain);
    if (count <= grain) {
        fn(0, count);
        return;
    }
    Counter c;
    const int chunks = (count + grain - 1) / grain;
    c.pending.fetch_add(chunks, std::memory_order_relaxed);
    {
        std::lock_guard<std::mutex> lock(mutex_);
        for (int b = 0; b < count; b += grain) {
            const int e = std::min(count, b + grain);
            queue_.push_back({[&fn, b, e] { fn(b, e); }, &c});
        }
    }
    cv_.notify_all();
    wait(c);
}

}  // namespace mm
