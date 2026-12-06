#include "openosc/dsp/low_pass.hpp"
#include <cmath>

namespace openosc::dsp {
namespace {
constexpr double Pi = 3.14159265358979323846;
constexpr double Sqrt2 = 1.41421356237309504880;
} // namespace

bool LowPassBiquad::configure(double cutoffHz, double sampleRateHz) {
    if (!std::isfinite(cutoffHz) || !std::isfinite(sampleRateHz) ||
        cutoffHz <= 0.0 || sampleRateHz <= 0.0 || cutoffHz >= 0.45 * sampleRateHz)
        return false;
    const double w0 = std::tan(Pi * cutoffHz / sampleRateHz);
    const double w2 = w0 * w0;
    const double norm = 1.0 / (1.0 + Sqrt2 * w0 + w2);
    b0_ = float(w2 * norm);
    b1_ = float(2.0 * w2 * norm);
    b2_ = b0_;
    a1_ = float(2.0 * (w2 - 1.0) * norm);
    a2_ = float((1.0 - Sqrt2 * w0 + w2) * norm);
    z1_ = z2_ = 0.0f;
    return true;
}

void LowPassBiquad::reset(float steadyState) {
    // Direct Form II Transposed steady-state for unit DC gain (b0 + b1 + b2 == 1 + a1 + a2):
    //   y = x, z2 = (b2 - a2) * x, z1 = (b1 - a1) * x + z2 = (1 - b0) * x.
    z2_ = (b2_ - a2_) * steadyState;
    z1_ = (1.0f - b0_) * steadyState;
}

float LowPassBiquad::process(float x) {
    const float y = b0_ * x + z1_;
    z1_ = b1_ * x - a1_ * y + z2_;
    z2_ = b2_ * x - a2_ * y;
    return y;
}

bool LowPassBiquad::filterZeroPhase(float *samples, size_t count, double cutoffHz, double sampleRateHz) {
    if (!samples || count < 3) return false;
    LowPassBiquad filter;
    if (!filter.configure(cutoffHz, sampleRateHz)) return false;

    filter.reset(samples[0]);
    for (size_t i = 0; i < count; ++i)
        samples[i] = filter.process(samples[i]);

    filter.reset(samples[count - 1]);
    for (size_t i = count; i-- > 0;)
        samples[i] = filter.process(samples[i]);

    return true;
}
} // namespace openosc::dsp
