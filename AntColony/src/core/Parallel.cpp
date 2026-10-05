#include "core/Parallel.h"

#include <algorithm>
#include <atomic>
#include <condition_variable>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>

#include <windows.h>

namespace ant::parallel {

namespace {

thread_local bool t_inWork = false;

class Pool {
public:
    explicit Pool(int workers) {
        for (int k = 0; k < workers; k++) threads_.emplace_back([this] { loop(); });
    }
    ~Pool() {
        {
            std::lock_guard lk(m_);
            quit_.store(true);
        }
        cv_.notify_all();
        for (auto& t : threads_) t.join();
    }
    int size() const { return int(threads_.size()) + 1; }

    void run(int count, const std::function<void(int)>& fn) {
        {
            std::lock_guard lk(m_);
            // (order matters: a worker still finishing the previous job may take items as soon as
            // next_ is reset, so the function, count and pending count must be in place first)
            fn_.store(&fn);
            count_.store(count);
            pending_.store(count);
            next_.store(0);
            generation_.fetch_add(1);
        }
        cv_.notify_all();
        work();   // the caller helps
        // wait for the items other threads picked up
        std::unique_lock lk(m_);
        doneCv_.wait(lk, [this] { return pending_.load() == 0; });
        fn_.store(nullptr);
    }

private:
    void work() {
        t_inWork = true;
        for (;;) {
            const int k = next_.fetch_add(1);
            if (k >= count_.load()) break;
            (*fn_.load())(k);
            if (pending_.fetch_sub(1) == 1) {
                std::lock_guard lk(m_);
                doneCv_.notify_all();
            }
        }
        t_inWork = false;
    }
    void loop() {
        uint64_t seen = 0;
        for (;;) {
            // spin briefly before sleeping: waking a sleeping thread costs tens of microseconds,
            // about as much as one parallel loop of the simulation
            for (int spin = 0; spin < 4000 && generation_.load() == seen && !quit_.load(); spin++) YieldProcessor();
            {
                std::unique_lock lk(m_);
                cv_.wait(lk, [&] { return quit_.load() || generation_.load() != seen; });
                if (quit_.load()) return;
                seen = generation_.load();
                if (!fn_.load()) continue;
            }
            work();
        }
    }

    std::vector<std::thread> threads_;
    std::mutex m_;
    std::condition_variable cv_, doneCv_;
    std::atomic<const std::function<void(int)>*> fn_{nullptr};
    std::atomic<int> count_{0};   // read by workers outside the lock
    std::atomic<int> next_{0}, pending_{0};
    std::atomic<uint64_t> generation_{0};
    std::atomic<bool> quit_{false};
};

std::mutex g_poolMutex;
std::unique_ptr<Pool> g_pool;
int g_threads = 0;   // 0 = default

int defaultThreads() { return std::clamp(int(std::thread::hardware_concurrency()), 1, 12); }

} // namespace

int threads() { return g_threads > 0 ? g_threads : defaultThreads(); }

void setThreads(int n) {
    std::lock_guard lk(g_poolMutex);
    g_threads = std::max(0, n);
    g_pool.reset();
}

void forEach(int count, const std::function<void(int)>& fn) {
    if (count <= 0) return;
    const int n = threads();
    if (n <= 1 || count == 1 || t_inWork) {
        for (int k = 0; k < count; k++) fn(k);
        return;
    }
    std::lock_guard lk(g_poolMutex);   // one parallel loop at a time
    if (!g_pool || g_pool->size() != n) g_pool = std::make_unique<Pool>(n - 1);
    g_pool->run(count, fn);
}

} // namespace ant::parallel
