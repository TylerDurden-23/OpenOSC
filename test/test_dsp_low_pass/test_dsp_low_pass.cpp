#include <unity.h>
#include "openosc/acquisition/current_probe.hpp"
#include "openosc/dsp/low_pass.hpp"
#include <cmath>

using namespace openosc;

void test_current_probe_formatting() {
    char buf[24];
    scope::CurrentProbe::formatSensitivity(1000, 1, buf, sizeof buf);
    TEST_ASSERT_EQUAL_STRING("1 mV/A", buf);
    scope::CurrentProbe::formatSensitivity(1000, 10, buf, sizeof buf);
    TEST_ASSERT_EQUAL_STRING("10 mV/A", buf);
    scope::CurrentProbe::formatSensitivity(100, 1, buf, sizeof buf);
    TEST_ASSERT_EQUAL_STRING("10 mV/A", buf);
    scope::CurrentProbe::formatSensitivity(10, 1, buf, sizeof buf);
    TEST_ASSERT_EQUAL_STRING("100 mV/A", buf);
    scope::CurrentProbe::formatSensitivity(1, 1, buf, sizeof buf);
    TEST_ASSERT_EQUAL_STRING("1 V/A", buf);
}

void test_low_pass_dc_and_attenuation() {
    constexpr size_t N = 256;
    constexpr double fs = 100000.0; // 100 kHz
    constexpr double fc = 2000.0;   // 2 kHz

    // Pure DC must remain completely flat (zero edge transient).
    float dc[N];
    for (size_t i = 0; i < N; ++i) dc[i] = 42.5f;
    TEST_ASSERT_TRUE(dsp::LowPassBiquad::filterZeroPhase(dc, N, fc, fs));
    for (size_t i = 0; i < N; ++i) TEST_ASSERT_FLOAT_WITHIN(1e-3f, 42.5f, dc[i]);

    // 20 kHz tone (10x cutoff) must be heavily attenuated by the 4th-order zero-phase Butterworth filter.
    float hf[N];
    for (size_t i = 0; i < N; ++i)
        hf[i] = float(std::sin(2.0 * 3.14159265358979323846 * 20000.0 * i / fs));
    TEST_ASSERT_TRUE(dsp::LowPassBiquad::filterZeroPhase(hf, N, fc, fs));
    float peak = 0.0f;
    for (size_t i = 32; i < N - 32; ++i) peak = std::fmax(peak, std::fabs(hf[i]));
    TEST_ASSERT_TRUE(peak < 0.02f);

    // Cutoff >= 0.45 * fs must bypass cleanly.
    float bypass[16] = {};
    TEST_ASSERT_FALSE(dsp::LowPassBiquad::filterZeroPhase(bypass, 16, 50000.0, 100000.0));
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_current_probe_formatting);
    RUN_TEST(test_low_pass_dc_and_attenuation);
    return UNITY_END();
}
