#pragma once
#include "openosc/measurement/dmm/result.hpp"
#include <cstddef>
#include <cstdint>

namespace openosc::dmm {
// Built-in current clamp adapter presets. Custom is selected whenever sensitivity or maxAmps does
// not match a built-in preset.
enum class ClampPreset : uint8_t { Bt605a, Mv10PerA, Mv100PerA, Mv1000PerA, Custom, Count };

// Configurable current clamp settings for the multimeter (COM+V / V and mV ranges).
// Default values match the BT-605A (HoldPeak HP-605A): 1.0 mV/A, 600 A AC/DC.
struct ClampSettings {
    static constexpr uint16_t MinSensitivity = 1, MaxSensitivity = 10000, DefaultSensitivity = 10; // 0.1 .. 1000.0 mV/A
    static constexpr uint16_t MinMaxAmps = 0, MaxMaxAmps = 2000, DefaultMaxAmps = 600;            // 0 = Off (no limit)
    static constexpr int16_t MinZeroOffset = -500, MaxZeroOffset = 500, DefaultZeroOffset = 0;    // -50.0 .. +50.0 mV

    uint16_t sensitivityTenthMvPerA = DefaultSensitivity;
    uint16_t maxAmps = DefaultMaxAmps;
    int16_t zeroOffsetTenthMv = DefaultZeroOffset;
    bool enabled = false;
    bool invert = false;

    constexpr bool valid() const {
        return sensitivityTenthMvPerA >= MinSensitivity && sensitivityTenthMvPerA <= MaxSensitivity &&
               maxAmps <= MaxMaxAmps &&
               zeroOffsetTenthMv >= MinZeroOffset && zeroOffsetTenthMv <= MaxZeroOffset;
    }
    constexpr double sensitivityVoltsPerAmp() const { return sensitivityTenthMvPerA * 1e-4; }
    constexpr double zeroOffsetVolts() const { return zeroOffsetTenthMv * 1e-4; }
    constexpr bool operator==(const ClampSettings &other) const {
        return sensitivityTenthMvPerA == other.sensitivityTenthMvPerA && maxAmps == other.maxAmps &&
               zeroOffsetTenthMv == other.zeroOffsetTenthMv && enabled == other.enabled && invert == other.invert;
    }
    constexpr bool operator!=(const ClampSettings &other) const { return !(*this == other); }

    ClampPreset preset() const;
    void applyPreset(ClampPreset preset);
    static void formatSensitivity(uint16_t tenthMvPerA, char *output, size_t capacity);
};

class Clamp {
public:
    // True when `packet` is a DC or AC voltage reading (V or mV) that a current clamp can scale.
    static bool applies(const Result &packet);
    // Converts a voltage Result into a current Result using `settings`.
    static Result convert(const Result &packet, const ClampSettings &settings);
};
} // namespace openosc::dmm
