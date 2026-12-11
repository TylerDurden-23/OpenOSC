#include <unity.h>
#include "openosc/acquisition/probe_compensation.hpp"
#include <cmath>
#include <vector>

using namespace openosc::scope;

static FrameView makeSquareFrame(std::vector<uint16_t> &words, double freqHz, double fsHz,
                                 double edgeOvershootFrac, double amplitudeCodes = 40.0) {
    const uint32_t n = 4000;
    words.assign(n, 0);
    const double halfPeriod = fsHz / (2.0 * freqHz);
    for (uint32_t i = 0; i < n; ++i) {
        const uint32_t cycle = uint32_t(i / halfPeriod);
        const double pos = i - cycle * halfPeriod;
        const bool high = (cycle & 1) != 0;
        const double tau = halfPeriod * 0.12;
        const double trans = edgeOvershootFrac * amplitudeCodes * std::exp(-pos / tau);
        const double base = high ? amplitudeCodes : -amplitudeCodes;
        const double val = high ? (base + trans) : (base - trans);
        const int8_t code = int8_t(std::clamp(int(std::lround(val)), -128, 127));
        words[i] = uint8_t(code);
    }
    FrameMetadata meta;
    meta.samples = n;
    meta.ring = n;
    meta.layout = Layout::Linear;
    meta.samplesPerSecond = {uint64_t(fsHz), 1};
    meta.channels[0].enabled = true;
    meta.channels[0].calibrated = true;
    meta.channels[0].voltsPerCode = 0.00375; // 3.0 V over 80 codes at 1:1
    meta.channels[0].probeNumerator = 10;
    meta.channels[0].probeDenominator = 1;
    meta.channels[0].voltsPerCode = 0.00375 / 10.0;
    return FrameView(words.data(), meta);
}

void test_flat_square_wave() {
    std::vector<uint16_t> words;
    const auto frame = makeSquareFrame(words, 1000.0, 200000.0, 0.0);
    const auto r = ProbeCompensation::analyze(frame, 0, true);
    TEST_ASSERT_TRUE(r.valid);
    TEST_ASSERT_EQUAL(int(ProbeCompensation::Status::Flat), int(r.status));
    TEST_ASSERT_DOUBLE_WITHIN(1.0, 0.0, r.edgeDeltaPercent);
    TEST_ASSERT_DOUBLE_WITHIN(50.0, 1000.0, r.frequencyHz);
    TEST_ASSERT_FALSE(r.probeMismatch);
}

void test_over_compensated_square_wave() {
    std::vector<uint16_t> words;
    const auto frame = makeSquareFrame(words, 1000.0, 200000.0, +0.35);
    const auto r = ProbeCompensation::analyze(frame, 0, true);
    TEST_ASSERT_TRUE(r.valid);
    TEST_ASSERT_EQUAL(int(ProbeCompensation::Status::OverCompensated), int(r.status));
    TEST_ASSERT_TRUE(r.edgeDeltaPercent > ProbeCompensation::FlatThresholdPercent);
}

void test_under_compensated_square_wave() {
    std::vector<uint16_t> words;
    const auto frame = makeSquareFrame(words, 1000.0, 200000.0, -0.35);
    const auto r = ProbeCompensation::analyze(frame, 0, true);
    TEST_ASSERT_TRUE(r.valid);
    TEST_ASSERT_EQUAL(int(ProbeCompensation::Status::UnderCompensated), int(r.status));
    TEST_ASSERT_TRUE(r.edgeDeltaPercent < -ProbeCompensation::FlatThresholdPercent);
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_flat_square_wave);
    RUN_TEST(test_over_compensated_square_wave);
    RUN_TEST(test_under_compensated_square_wave);
    return UNITY_END();
}
