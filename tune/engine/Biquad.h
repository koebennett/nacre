// RBJ second-order filter, used to band-limit the pitch detector's input.
#pragma once
#include <cmath>

namespace tune {

constexpr double kPi = 3.14159265358979323846;

struct Biquad {
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;

    void setLowPass(double sampleRate, double hz)  { design(sampleRate, hz, true); }
    void setHighPass(double sampleRate, double hz) { design(sampleRate, hz, false); }
    void reset() { z1 = z2 = 0; }

    float process(float x) {
        const float y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }

private:
    void design(double sampleRate, double hz, bool lowPass) {
        const double w = 2.0 * kPi * hz / sampleRate, c = std::cos(w), alpha = std::sin(w) / (2.0 * 0.70710678);
        const double a0 = 1.0 + alpha;
        const double k = lowPass ? (1.0 - c) : (1.0 + c);
        b0 = (float) (k * 0.5 / a0);
        b1 = (float) ((lowPass ? k : -k) / a0);
        b2 = b0;
        a1 = (float) (-2.0 * c / a0);
        a2 = (float) ((1.0 - alpha) / a0);
        reset();
    }
};

} // namespace tune
