#pragma once
#include "openosc/measurement/dmm/clamp.hpp"
#include "openosc/ui/editors/property_list.hpp"

namespace openosc::ui {
// Measurement > Current clamp: enables voltage-to-current scaling on V and mV ranges (COM+V)
// with built-in presets (starting with BT-605A at 1 mV/A, 600 A) and custom parameters.
class MeterClampProperties final : public PropertyList {
public:
    enum Row { Enabled, Preset, Sensitivity, MaxCurrent, ZeroOffset, Invert, Count };
    explicit MeterClampProperties(const dmm::ClampSettings &settings = {}) : settings_(settings) {}
    const dmm::ClampSettings &settings() const { return settings_; }
    const char *title() const override { return tr(TextId::CurrentClampTitle); }
    const char *notice() const override { return tr(TextId::CurrentClampNotice); }
    unsigned count() const override { return Count; }
    PropertyKind kind(unsigned row) const override;
    TextId nameId(unsigned row) const override;
    void value(unsigned row, char *output, size_t capacity) const override;
    unsigned options(unsigned row) const override;
    unsigned option(unsigned row) const override;
    void optionName(unsigned row, unsigned index, char *output, size_t capacity) const override;
    bool choose(unsigned row, unsigned index) override;
    void adjust(unsigned row, int steps) override { setNumber(row, number(row) + steps); }
    int coarseStep(unsigned row) const override;
    int32_t number(unsigned row) const override;
    void setNumber(unsigned row, int32_t value) override;

private:
    dmm::ClampSettings settings_;
};
} // namespace openosc::ui
