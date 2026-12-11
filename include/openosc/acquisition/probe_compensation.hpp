#pragma once
#include "openosc/acquisition/frame.hpp"
#include <cstdint>

namespace openosc::scope {
// Real-time square-wave analyzer for guided 1 kHz probe compensation and self-test.
// Compares the early quarter of each plateau against its settled late half to detect
// over-compensation (positive edge overshoot) or under-compensation (rounded leading corner).
class ProbeCompensation {
public:
    enum class Status : uint8_t {
        Waiting,
        Clipped,
        WrongFrequency,
        OverCompensated,
        UnderCompensated,
        Flat
    };

    static constexpr double FlatThresholdPercent = 2.5;
    static constexpr double MaxFlatOvershootPercent = 4.5;
    static constexpr double MinFrequencyHz = 750.0;
    static constexpr double MaxFrequencyHz = 1300.0;
    static constexpr int MinimumSpanCodes = 20;
    static constexpr int RailCode = 125;
    static constexpr uint32_t MaxAnalyzedPoints = 65536;

    struct Reading {
        Status status = Status::Waiting;
        double edgeDeltaPercent = 0;   // + = over-compensated, - = under-compensated
        double overshootPercent = 0;   // Peak overshoot above settled plateau (% of span)
        double spanVolts = 0;          // Settled peak-to-peak amplitude (V)
        double frequencyHz = 0;        // Estimated square-wave frequency (Hz)
        bool valid = false;            // True when square wave metrics are valid
        bool probeMismatch = false;    // True when 10:1 amplitude looks like 1:1 (or vice versa)
    };

    void reset(unsigned channel = 0, bool tenX = true);
    unsigned channel() const { return channel_; }
    bool tenX() const { return tenX_; }

    // Feeds a fresh frame; returns true when the smoothed reading was updated.
    bool take(const FrameView &frame);

    // Pure stateless single-frame analysis (also used directly by unit tests).
    static Reading analyze(const FrameView &frame, unsigned channel, bool tenX);

    const Reading &reading() const { return reading_; }

private:
    unsigned channel_ = 0;
    bool tenX_ = true;
    uint32_t lastSequence_ = 0;
    bool hasSequence_ = false;
    bool smoothed_ = false;
    Reading reading_;
};
} // namespace openosc::scope
