#include "openosc/application/controller.hpp"
#include "openosc/acquisition/probe_compensation.hpp"
#include "openosc/acquisition/ranges.hpp"
#include "openosc/generator/waveform.hpp"
#include "openosc/i18n/text.hpp"
#include "openosc/platform/input.hpp"
#include "openosc/ui/editors/probe_compensation_properties.hpp"
#include "openosc/ui/editors/scope_actions.hpp"

namespace openosc {
namespace {
struct ProbeCompSession {
    scope::ProbeCompensation analyzer;
    ScopeRequest savedScope;
    generator::Settings savedGenerator;
    bool savedGeneratorOn = false;
    bool active = false;
    uint32_t lastDrawAt = 0;
    scope::ProbeCompensation::Status lastStatus = scope::ProbeCompensation::Status::Waiting;
};

ProbeCompSession &probeComp() {
    static ProbeCompSession session;
    return session;
}

ScopeRequest compensationRequest(unsigned channel, bool tenX) {
    ScopeRequest r;
    const unsigned ch = channel & 1;
    r.timebaseNs = 500000; // 500 us/div: 5 full 1 kHz cycles across 10 divisions
    r.recordPoints = scope::RecordBudget::Default;
    r.rollAuto = false;
    r.longerRecord = false;
    r.frontend.enabled[0] = ch == 0;
    r.frontend.enabled[1] = ch == 1;
    r.frontend.coupling[0] = r.frontend.coupling[1] = scope::Coupling::Dc;
    // Shift 0 V down by ~1.5 div so a unipolar 0..3.0 V 1 kHz PWM square wave is centered on
    // the ADC (-1.5..+1.5 div at 1 V/div) and trigger level 0 sits at the +1.5 V midpoint.
    r.frontend.position[0] = r.frontend.position[1] = 110;
    unsigned rangeIdx = 0;
    // 1 V/div at the probe tip fits 0..3.3 V with generous overshoot headroom:
    // 100 mV/div physical range for 10:1, 1000 mV/div physical range for 1:1.
    scope::VoltageRanges::index(tenX ? 100 : 1000, rangeIdx);
    r.frontend.range[0] = r.frontend.range[1] = rangeIdx;
    r.probeNumerator[0] = r.probeNumerator[1] = tenX ? 10 : 1;
    r.probeDenominator[0] = r.probeDenominator[1] = 1;
    r.trigger = {};
    r.trigger.channel = scope::Channel(ch);
    r.trigger.edge = scope::Edge::Rising;
    r.trigger.mode = scope::TriggerMode::Auto;
    r.trigger.level = 0;
    r.trigger.reject = true;
    return r;
}
} // namespace

void ApplicationController::openProbeCompensation(uint32_t now) {
    if (autoBusy() || state_.mode != MeasurementMode::Oscilloscope || data_.zeroBusy()) {
        view_.notify(Tooltip::Unavailable, tr(TextId::MsgSelectScopeFirst), now);
        return;
    }
    auto &s = probeComp();
    s.savedScope = data_.scopeRequest();
    s.savedGenerator = data_.generator().settings();
    s.savedGeneratorOn = data_.generator().enabled();

    if (data_.scopeHeld()) data_.holdScope(false);
    const unsigned ch = selectedChannel_ & 1;
    s.analyzer.reset(ch, true);
    s.lastDrawAt = now;
    s.lastStatus = scope::ProbeCompensation::Status::Waiting;

    if (!data_.generator().configure(generator::referenceSettings()) || !data_.generator().enable()) {
        // Restore generator if start failed.
        if (!s.savedGeneratorOn) data_.generator().disable();
        data_.generator().configure(s.savedGenerator);
        view_.notify(Tooltip::Unavailable, tr(TextId::ProbeCompGenUnavailable), now);
        return;
    }

    if (!data_.configureScope(compensationRequest(ch, true))) {
        if (!s.savedGeneratorOn) data_.generator().disable();
        data_.generator().configure(s.savedGenerator);
        view_.notify(Tooltip::Unavailable, tr(TextId::MsgFinishDataTransferFirst), now);
        return;
    }

    s.active = true;
    const ui::ProbeCompensationProperties rows(s.analyzer, view_.channelView());
    openPanel(Panel::ProbeCompensation, rows, ui::ProbeCompensationProperties::Done);
    view_.notify(Tooltip::Usage, tr(TextId::ProbeCompIntroToast), now);
}

void ApplicationController::finishProbeCompensation(uint32_t now, bool returnToAnalyze) {
    auto &s = probeComp();
    if (s.active) {
        if (!s.savedGeneratorOn) data_.generator().disable();
        data_.generator().configure(s.savedGenerator);
        if (s.savedGeneratorOn) data_.generator().enable();
        data_.configureScope(s.savedScope);
        s.active = false;
    }
    panel_ = Panel::None;
    dataRefresh_ = true;
    if (returnToAnalyze) {
        openPanel(Panel::Analyze, ui::ScopeActions(view_.waveform().options()), analyzeRow_);
    }
}

void ApplicationController::probeCompensationKeys(uint32_t keys, uint32_t now) {
    if (!keys) return;
    auto &s = probeComp();
    ui::ProbeCompensationProperties rows(s.analyzer, view_.channelView());
    using Outcome = ui::PropertyNavigator::Outcome;
    const auto outcome = (keys & Keypad::Mode) ? Outcome::Back : navigator_.keys(keys, rows);
    if (outcome == Outcome::Back ||
        (outcome == Outcome::Activate && navigator_.row() == ui::ProbeCompensationProperties::Done)) {
        finishProbeCompensation(now, !(keys & Keypad::Mode));
        return;
    }
    if (outcome == Outcome::Changed) {
        s.analyzer.reset(rows.channel(), rows.tenX());
        s.lastStatus = scope::ProbeCompensation::Status::Waiting;
        data_.configureScope(compensationRequest(rows.channel(), rows.tenX()));
    }
    view_.properties(ui::ProbeCompensationProperties(s.analyzer, view_.channelView()), navigator_);
}

void ApplicationController::serviceProbeCompensationUi(uint32_t now) {
    if (panel_ != Panel::ProbeCompensation) return;
    if (shutdown_ != Shutdown::None || recoveryPending_) {
        finishProbeCompensation(now, false);
        return;
    }
    auto &s = probeComp();
    bool updated = false;
    {
        scope::FrameLease lease;
        if (data_.acquireScope(lease)) updated = s.analyzer.take(lease.view());
    }
    if (!updated) return;
    const auto status = s.analyzer.reading().status;
    if (status != s.lastStatus || uint32_t(now - s.lastDrawAt) >= 250) {
        s.lastStatus = status;
        s.lastDrawAt = now;
        view_.properties(ui::ProbeCompensationProperties(s.analyzer, view_.channelView()), navigator_);
    }
}
} // namespace openosc
