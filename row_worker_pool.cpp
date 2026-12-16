#include "row_worker_pool.h"

#include <algorithm>

namespace IOPlugin {

namespace {

std::pair<int, int> PartRange(const int rows, const unsigned parts, const unsigned index) {
    const int begin = static_cast<int>((static_cast<long long>(rows) * index) / parts);
    const int end = static_cast<int>((static_cast<long long>(rows) * (index + 1)) / parts);
    return {begin, end};
}

}  // namespace

unsigned RowWorkerPool::DefaultThreadCount() {
    const unsigned hardware = std::thread::hardware_concurrency();
    if (hardware == 0) return 2;
    return std::clamp(hardware / 2, 1U, 8U);
}

RowWorkerPool::RowWorkerPool(const unsigned threadCount) {
    const unsigned extra = threadCount > 1 ? threadCount - 1 : 0;
    workers.reserve(extra);
    try {
        for (unsigned index = 0; index < extra; ++index) {
            workers.emplace_back(&RowWorkerPool::WorkerLoop, this, index + 1);
        }
    } catch (...) {
        // Fewer workers is fine; Run() always finishes the work on the caller.
    }
}

RowWorkerPool::~RowWorkerPool() {
    {
        const std::lock_guard<std::mutex> lock(mutex);
        stopping = true;
    }
    workReady.notify_all();
    for (std::thread& worker : workers) {
        if (worker.joinable()) worker.join();
    }
}

void RowWorkerPool::WorkerLoop(const unsigned index) {
    size_t seenGeneration = 0;
    while (true) {
        const Task* task = nullptr;
        int rows = 0;
        unsigned partCount = 1;
        {
            std::unique_lock<std::mutex> lock(mutex);
            workReady.wait(lock, [&] { return stopping || generation != seenGeneration; });
            if (stopping) return;
            seenGeneration = generation;
            task = currentTask;
            rows = currentRows;
            partCount = parts;
        }
        if (index < partCount) {
            const auto [begin, end] = PartRange(rows, partCount, index);
            if (begin < end) (*task)(begin, end);
        }
        {
            const std::lock_guard<std::mutex> lock(mutex);
            if (--pending == 0) workDone.notify_one();
        }
    }
}

void RowWorkerPool::Run(const int rowCount, const Task& task) {
    if (rowCount <= 0) return;
    // Below this many rows the hand-off costs more than it saves.
    constexpr int kMinimumRowsPerPart = 16;
    const unsigned useful = static_cast<unsigned>(std::max(1, rowCount / kMinimumRowsPerPart));
    const unsigned partCount = std::min(ThreadCount(), useful);
    if (partCount <= 1 || workers.empty()) {
        task(0, rowCount);
        return;
    }

    {
        const std::lock_guard<std::mutex> lock(mutex);
        currentTask = &task;
        currentRows = rowCount;
        parts = partCount;
        pending = static_cast<unsigned>(workers.size());
        ++generation;
    }
    workReady.notify_all();

    const auto [begin, end] = PartRange(rowCount, partCount, 0);
    if (begin < end) task(begin, end);

    std::unique_lock<std::mutex> lock(mutex);
    workDone.wait(lock, [this] { return pending == 0; });
    currentTask = nullptr;
}

}
