#pragma once

#include <atomic>
#include <cstddef>
#include <vector>

// Single-producer / single-consumer lock-free ring buffer.
// Producer = audio thread, consumer = message thread (editor timer).
template <typename T>
class SpscRing
{
public:
    explicit SpscRing(size_t capacity) : data(capacity + 1) {}

    SpscRing(const SpscRing&) = delete;
    SpscRing& operator=(const SpscRing&) = delete;

    bool push(const T& value)
    {
        const auto w = write.load(std::memory_order_relaxed);
        const auto next = (w + 1) % data.size();
        if (next == read.load(std::memory_order_acquire))
            return false; // full - drop

        data[w] = value;
        write.store(next, std::memory_order_release);
        return true;
    }

    bool pop(T& out)
    {
        const auto r = read.load(std::memory_order_relaxed);
        if (r == write.load(std::memory_order_acquire))
            return false; // empty

        out = data[r];
        read.store((r + 1) % data.size(), std::memory_order_release);
        return true;
    }

private:
    std::vector<T> data;
    std::atomic<size_t> write { 0 };
    std::atomic<size_t> read  { 0 };
};
