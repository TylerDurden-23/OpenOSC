#pragma once
#include <cstddef>

namespace openosc::dsp {
// 2nd-order Butterworth IIR low-pass biquad with zero-phase (forward-backward) filtering.
// Forward-backward application yields a 4th-order (-80 dB/decade) maximally flat low-pass
// response with zero phase distortion between channels.
class LowPassBiquad {
public:
    bool configure(double cutoffHz, double sampleRateHz);
    void reset(float steadyState);
    float process(float x);

    // Applies zero-phase filtering in place. Returns false (leaving samples untouched) when the
    // cutoff is off, invalid, or >= 0.45 * sampleRateHz (already below Nyquist).
    static bool filterZeroPhase(float *samples, size_t count, double cutoffHz, double sampleRateHz);

private:
    float b0_ = 1, b1_ = 0, b2_ = 0, a1_ = 0, a2_ = 0;
    float z1_ = 0, z2_ = 0;
};
} // namespace openosc::dsp
