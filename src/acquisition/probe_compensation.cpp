#include "openosc/acquisition/probe_compensation.hpp"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace openosc::scope {
namespace {
int quantile(const uint16_t (&bins)[256], uint32_t rank) {
    uint32_t seen = 0;
    for (int bin = 0; bin < 256; ++bin)
        if ((seen += bins[bin]) > rank) return bin - 128;
    return 127;
}

struct PlateauStats {
    double earlySum[2] = {};
    uint32_t earlyCount[2] = {};
    double lateSum[2] = {};
    uint32_t lateCount[2] = {};
    double peakExcursion[2] = {}; // Max on high (1), min on low (0)
    bool hasPeak[2] = {};
    uint64_t lengthSum = 0;
    uint32_t runs = 0;
};

void accumulatePlateau(const FrameView &frame, unsigned channel, uint32_t first, uint32_t last,
                       int level, PlateauStats &stats) {
    const uint32_t length = last - first + 1;
    if (length < 16) return;

    const uint32_t earlyStart = length / 16;
    const uint32_t earlyEnd = std::max(earlyStart + 1, length / 4);
    const uint32_t lateStart = length / 2;
    const uint32_t lateEnd = std::max(lateStart + 1, (length * 7) / 8);

    auto cursor = frame.cursor(Channel(channel), first);
    int64_t earlySum = 0, lateSum = 0;
    uint32_t earlyN = 0, lateN = 0;
    int16_t extreme = level ? -128 : 127;
    bool extremeValid = false;
    uint32_t pos = 0;
    cursor.run(length, [&](int16_t code) {
        if (pos < earlyEnd) {
            if (!extremeValid) { extreme = code; extremeValid = true; }
            else extreme = level ? std::max(extreme, code) : std::min(extreme, code);
        }
        if (pos >= earlyStart && pos < earlyEnd) {
            earlySum += code;
            ++earlyN;
        } else if (pos >= lateStart && pos < lateEnd) {
            lateSum += code;
            ++lateN;
        }
        ++pos;
    });

    if (!earlyN || !lateN) return;
    stats.earlySum[level] += double(earlySum);
    stats.earlyCount[level] += earlyN;
    stats.lateSum[level] += double(lateSum);
    stats.lateCount[level] += lateN;
    if (extremeValid) {
        if (!stats.hasPeak[level]) {
            stats.peakExcursion[level] = double(extreme);
            stats.hasPeak[level] = true;
        } else {
            stats.peakExcursion[level] = level
                ? std::max(stats.peakExcursion[level], double(extreme))
                : std::min(stats.peakExcursion[level], double(extreme));
        }
    }
    stats.lengthSum += length;
    ++stats.runs;
}
} // namespace

void ProbeCompensation::reset(unsigned channel, bool tenX) {
    channel_ = channel & 1;
    tenX_ = tenX;
    lastSequence_ = 0;
    hasSequence_ = false;
    smoothed_ = false;
    reading_ = {};
}

