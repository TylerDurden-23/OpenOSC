#pragma once
#include <cstddef>
#include <cstdint>
#include <cstdio>

namespace openosc::scope {
// Vertical probe unit: standard voltage probes (V) or current clamp / shunt probes (A).
enum class ProbeUnit : uint8_t { Volts, Amps };

// Per-channel software DSP low-pass filter cutoff (zero-phase Butterworth biquad).
enum class LowPassFilter : uint8_t { Off, Hz500, Khz2, Khz10, Khz30, Khz100, Count };

// Generic current probe sensitivity presets and formatting (mV/A -> A/V probe ratio).
// Every preset maps to an exact integer numerator (A/V); multi-turn conductor loops use probeDenominator.
class CurrentProbe {
public:
    static constexpr uint32_t Numerators[] = {1000, 500, 200, 100, 50, 20, 10, 5, 2, 1};
    static constexpr const char *Labels[] = {
        "1 mV/A", "2 mV/A", "5 mV/A", "10 mV/A", "20 mV/A",
        "50 mV/A", "100 mV/A", "200 mV/A", "500 mV/A", "1 V/A"
    };
    static constexpr unsigned Count = sizeof Numerators / sizeof Numerators[0];
    static constexpr uint32_t MaxTurns = 20;
    static constexpr int16_t MinZeroDeciCodes = -1280, MaxZeroDeciCodes = 1280;

    static constexpr uint32_t FilterCutoffHz[] = {0, 500, 2000, 10000, 30000, 100000};
    static constexpr const char *FilterLabels[] = {"Off", "500 Hz", "2 kHz", "10 kHz", "30 kHz", "100 kHz"};
    static constexpr const char *FilterShortLabels[] = {"", "LP500", "LP2k", "LP10k", "LP30k", "LP100k"};
    static_assert(sizeof Numerators / sizeof *Numerators == sizeof Labels / sizeof *Labels, "current probe table mismatch");
    static_assert(sizeof FilterCutoffHz / sizeof *FilterCutoffHz == size_t(LowPassFilter::Count), "filter table mismatch");
    static_assert(sizeof FilterLabels / sizeof *FilterLabels == size_t(LowPassFilter::Count), "filter label mismatch");
    static_assert(sizeof FilterShortLabels / sizeof *FilterShortLabels == size_t(LowPassFilter::Count), "filter short label mismatch");

    static constexpr unsigned index(uint32_t numerator) {
        for (unsigned i = 0; i < Count; ++i)
            if (Numerators[i] == numerator) return i;
        return Count;
    }

    static constexpr uint32_t cutoffHz(LowPassFilter filter) {
        return size_t(filter) < size_t(LowPassFilter::Count) ? FilterCutoffHz[size_t(filter)] : 0;
    }

    static constexpr const char *filterShortLabel(LowPassFilter filter) {
        return size_t(filter) < size_t(LowPassFilter::Count) ? FilterShortLabels[size_t(filter)] : "";
    }

    // Formats effective sensitivity from (numerator A/V, denominator turns), e.g. "1mV/A", "10mV/A", "1V/A".
    static void formatSensitivity(uint32_t numerator, uint32_t denominator, char *output, size_t capacity, bool space = true) {
        if (!output || !capacity) return;
        if (!numerator || !denominator) {
            std::snprintf(output, capacity, "?");
            return;
        }
        const char *sep = space ? " " : "";
        // Effective mV/A in tenths: 10000 * denominator / numerator
        const uint64_t tenthMvPerA = (uint64_t(denominator) * 10000ULL + numerator / 2) / numerator;
        if (tenthMvPerA >= 10000ULL && tenthMvPerA % 10000ULL == 0) {
            std::snprintf(output, capacity, "%lu%sV/A", static_cast<unsigned long>(tenthMvPerA / 10000ULL), sep);
        } else if (tenthMvPerA % 10ULL == 0) {
            std::snprintf(output, capacity, "%lu%smV/A", static_cast<unsigned long>(tenthMvPerA / 10ULL), sep);
        } else {
            std::snprintf(output, capacity, "%lu.%lu%smV/A",
                          static_cast<unsigned long>(tenthMvPerA / 10ULL),
                          static_cast<unsigned long>(tenthMvPerA % 10ULL), sep);
        }
    }
};
} // namespace openosc::scope
