#include "openosc/ui/editors/probe_compensation_properties.hpp"
#include "openosc/data/decimal.hpp"
#include "openosc/i18n/text.hpp"
#include "openosc/ui/scope/format.hpp"
#include <cmath>
#include <cstdio>

namespace openosc::ui {
namespace {
using Status = scope::ProbeCompensation::Status;
}

const char *ProbeCompensationProperties::notice() const {
    const auto &r = analyzer_.reading();
    if (r.probeMismatch && r.valid) return tr(TextId::ProbeCompCheckSwitch);
    switch (r.status) {
    case Status::Clipped: return tr(TextId::ProbeCompClippedNotice);
    case Status::WrongFrequency: return tr(TextId::ProbeCompWrongFreqNotice);
    case Status::OverCompensated: return tr(TextId::ProbeCompOverNotice);
    case Status::UnderCompensated: return tr(TextId::ProbeCompUnderNotice);
    case Status::Flat: return tr(TextId::ProbeCompFlatNotice);
    default: return tr(TextId::ProbeCompConnectNotice);
    }
}

bool ProbeCompensationProperties::backgroundColor(uint32_t &rgb) const {
    constexpr uint32_t GreenBg = 0x115226;  // Flat / compensated
    constexpr uint32_t YellowBg = 0x6E5008; // Close to compensated
    constexpr uint32_t RedBg = 0x6B1414;    // Way out / clipped / mismatch
    constexpr double CloseEdgePercent = 8.0;
    constexpr double CloseOvershootPercent = 12.0;

    const auto &r = analyzer_.reading();
    if (r.status == Status::Waiting) return false;
    if (r.status == Status::Clipped || r.status == Status::WrongFrequency || (r.probeMismatch && r.valid)) {
        rgb = RedBg;
        return true;
    }
    if (r.status == Status::Flat) {
        rgb = GreenBg;
        return true;
    }
    if (std::fabs(r.edgeDeltaPercent) <= CloseEdgePercent && r.overshootPercent <= CloseOvershootPercent) {
        rgb = YellowBg;
        return true;
    }
    rgb = RedBg;
    return true;
}

PropertyKind ProbeCompensationProperties::kind(unsigned row) const {
    switch (row) {
    case Channel: case Probe: return PropertyKind::Choice;
    case Done: return PropertyKind::Action;
    default: return PropertyKind::Info;
    }
}

TextId ProbeCompensationProperties::nameId(unsigned row) const {
    using T = TextId;
    static constexpr T names[] = {
        T::Channel, T::Probe, T::ProbeCompStatus, T::ProbeCompEdge,
        T::ProbeCompOvershoot, T::ProbeCompAmplitude, T::ProbeCompFrequency, T::ProbeCompDone
    };
    static_assert(sizeof names / sizeof *names == Count);
    return row < Count ? names[row] : T::Count;
}

unsigned ProbeCompensationProperties::options(unsigned row) const {
    return (row == Channel || row == Probe) ? 2 : 0;
}

unsigned ProbeCompensationProperties::option(unsigned row) const {
    if (row == Channel) return channel_;
    if (row == Probe) return tenX_ ? 0 : 1;
    return 0;
}

void ProbeCompensationProperties::optionName(unsigned row, unsigned index, char *output, size_t capacity) const {
    if (row == Channel) std::snprintf(output, capacity, "%s", view_.inputLabel(index));
    else if (row == Probe) std::snprintf(output, capacity, "%s", index ? "1:1" : "10:1");
    else PropertyList::optionName(row, index, output, capacity);
}

bool ProbeCompensationProperties::choose(unsigned row, unsigned index) {
    if (index >= options(row)) return false;
    if (row == Channel) { channel_ = index & 1; return true; }
    if (row == Probe) { tenX_ = index == 0; return true; }
    return false;
}

void ProbeCompensationProperties::value(unsigned row, char *output, size_t capacity) const {
    if (!output || !capacity) return;
    const auto &r = analyzer_.reading();
    char num[20];
    switch (row) {
    case Status:
        if (r.probeMismatch && r.valid) i18n::copy(output, capacity, TextId::ProbeCompMismatch);
        else switch (r.status) {
        case Status::Clipped: i18n::copy(output, capacity, TextId::ProbeCompClipped); break;
        case Status::WrongFrequency: i18n::copy(output, capacity, TextId::ProbeCompWrongFreq); break;
        case Status::OverCompensated: i18n::copy(output, capacity, TextId::ProbeCompOver); break;
        case Status::UnderCompensated: i18n::copy(output, capacity, TextId::ProbeCompUnder); break;
        case Status::Flat: i18n::copy(output, capacity, TextId::ProbeCompFlat); break;
        default: i18n::copy(output, capacity, TextId::ProbeCompWaiting); break;
        }
        break;
    case Edge:
        if (!r.valid) std::snprintf(output, capacity, "--");
        else {
            Decimal::fixed(r.edgeDeltaPercent, 1, num, sizeof num);
            std::snprintf(output, capacity, "%s%s%%", r.edgeDeltaPercent > 0 ? "+" : "", num);
        }
        break;
    case Overshoot:
        if (!r.valid) std::snprintf(output, capacity, "--");
        else {
            Decimal::fixed(r.overshootPercent, 1, num, sizeof num);
            std::snprintf(output, capacity, "%s%%", num);
        }
        break;
    case Amplitude:
        if (!r.valid || !(r.spanVolts > 0)) std::snprintf(output, capacity, "--");
        else plot::Format::quantity(r.spanVolts, "V", output, capacity, 3);
        break;
    case Frequency:
        if (r.frequencyHz > 0) plot::Format::quantity(r.frequencyHz, "Hz", output, capacity, 3);
        else std::snprintf(output, capacity, "--");
        break;
    case Done:
        output[0] = 0;
        break;
    default:
        PropertyList::value(row, output, capacity);
        break;
    }
}
} // namespace openosc::ui