ProbeCompensation::Reading ProbeCompensation::analyze(const FrameView &frame, unsigned channel, bool tenX) {
    Reading out;
    if (!frame.valid() || channel > 1) return out;
    const auto &meta = frame.metadata();
    const auto &ch = meta.channels[channel];
    if (!ch.enabled || !meta.samples || !meta.samplesPerSecond.valid()) return out;

    const uint32_t points = std::min(meta.samples, MaxAnalyzedPoints);
    if (points < 64) return out;

    uint16_t bins[256]{};
    auto c1 = frame.cursor(Channel(channel));
    const uint32_t read = c1.run(points, [&](int16_t code) {
        ++bins[uint8_t(int8_t(code)) ^ 0x80];
    });
    if (read < points) return out;

    const int low = quantile(bins, points / 100);
    const int high = quantile(bins, points - 1 - points / 100);
    if (low <= -RailCode || high >= RailCode) {
        out.status = Status::Clipped;
        return out;
    }
    if (high - low < MinimumSpanCodes) {
        out.status = Status::Waiting;
        return out;
    }

    const int lowAt = low + (high - low) / 4;
    const int highAt = high - (high - low) / 4;

    PlateauStats stats;
    int state = -1, pending = -1, streak = 0;
    uint32_t first = 0, last = 0, pendingAt = 0;
    bool entered = false;

    auto c2 = frame.cursor(Channel(channel));
    uint32_t index = 0;
    c2.run(points, [&](int16_t code) {
        const int level = code >= highAt ? 1 : code <= lowAt ? 0 : -1;
        if (level >= 0) {
            if (level == state) {
                last = index;
                pending = -1;
                streak = 0;
            } else if (state < 0) {
                state = level;
                first = last = index;
            } else {
                if (level != pending) {
                    pending = level;
                    pendingAt = index;
                    streak = 0;
                }
                if (++streak == 3) {
                    if (entered && stats.runs < 32)
                        accumulatePlateau(frame, channel, first, last, state, stats);
                    entered = true;
                    state = level;
                    first = pendingAt;
                    last = index;
                    pending = -1;
                    streak = 0;
                }
            }
        }
        ++index;
    });

    if (!stats.lateCount[0] || !stats.lateCount[1] || !stats.earlyCount[0] || !stats.earlyCount[1] || stats.runs < 2) {
        out.status = Status::Waiting;
        return out;
    }

    const double settledLow = stats.lateSum[0] / stats.lateCount[0];
    const double settledHigh = stats.lateSum[1] / stats.lateCount[1];
    const double spanCodes = settledHigh - settledLow;
    if (!(spanCodes >= MinimumSpanCodes)) {
        out.status = Status::Waiting;
        return out;
    }

    const double avgHalfPeriodSamples = double(stats.lengthSum) / double(stats.runs);
    const double freqHz = meta.samplesPerSecond.value() / (2.0 * avgHalfPeriodSamples);
    out.frequencyHz = freqHz;

    if (ch.calibrated && ch.probeDenominator && ch.voltsPerCode > 0) {
        out.spanVolts = spanCodes * ch.voltsPerCode * ch.probeNumerator / ch.probeDenominator;
        // Built-in 1 kHz reference is ~2.5-3.3 Vpp. A 10x mismatch shows ~0.25-0.35 V or ~25-33 V.
        if (tenX && (out.spanVolts > 8.0 || out.spanVolts < 0.8)) out.probeMismatch = true;
        else if (!tenX && (out.spanVolts < 0.8 || out.spanVolts > 8.0)) out.probeMismatch = true;
    }

    if (freqHz < MinFrequencyHz || freqHz > MaxFrequencyHz) {
        out.status = Status::WrongFrequency;
        return out;
    }

    const double earlyLow = stats.earlySum[0] / stats.earlyCount[0];
    const double earlyHigh = stats.earlySum[1] / stats.earlyCount[1];
    const double highDelta = (earlyHigh - settledHigh) / spanCodes;
    const double lowDelta = (settledLow - earlyLow) / spanCodes;
    out.edgeDeltaPercent = 50.0 * (highDelta + lowDelta); // Average of both edges in %

    double overHigh = stats.hasPeak[1] ? (stats.peakExcursion[1] - settledHigh) / spanCodes * 100.0 : 0.0;
    double overLow = stats.hasPeak[0] ? (settledLow - stats.peakExcursion[0]) / spanCodes * 100.0 : 0.0;
    out.overshootPercent = std::max(0.0, std::max(overHigh, overLow));
    out.valid = true;

    if (out.edgeDeltaPercent > FlatThresholdPercent || out.overshootPercent > MaxFlatOvershootPercent)
        out.status = Status::OverCompensated;
    else if (out.edgeDeltaPercent < -FlatThresholdPercent)
        out.status = Status::UnderCompensated;
    else
        out.status = Status::Flat;

    return out;
}

bool ProbeCompensation::take(const FrameView &frame) {
    if (!frame.valid()) return false;
    const uint32_t seq = frame.metadata().sequence;
    if (hasSequence_ && seq == lastSequence_) return false;
    lastSequence_ = seq;
    hasSequence_ = true;

    const Reading next = analyze(frame, channel_, tenX_);
    if (!next.valid) {
        smoothed_ = false;
        reading_ = next;
        return true;
    }
    if (!smoothed_) {
        reading_ = next;
        smoothed_ = true;
        return true;
    }
    constexpr double Alpha = 0.35;
    reading_.edgeDeltaPercent += Alpha * (next.edgeDeltaPercent - reading_.edgeDeltaPercent);
    reading_.overshootPercent += Alpha * (next.overshootPercent - reading_.overshootPercent);
    reading_.spanVolts += Alpha * (next.spanVolts - reading_.spanVolts);
    reading_.frequencyHz += Alpha * (next.frequencyHz - reading_.frequencyHz);
    reading_.probeMismatch = next.probeMismatch;
    reading_.valid = true;
    if (reading_.edgeDeltaPercent > FlatThresholdPercent || reading_.overshootPercent > MaxFlatOvershootPercent)
        reading_.status = Status::OverCompensated;
    else if (reading_.edgeDeltaPercent < -FlatThresholdPercent)
        reading_.status = Status::UnderCompensated;
    else
        reading_.status = Status::Flat;
    return true;
}
} // namespace openosc::scope
