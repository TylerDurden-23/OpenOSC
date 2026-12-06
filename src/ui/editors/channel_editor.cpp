#include "openosc/ui/editors/scope_editor.hpp"
#include "openosc/i18n/text.hpp"
#include "openosc/acquisition/current_probe.hpp"
#include "openosc/acquisition/probe_attenuation.hpp"
#include "openosc/ui/scope/format.hpp"
#include "openosc/settings/color_value.hpp"
#include <algorithm>
#include <cstdio>
#include <cstdlib>

namespace openosc::ui {
PropertyKind ChannelEditor::kind(unsigned row) const {
    const bool amps = request_.probeUnit[channel_] == scope::ProbeUnit::Amps;
    switch (row) {
    case Enabled: case Invert: return PropertyKind::Toggle;
    case Zero: return PropertyKind::Number;
    case Turns: case ZeroOffset: return amps ? PropertyKind::Number : PropertyKind::Info;
    default: return PropertyKind::Choice;
    }
}
TextId ChannelEditor::nameId(unsigned row) const {
    static constexpr TextId names[] = {
        TextId::Channel, TextId::Enabled, TextId::Coupling, TextId::ProbeUnit, TextId::Probe,
        TextId::ProbeTurns, TextId::ProbeZeroOffset, TextId::ChannelLowPass, TextId::ScalePerDivision,
        TextId::AnalogZero, TextId::Invert, TextId::TraceBrightness, TextId::Density
    };
    if (row == DensityDetail)
        return plot_.channels[channel_].grade == plot::Grade::Colors ? TextId::DensityDuration : TextId::DensityColor;
    return row < DensityDetail ? names[row] : TextId::Count;
}
unsigned ChannelEditor::options(unsigned row) const {
    switch (row) {
    case Channel: case Coupling: case Enabled: case Invert: case Unit: return 2;
    case Probe:
        return request_.probeUnit[channel_] == scope::ProbeUnit::Amps
                   ? scope::CurrentProbe::Count
                   : scope::ProbeAttenuation::Count;
    case Filter: return unsigned(scope::LowPassFilter::Count);
    case Scale: return scope::VoltageRanges::Count;
    case TraceBrightness: return plot::Brightness::choices(plot::Brightness::LowestTrace);
    case Density: return 3;
    case DensityDetail:
        if (plot_.channels[channel_].grade == plot::Grade::Colors) return plot::DensityDuration::Count;
        return plot_.channels[channel_].grade == plot::Grade::Mono ? 1 + ColorCatalog::Swatches : 0;
    default: return 0;
    }
}
unsigned ChannelEditor::option(unsigned row) const {
    const auto &f = request_.frontend;
    switch (row) {
    case Channel: return channel_;
    case Enabled: return f.enabled[channel_];
    case Coupling: return unsigned(f.coupling[channel_]);
    case Unit: return unsigned(request_.probeUnit[channel_]);
    case Probe:
        if (request_.probeUnit[channel_] == scope::ProbeUnit::Amps)
            return scope::CurrentProbe::index(request_.probeNumerator[channel_]);
        // A ratio outside the list (an older setting) is none of the options until one is chosen.
        for (unsigned i = 0; i < scope::ProbeAttenuation::Count; ++i)
            if (request_.probeDenominator[channel_] == 1 && request_.probeNumerator[channel_] == scope::ProbeAttenuation::Values[i]) return i;
        return scope::ProbeAttenuation::Count;
    case Filter: return unsigned(plot_.channels[channel_].filter);
    case Scale: return f.range[channel_];
    case Invert: return plot_.channels[channel_].invert;
    case TraceBrightness: return plot::Brightness::choice(plot_.channels[channel_].brightness, plot::Brightness::LowestTrace);
    case Density: return unsigned(plot_.channels[channel_].grade);
    case DensityDetail: {
        const auto &channel = plot_.channels[channel_];
        if (channel.grade == plot::Grade::Colors) return channel.densityDuration;
        const uint8_t color = channel.gradeColor;
        return color == plot::ChannelOptions::InheritColor ? 0 : 1U + color;
    }
    default: return 0;
    }
}
void ChannelEditor::optionName(unsigned row, unsigned index, char *output, size_t capacity) const {
    switch (row) {
    case Channel: std::snprintf(output, capacity, "%s", view_.inputLabel(index)); break;
    case Coupling: std::snprintf(output, capacity, "%s", index ? "AC" : "DC"); break;
    case Unit: std::snprintf(output, capacity, "%s", index ? "A" : "V"); break;
    case Probe:
        if (request_.probeUnit[channel_] == scope::ProbeUnit::Amps) {
            std::snprintf(output, capacity, "%s", scope::CurrentProbe::Labels[index % scope::CurrentProbe::Count]);
        } else {
            std::snprintf(output, capacity, "%lu:1", (unsigned long)scope::ProbeAttenuation::Values[index % scope::ProbeAttenuation::Count]);
        }
        break;
    case Filter:
        if (!index) i18n::copy(output, capacity, TextId::Off);
        else std::snprintf(output, capacity, "%s", scope::CurrentProbe::FilterLabels[index % unsigned(scope::LowPassFilter::Count)]);
        break;
    case Scale:
        plot::Format::quantity(scope::AnalogFrontend::millivoltsForRange(index) / 1000.0 *
            request_.probeNumerator[channel_] / request_.probeDenominator[channel_],
            request_.probeUnit[channel_] == scope::ProbeUnit::Amps ? "A" : "V", output, capacity);
        break;
    case TraceBrightness: { // A value between the steps (options()) as it is.
        const unsigned percent = index < options(row) ? plot::Brightness::percent(index, plot::Brightness::LowestTrace)
                                                      : plot_.channels[channel_].brightness;
        std::snprintf(output, capacity, "%u%%", percent);
        break;
    }
    case Density: {
        static constexpr TextId grades[] = {TextId::Off, TextId::DensityColors, TextId::DensityMono};
        i18n::copy(output, capacity, grades[index % 3]);
        break;
    }
    case DensityDetail:
        if (plot_.channels[channel_].grade == plot::Grade::Colors) {
            if (index >= plot::DensityDuration::Count) {
                PropertyList::optionName(row, index, output, capacity);
                break;
            }
            const unsigned tenths = plot::DensityDuration::Tenths[index];
            if (!tenths) i18n::copy(output, capacity, TextId::Auto);
            else if (tenths < 10) std::snprintf(output, capacity, "0.%u s", tenths);
            else std::snprintf(output, capacity, "%u s", tenths / 10);
        } else i18n::copy(output, capacity, index ? ColorCatalog::swatch(index - 1).name : TextId::Channel);
        break;
    default: PropertyList::optionName(row, index, output, capacity); break;
    }
}
bool ChannelEditor::optionSwatch(unsigned row, unsigned option, uint32_t &rgb) const {
    if (row != DensityDetail || plot_.channels[channel_].grade != plot::Grade::Mono ||
        !option || option > ColorCatalog::Swatches) return false;
    rgb = ColorCatalog::swatch(option - 1).rgb;
    return true;
}
void ChannelEditor::value(unsigned row, char *output, size_t capacity) const {
    const auto &f = request_.frontend;
    const bool amps = request_.probeUnit[channel_] == scope::ProbeUnit::Amps;
    switch (row) {
    case Enabled: {
        // Shows where the record memory goes: this channel's points, or what the other one gets.
        char points[16];
        plot::Format::points(request_.depth(), points, sizeof points);
        if (f.enabled[channel_]) i18n::format<TextId::ChannelOnPoints>(output, capacity, points);
        else i18n::format<TextId::ChannelOffOtherPoints>(output, capacity, i18n::Integer(long(view_.number(channel_ ^ 1))), points);
        break;
    }
    case Probe:
        if (amps) {
            scope::CurrentProbe::formatSensitivity(request_.probeNumerator[channel_], 1, output, capacity);
        } else {
            std::snprintf(output, capacity, "%lu:%lu", (unsigned long)request_.probeNumerator[channel_],
                          (unsigned long)request_.probeDenominator[channel_]);
        }
        break;
    case Turns:
        if (amps) std::snprintf(output, capacity, "%lu", (unsigned long)request_.probeDenominator[channel_]);
        else std::snprintf(output, capacity, "--");
        break;
    case ZeroOffset:
        if (amps) {
            const int v = request_.probeZeroDeciCodes[channel_];
            const unsigned absV = unsigned(std::abs(v));
            std::snprintf(output, capacity, "%s%u.%u", v < 0 ? "-" : (v > 0 ? "+" : ""), absV / 10, absV % 10);
        } else {
            std::snprintf(output, capacity, "--");
        }
        break;
    case Zero: std::snprintf(output, capacity, "%d/160", f.position[channel_]); break;
    default: PropertyList::value(row, output, capacity); break;
    }
}
int32_t ChannelEditor::number(unsigned row) const {
    if (row == Zero) return request_.frontend.position[channel_];
    if (row == Turns) return int32_t(request_.probeDenominator[channel_]);
    if (row == ZeroOffset) return request_.probeZeroDeciCodes[channel_];
    return 0;
}
void ChannelEditor::setNumber(unsigned row, int32_t value) {
    if (row == Zero) {
        request_.frontend.position[channel_] = std::clamp<int32_t>(value, 0, 160);
    } else if (row == Turns && request_.probeUnit[channel_] == scope::ProbeUnit::Amps) {
        request_.probeDenominator[channel_] = uint32_t(std::clamp<int32_t>(value, 1, int32_t(scope::CurrentProbe::MaxTurns)));
    } else if (row == ZeroOffset && request_.probeUnit[channel_] == scope::ProbeUnit::Amps) {
        request_.probeZeroDeciCodes[channel_] = int16_t(std::clamp<int32_t>(
            value, scope::CurrentProbe::MinZeroDeciCodes, scope::CurrentProbe::MaxZeroDeciCodes));
    }
}
bool ChannelEditor::choose(unsigned row, unsigned index) {
    notice_ = nullptr;
    if (index >= options(row)) return false;
    if (row == Unit) {
        const auto next = scope::ProbeUnit(index);
        if (next != request_.probeUnit[channel_]) {
            request_.probeUnit[channel_] = next;
            if (next == scope::ProbeUnit::Amps) {
                if (scope::CurrentProbe::index(request_.probeNumerator[channel_]) >= scope::CurrentProbe::Count)
                    request_.probeNumerator[channel_] = scope::CurrentProbe::Numerators[0]; // 1 mV/A
                request_.probeDenominator[channel_] = std::clamp<uint32_t>(
                    request_.probeDenominator[channel_], 1, scope::CurrentProbe::MaxTurns);
            } else {
                request_.probeDenominator[channel_] = 1;
                request_.probeZeroDeciCodes[channel_] = 0;
                if (!scope::ProbeAttenuation::contains(double(request_.probeNumerator[channel_])))
                    request_.probeNumerator[channel_] = 1;
            }
        }
        return true;
    }
    if (row == Probe) {
        if (request_.probeUnit[channel_] == scope::ProbeUnit::Amps) {
            request_.probeNumerator[channel_] = scope::CurrentProbe::Numerators[index];
        } else {
            request_.probeNumerator[channel_] = scope::ProbeAttenuation::Values[index];
            request_.probeDenominator[channel_] = 1;
        }
        return true;
    }
    if (row == Filter) { plot_.channels[channel_].filter = scope::LowPassFilter(index); return true; }
    if (row == Scale) { request_.frontend.range[channel_] = index; return true; }
    if (row == TraceBrightness) { plot_.channels[channel_].brightness = plot::Brightness::percent(index, plot::Brightness::LowestTrace); return true; }
    if (row == Density) { plot_.channels[channel_].grade = plot::Grade(index); return true; }
    if (row == DensityDetail) {
        auto &channel = plot_.channels[channel_];
        if (channel.grade == plot::Grade::Colors) channel.densityDuration = uint8_t(index);
        else channel.gradeColor = index ? uint8_t(index - 1) : plot::ChannelOptions::InheritColor;
        return true;
    }
    return PropertyList::choose(row, index);
}
void ChannelEditor::adjust(unsigned row, int direction) {
    notice_ = nullptr;
    if (!direction) return;
    auto &frontend = request_.frontend;
    const unsigned other = channel_ ^ 1;
    switch (row) {
    case Channel: channel_ ^= 1; break;
    case Enabled:
        // The record memory stays the same total: switching a channel redistributes it.
        if (frontend.enabled[channel_] && plot_.mode == plot::Mode::XY && frontend.enabled[other]) { notice_ = tr(TextId::XyNeedsBoth); break; }
        if (!request_.setChannel(channel_, !frontend.enabled[channel_])) notice_ = tr(view_.slot(channel_) ? TextId::Ch2LastOn : TextId::Ch1LastOn);
        break;
    case Coupling: frontend.coupling[channel_] = scope::Coupling(unsigned(frontend.coupling[channel_]) ^ 1); break;
    case Zero: setNumber(Zero, number(Zero) + (direction > 0 ? 1 : -1)); break;
    case Turns: setNumber(Turns, number(Turns) + direction); break;
    case ZeroOffset: setNumber(ZeroOffset, number(ZeroOffset) + direction); break;
    case Invert: plot_.channels[channel_].invert = !plot_.channels[channel_].invert; break;
    default: break;
    }
}
} // namespace openosc::ui
