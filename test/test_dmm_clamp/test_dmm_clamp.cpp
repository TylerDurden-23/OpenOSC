#include <unity.h>
#include "openosc/measurement/dmm/clamp.hpp"
#include <cstring>

using namespace openosc;
using namespace openosc::dmm;

static Result voltagePacket(Kind kind, double volts, const char *unit, uint8_t decimals, const char *text) {
    Result r;
    r.sequence = 1;
    r.timestampUs = 1000;
    r.kind = kind;
    r.range = RangeMode::Auto;
    r.primary = {volts, Quantity::Voltage, DataStatus::Ok};
    r.decimals = decimals;
    std::strcpy(r.unit, unit);
    std::strcpy(r.rawUnit, unit);
    std::strcpy(r.mainText, text);
    return r;
}

void test_bt605a_defaults() {
    ClampSettings s;
    TEST_ASSERT_FALSE(s.enabled);
    TEST_ASSERT_EQUAL_UINT16(10, s.sensitivityTenthMvPerA);
    TEST_ASSERT_EQUAL_UINT16(600, s.maxAmps);
    TEST_ASSERT_EQUAL_INT16(0, s.zeroOffsetTenthMv);
    TEST_ASSERT_FALSE(s.invert);
    TEST_ASSERT_TRUE(s.valid());
    TEST_ASSERT_EQUAL(int(ClampPreset::Bt605a), int(s.preset()));
}

void test_bt605a_dc_and_ac_scaling() {
    ClampSettings s;
    s.enabled = true;

    // 45.2 mV on 250 mV range (0.01 mV resolution) -> 45.20 A
    const auto dcMv = voltagePacket(Kind::Dc, 0.0452, "mV", 2, "45.20");
    TEST_ASSERT_TRUE(Clamp::applies(dcMv));
    const auto outDc = Clamp::convert(dcMv, s);
    TEST_ASSERT_TRUE(outDc.clamp);
    TEST_ASSERT_TRUE(outDc.clampMillivolts);
    TEST_ASSERT_EQUAL(int(Quantity::Current), int(outDc.primary.quantity));
    TEST_ASSERT_EQUAL(int(DataStatus::Ok), int(outDc.primary.status));
    TEST_ASSERT_DOUBLE_WITHIN(1e-6, 45.2, outDc.primary.si);
    TEST_ASSERT_EQUAL_STRING("A", outDc.unit);
    TEST_ASSERT_EQUAL_STRING("45.20", outDc.mainText);

    // 450.5 mV on 2.5 V range (0.1 mV resolution) -> 450.5 A
    const auto acV = voltagePacket(Kind::Ac, 0.4505, "V", 4, "0.4505");
    const auto outAc = Clamp::convert(acV, s);
    TEST_ASSERT_TRUE(outAc.clamp);
    TEST_ASSERT_FALSE(outAc.clampMillivolts);
    TEST_ASSERT_DOUBLE_WITHIN(1e-6, 450.5, outAc.primary.si);
    TEST_ASSERT_EQUAL_STRING("A", outAc.unit);
    TEST_ASSERT_EQUAL_STRING("450.5", outAc.mainText);

    // Above 600 A limit -> Overload
    const auto over = voltagePacket(Kind::Dc, 0.6500, "V", 4, "0.6500");
    const auto outOver = Clamp::convert(over, s);
    TEST_ASSERT_EQUAL(int(DataStatus::Overload), int(outOver.primary.status));
    TEST_ASSERT_EQUAL_STRING("OL", outOver.mainText);
}

void test_offset_invert_and_custom_sensitivity() {
    ClampSettings s;
    s.enabled = true;
    s.applyPreset(ClampPreset::Mv100PerA); // 100 mV/A, 65 A
    s.zeroOffsetTenthMv = 5;               // +0.5 mV DC offset
    s.invert = true;

    // 10.5 mV - 0.5 mV = 10.0 mV -> 0.100 A = 100.00 mA, inverted -> -100.00 mA
    const auto dcMv = voltagePacket(Kind::Dc, 0.0105, "mV", 3, "10.500");
    const auto out = Clamp::convert(dcMv, s);
    TEST_ASSERT_EQUAL(int(DataStatus::Ok), int(out.primary.status));
    TEST_ASSERT_DOUBLE_WITHIN(1e-6, -0.1, out.primary.si);
    TEST_ASSERT_EQUAL_STRING("mA", out.unit);
    TEST_ASSERT_EQUAL_STRING("-100.00", out.mainText);
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_bt605a_defaults);
    RUN_TEST(test_bt605a_dc_and_ac_scaling);
    RUN_TEST(test_offset_invert_and_custom_sensitivity);
    return UNITY_END();
}
