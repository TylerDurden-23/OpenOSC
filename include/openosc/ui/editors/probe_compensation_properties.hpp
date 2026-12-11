#pragma once
#include "openosc/acquisition/probe_compensation.hpp"
#include "openosc/ui/editors/property_list.hpp"
#include "openosc/ui/scope/channel_view.hpp"

namespace openosc::ui {
// Guided 1 kHz probe compensation and self-test panel (Analyze > Probe compensation).
class ProbeCompensationProperties final : public PropertyList {
public:
    enum Row : unsigned { Channel, Probe, Status, Edge, Overshoot, Amplitude, Frequency, Done, Count };
    explicit ProbeCompensationProperties(const scope::ProbeCompensation &analyzer, plot::ChannelView view = {})
        : analyzer_(analyzer), view_(view), channel_(analyzer.channel()), tenX_(analyzer.tenX()) {}

    unsigned channel() const { return channel_; }
    bool tenX() const { return tenX_; }

    const char *title() const override { return tr(TextId::ProbeCompTitle); }
    const char *notice() const override;
    bool backgroundColor(uint32_t &rgb) const override;
    unsigned count() const override { return Count; }
    PropertyKind kind(unsigned row) const override;
    TextId nameId(unsigned row) const override;
    void value(unsigned row, char *output, size_t capacity) const override;
    unsigned options(unsigned row) const override;
    unsigned option(unsigned row) const override;
    void optionName(unsigned row, unsigned index, char *output, size_t capacity) const override;
    bool choose(unsigned row, unsigned index) override;

private:
    const scope::ProbeCompensation &analyzer_;
    plot::ChannelView view_;
    unsigned channel_ = 0;
    bool tenX_ = true;
};
} // namespace openosc::ui
