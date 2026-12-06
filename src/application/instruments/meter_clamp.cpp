#include "openosc/application/controller.hpp"

namespace openosc {
ui::MeterClampProperties ApplicationController::meterClamp() const {
    return ui::MeterClampProperties(prefs_.meter.clamp);
}
void ApplicationController::meterClampKeys(uint32_t keys, uint32_t now) {
    if (!keys) return;
    using Outcome = ui::PropertyNavigator::Outcome;
    const auto outcome = navigator_.keys(keys, clampEditor_);
    if (outcome == Outcome::Back) {
        meterEditor_ = meterProperties();
        openPanel(Panel::Meter, meterEditor_, ui::MeterProperties::CurrentClamp);
        return;
    }
    if (outcome == Outcome::Changed) applyMeterClamp(clampEditor_, now);
    view_.properties(clampEditor_, navigator_);
}
void ApplicationController::applyMeterClamp(const ui::MeterClampProperties &editor, uint32_t now) {
    auto &meter = prefs_.meter;
    if (!editor.settings().valid() || editor.settings() == meter.clamp) return;
    meter.clamp = editor.settings();
    data_.meter().configureClamp(meter.clamp, data_.nowUs());
    changed(now);
    dataRefresh_ = true;
}
} // namespace openosc
