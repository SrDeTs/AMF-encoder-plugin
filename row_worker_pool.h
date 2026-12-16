#pragma once

#include <condition_variable>
#include <cstddef>
#include <functional>
#include <mutex>
#include <thread>
#include <vector>

namespace IOPlugin {

// Small persistent thread pool that splits a range of rows between workers.
// Frame conversion is memory-bound, so a handful of threads is enough to keep
// up with the encoder at 4K without competing with Resolve's own rendering.
class RowWorkerPool final {
   public:
    using Task = std::function<void(int begin, int end)>;

    explicit RowWorkerPool(unsigned threadCount = DefaultThreadCount());
    ~RowWorkerPool();

    RowWorkerPool(const RowWorkerPool&) = delete;
    RowWorkerPool& operator=(const RowWorkerPool&) = delete;

    // Runs task over [0, rowCount) and returns when every part is done.
    // The calling thread takes one part itself.
    void Run(int rowCount, const Task& task);

    unsigned ThreadCount() const { return static_cast<unsigned>(workers.size()) + 1; }

    static unsigned DefaultThreadCount();

   private:
    void WorkerLoop(unsigned index);

    std::vector<std::thread> workers;
    std::mutex mutex;
    std::condition_variable workReady;
    std::condition_variable workDone;
    const Task* currentTask{nullptr};
    int currentRows{0};
    unsigned parts{1};
    size_t generation{0};
    unsigned pending{0};
    bool stopping{false};
};

}
