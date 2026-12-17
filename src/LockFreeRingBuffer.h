#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <vector>
#include <algorithm>
#include <cstring>

/** Single-producer / single-consumer lock-free ring of fixed-size POD frames. */
template <typename T>
class LockFreeRingBuffer
{
public:
    explicit LockFreeRingBuffer (size_t capacityPowerOfTwo = 64)
    {
        size_t cap = 1;
        while (cap < capacityPowerOfTwo)
            cap <<= 1;
        capacity_ = cap;
        mask_ = cap - 1;
        slots_.resize (cap);
        writeIndex_.store (0, std::memory_order_relaxed);
        readIndex_.store (0, std::memory_order_relaxed);
    }

    size_t capacity() const noexcept { return capacity_; }

    size_t sizeApprox() const noexcept
    {
        const size_t w = writeIndex_.load (std::memory_order_acquire);
        const size_t r = readIndex_.load (std::memory_order_acquire);
        return w - r;
    }

    bool empty() const noexcept { return sizeApprox() == 0; }

    bool full() const noexcept { return sizeApprox() >= capacity_; }

    /** Producer only. Returns false if full. */
    bool push (const T& item)
    {
        const size_t w = writeIndex_.load (std::memory_order_relaxed);
        const size_t r = readIndex_.load (std::memory_order_acquire);
        if ((w - r) >= capacity_)
            return false;
        slots_[w & mask_] = item;
        writeIndex_.store (w + 1, std::memory_order_release);
        return true;
    }

    /** Consumer only. Returns false if empty. */
    bool pop (T& out)
    {
        const size_t r = readIndex_.load (std::memory_order_relaxed);
        const size_t w = writeIndex_.load (std::memory_order_acquire);
        if (r == w)
            return false;
        out = slots_[r & mask_];
        readIndex_.store (r + 1, std::memory_order_release);
        return true;
    }

    void clear()
    {
        readIndex_.store (writeIndex_.load (std::memory_order_relaxed), std::memory_order_relaxed);
    }

private:
    std::vector<T> slots_;
    size_t capacity_ = 0;
    size_t mask_ = 0;
    std::atomic<size_t> writeIndex_ { 0 };
    std::atomic<size_t> readIndex_ { 0 };
};

/** One audio/MIDI work unit exchanged between audio thread and inference worker. */
struct NepiAudioFrame
{
    static constexpr int maxFrames = 2048;
    static constexpr int midiKeys = 88;

    int numFrames = 0;
    float midiPlane[maxFrames * midiKeys] {};
    float audioMono[maxFrames] {};
    uint64_t sequence = 0;
};
