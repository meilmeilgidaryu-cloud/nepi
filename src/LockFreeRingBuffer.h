#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <type_traits>
#include <vector>

/** Single-producer single-consumer lock-free ring buffer. Capacity must be power of two. */
template <typename T>
class LockFreeRingBuffer
{
public:
    explicit LockFreeRingBuffer (std::size_t capacityPowerOfTwo)
        : capacity_ (roundUpPow2 (capacityPowerOfTwo)),
          mask_ (capacity_ - 1),
          buffer_ (capacity_)
    {
        static_assert (std::is_trivially_copyable_v<T>, "T must be trivially copyable");
    }

    std::size_t capacity() const noexcept { return capacity_; }

    std::size_t sizeApprox() const noexcept
    {
        const auto w = writeIndex_.load (std::memory_order_acquire);
        const auto r = readIndex_.load (std::memory_order_acquire);
        return w - r;
    }

    bool push (const T& item) noexcept
    {
        const auto w = writeIndex_.load (std::memory_order_relaxed);
        const auto next = w + 1;
        if (next - readIndex_.load (std::memory_order_acquire) > capacity_)
            return false;
        buffer_[w & mask_] = item;
        writeIndex_.store (next, std::memory_order_release);
        return true;
    }

    bool pop (T& out) noexcept
    {
        const auto r = readIndex_.load (std::memory_order_relaxed);
        if (r == writeIndex_.load (std::memory_order_acquire))
            return false;
        out = buffer_[r & mask_];
        readIndex_.store (r + 1, std::memory_order_release);
        return true;
    }

    void clear() noexcept
    {
        const auto w = writeIndex_.load (std::memory_order_acquire);
        readIndex_.store (w, std::memory_order_release);
    }

private:
    static std::size_t roundUpPow2 (std::size_t v) noexcept
    {
        std::size_t c = 1;
        while (c < v)
            c <<= 1;
        return c < 2 ? 2 : c;
    }

    const std::size_t capacity_;
    const std::size_t mask_;
    std::vector<T> buffer_;
    std::atomic<std::size_t> writeIndex_ { 0 };
    std::atomic<std::size_t> readIndex_ { 0 };
};
