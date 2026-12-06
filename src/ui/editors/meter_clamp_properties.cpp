#include "openosc/ui/editors/meter_clamp_properties.hpp"
#include "openosc/i18n/utf8.hpp"
#include <algorithm>
#include <cstdio>
#include <cstdlib>

namespace openosc::ui {
namespace {
using Clamp = dmm::ClampSettings;
}
PropertyKind MeterClampProperties::kind(unsigned row) const {
    switch (row) {
    case Preset: return PropertyKind::Choice;
    case Sensitivity: case MaxCurrent: case ZeroOffset: return PropertyKind::Number;
    default: return PropertyKind::Toggle;
    }
}
TextId MeterClampProperties::nameId(unsigned row) const {
    static constexpr TextId names[] = {TextId::Enabled, TextId::Preset, TextId::CurrentClampSensitivity,
                                       TextId::CurrentClampMaxCurrent, TextId::CurrentClampZeroOffset, TextId::Invert};
    return row < Count ? names[row] : TextId::Count;
}
void MeterClampProperties::value(unsigned row, char *output, size_t capacity) const {
    if (row == Sensitivity) {
        Clamp::formatSensitivity(settings_.sensitivityTenthMvPerA, output, capacity);
    } else if (row == MaxCurrent) {
        if (!settings_.maxAmps) i18n::copy(output, capacity, TextId::Off);
        else std::snprintf(output, capacity, "%u A", unsigned(settings_.maxAmps));
    } else if (row == ZeroOffset) {
        const int v = settings_.zeroOffsetTenthMv;
        const unsigned absV = unsigned(std::abs(v));
        std::snprintf(output, capacity, "%s%u.%u mV", v < 0 ? "-" : (v > 0 ? "+" : ""), absV / 10, absV % 10);
    } else {
        PropertyList::value(row, output, capacity);
    }
}
unsigned MeterClampProperties::options(unsigned row) const {
    return row == Preset ? unsigned(dmm::ClampPreset::Count) : PropertyList::options(row);
}
unsigned MeterClampProperties::option(unsigned row) const {
    if (row == Enabled) return settings_.enabled;
    if (row == Invert) return settings_.invert;
    if (row == Preset) return unsigned(settings_.preset());
    return 0;
}
void MeterClampProperties::optionName(unsigned row, unsigned index, char *output, size_t capacity) const {
    if (row != Preset) {
        PropertyList::optionName(row, index, output, capacity);
        return;
    }
    switch (dmm::ClampPreset(index)) {
    case dmm::ClampPreset::Bt605a: utf8::copy(output, capacity, "BT-605A"); break;
    case dmm::ClampPreset::Mv10PerA: utf8::copy(output, capacity, "10 mV/A"); break;
    case dmm::ClampPreset::Mv100PerA: utf8::copy(output, capacity, "100 mV/A"); break;
    case dmm::ClampPreset::Mv1000PerA: utf8::copy(output, capacity, "1 V/A"); break;
    case dmm::ClampPreset::Custom: i18n::copy(output, capacity, TextId::LevelCustom); break;
    default: utf8::copy(output, capacity, ""); break;
    }
}
bool MeterClampProperties::choose(unsigned row, unsigned index) {
    if (index >= options(row)) return false;
    if (row == Enabled) settings_.enabled = index != 0;
    else if (row == Invert) settings_.invert = index != 0;
    else if (row == Preset) settings_.applyPreset(dmm::ClampPreset(index));
    else return false;
    return true;
}
int MeterClampProperties::coarseStep(unsigned row) const {
    if (row == Sensitivity) {
        if (settings_.sensitivityTenthMvPerA >= 1000) return 1000;
        if (settings_.sensitivityTenthMvPerA >= 100) return 100;
        return 10;
    }
    if (row == MaxCurrent) return 50;
    return 10;
}
int32_t MeterClampProperties::number(unsigned row) const {
    if (row == Sensitivity) return settings_.sensitivityTenthMvPerA;
    if (row == MaxCurrent) return settings_.maxAmps;
    if (row == ZeroOffset) return settings_.zeroOffsetTenthMv;
    return 0;
}
void MeterClampProperties::setNumber(unsigned row, int32_t value) {
    if (row == Sensitivity) {
        settings_.sensitivityTenthMvPerA = uint16_t(std::clamp<int32_t>(value, Clamp::MinSensitivity, Clamp::MaxSensitivity));
    } else if (row == MaxCurrent) {
        settings_.maxAmps = uint16_t(std::clamp<int32_t>(value, Clamp::MinMaxAmps, Clamp::MaxMaxAmps));
    } else if (row == ZeroOffset) {
        settings_.zeroOffsetTenthMv = int16_t(std::clamp<int32_t>(value, Clamp::MinZeroOffset, Clamp::MaxZeroOffset));
    }
}
} // namespace openosc::ui
