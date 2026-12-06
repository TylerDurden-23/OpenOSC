#include "openosc/measurement/dmm/clamp.hpp"
#include "openosc/data/decimal.hpp"
#include "openosc/measurement/dmm/function.hpp"
#include "openosc/measurement/dmm/resolution.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace openosc::dmm {
namespace {
struct PresetSpec {
    uint16_t sensitivityTenthMvPerA;
    uint16_t maxAmps;
};
constexpr PresetSpec Presets[] = {
    {10, 600},    // Bt605a: 1.0 mV/A, 600 A
    {100, 650},   // Mv10PerA: 10.0 mV/A, 650 A
    {1000, 65},   // Mv100PerA: 100.0 mV/A, 65 A
    {10000, 20},  // Mv1000PerA: 1000.0 mV/A (1 V/A), 20 A
};
static_assert(sizeof Presets / sizeof *Presets == size_t(ClampPreset::Custom), "one spec per built-in clamp preset");
} // namespace

ClampPreset ClampSettings::preset() const {
    for (size_t i = 0; i < size_t(ClampPreset::Custom); ++i) {
        if (sensitivityTenthMvPerA == Presets[i].sensitivityTenthMvPerA && maxAmps == Presets[i].maxAmps)
            return ClampPreset(i);
    }
    return ClampPreset::Custom;
}

void ClampSettings::applyPreset(ClampPreset preset) {
    if (size_t(preset) >= size_t(ClampPreset::Custom)) return;
    sensitivityTenthMvPerA = Presets[size_t(preset)].sensitivityTenthMvPerA;
    maxAmps = Presets[size_t(preset)].maxAmps;
}

void ClampSettings::formatSensitivity(uint16_t tenthMvPerA, char *output, size_t capacity) {
    if (!output || !capacity) return;
    if (tenthMvPerA == 10000) {
        std::snprintf(output, capacity, "1 V/A");
        return;
    }
    const unsigned whole = tenthMvPerA / 10;
    const unsigned frac = tenthMvPerA % 10;
    if (frac) std::snprintf(output, capacity, "%u.%u mV/A", whole, frac);
    else std::snprintf(output, capacity, "%u mV/A", whole);
}

bool Clamp::applies(const Result &packet) {
    return packet.primary.quantity == Quantity::Voltage && (packet.kind == Kind::Dc || packet.kind == Kind::Ac);
}

Result Clamp::convert(const Result &packet, const ClampSettings &settings) {
    Result result;
    result.sequence = packet.sequence;
    result.timestampUs = packet.timestampUs;
    result.packetHold = packet.packetHold;
    result.trueRms = packet.trueRms;
    result.kind = packet.kind;
    result.range = packet.range;
    result.peerRelative = packet.peerRelative;
    result.vfc = packet.vfc;
    result.secondary = packet.secondary;
    std::memcpy(result.secondaryText, packet.secondaryText, sizeof result.secondaryText);
    result.currentInput = false;
    result.clamp = true;
    const auto baseFunction = Functions::identify(packet);
    result.clampMillivolts = baseFunction == Function::MillivoltsDc || baseFunction == Function::MillivoltsAc;
    result.primary = {0, Quantity::Current, packet.primary.status};
    std::strcpy(result.unit, "A");
    std::strcpy(result.rawUnit, "A");
    std::strcpy(result.mainText, packet.primary.status == DataStatus::Overload ? "OL" : "--");

    if (!packet.primary.valid() || !settings.valid()) return result;

    double volts = packet.primary.si;
    if (packet.kind == Kind::Dc && !packet.peerRelative) volts -= settings.zeroOffsetVolts();
    double amps = volts / settings.sensitivityVoltsPerAmp();
    if (settings.invert && packet.kind == Kind::Dc) amps = -amps;

    if (!std::isfinite(amps) || (settings.maxAmps > 0 && std::fabs(amps) > double(settings.maxAmps))) {
        result.primary.status = DataStatus::Overload;
        result.primary.si = 0;
        std::strcpy(result.mainText, "OL");
        return result;
    }

    double vQuantum = Resolution::of(packet).quantum();
    if (!(vQuantum > 0)) vQuantum = 1e-4;
    const double iQuantum = vQuantum / settings.sensitivityVoltsPerAmp();

    bool useMilli = iQuantum < 1e-4 && std::fabs(amps) < 99.9995;
    const double factor = useMilli ? 1e-3 : 1.0;
    const char *unit = useMilli ? "mA" : "A";
    const double qUnit = iQuantum / factor;

    int decimals = int(std::lround(-std::log10(qUnit)));
    decimals = std::clamp(decimals, 0, 4);

    const double shown = amps / factor;
    while (decimals > 0) {
        double limit = 100000.0;
        for (int i = 0; i < decimals; ++i) limit /= 10.0;
        if (std::fabs(shown) < limit) break;
        --decimals;
    }

    result.primary.si = amps;
    result.primary.status = DataStatus::Ok;
    std::strcpy(result.unit, unit);
    std::strcpy(result.rawUnit, unit);
    result.decimals = uint8_t(decimals);

    double scale = 1.0;
    for (int i = 0; i < decimals; ++i) scale *= 10.0;
    result.rawMagnitude = unsigned(std::lround(std::fabs(shown) * scale));
    if (!Decimal::fixed(shown, result.decimals, result.mainText, sizeof result.mainText))
        std::snprintf(result.mainText, sizeof result.mainText, "--");
    return result;
}
} // namespace openosc::dmm
