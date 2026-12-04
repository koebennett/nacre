// Single-producer/single-consumer queue of pitch points from the audio thread to the editor.
#pragma once
#include <array>
#include <atomic>

namespace tune {

struct PitchPoint {
    float detected;    // MIDI pitch sung, or < 0 when unvoiced
    float corrected;   // MIDI pitch sent out
    int target;        // target note, or -1
};

class PitchTrace {
public:
    void push(const PitchPoint& p) {   // audio thread; drops the point when the editor isn't reading
        const auto w = write.load(std::memory_order_relaxed);
        if (w - read.load(std::memory_order_acquire) >= kSize) return;
        buf[w % kSize] = p;
        write.store(w + 1, std::memory_order_release);
    }

    bool pop(PitchPoint& p) {          // message thread
        const auto r = read.load(std::memory_order_relaxed);
        if (r == write.load(std::memory_order_acquire)) return false;
        p = buf[r % kSize];
        read.store(r + 1, std::memory_order_release);
        return true;
    }

private:
    static constexpr unsigned kSize = 1024;
    std::array<PitchPoint, kSize> buf {};
    std::atomic<unsigned> write { 0 }, read { 0 };
};

} // namespace tune
