#include <unity.h>
#include "Arduino.h"
#undef NATIVE_BUILD
#include "temp_manager.cpp"

static TempManager probes;
void setUp() {
    fakeNow = 0;
    adc = {};
    probes = TempManager();
    TEST_ASSERT_TRUE(probes.begin());
}
void tearDown() {}

static void finish(uint8_t channel, int16_t value) {
    TEST_ASSERT_EQUAL_HEX16(MUX_BY_CHANNEL[channel], adc.mux);
    TEST_ASSERT_FALSE(adc.continuous);
    fakeNow += 8;
    adc.ready = true;
    adc.value = value;
    probes.update();
    adc.ready = false;
}

void test_scan_yields_and_reports_pit_fault_before_meat_readings() {
    fakeNow = 1000;
    probes.update();
    TEST_ASSERT_EQUAL_INT(1, adc.starts);
    TEST_ASSERT_EQUAL_INT(0, adc.polls);
    fakeNow += 8;
    probes.update();
    TEST_ASSERT_EQUAL_INT(1, adc.polls);
    TEST_ASSERT_EQUAL_INT(0, adc.reads);
    finish(3, 26400);
    finish(0, 13200);
    TEST_ASSERT_TRUE(probes.isConnected(PROBE_PIT));
    finish(1, 13200);
    finish(2, 26400);
    TEST_ASSERT_TRUE(probes.isConnected(PROBE_MEAT1));
    TEST_ASSERT_FALSE(probes.isConnected(PROBE_MEAT2));
    fakeNow = 1999;
    probes.update();
    TEST_ASSERT_EQUAL_INT(4, adc.starts);
    ++fakeNow;
    probes.update();
    finish(3, 24000);
    finish(0, 24000);
    TEST_ASSERT_FALSE(probes.isConnected(PROBE_PIT));
    TEST_ASSERT_EQUAL_INT(6, adc.reads);
}

void test_stalled_conversion_invalidates_readings_and_retries_after_wrap() {
    fakeNow = UINT32_MAX - 24;
    probes.update();
    finish(3, 26400);
    finish(0, 13200);
    TEST_ASSERT_TRUE(probes.isConnected(PROBE_PIT));
    fakeNow += 100;
    probes.update();
    TEST_ASSERT_FALSE(probes.isConnected(PROBE_PIT));
    TEST_ASSERT_EQUAL_INT(2, adc.reads);
    fakeNow += 884;
    probes.update();
    finish(3, 26400);
    finish(0, 13200);
    TEST_ASSERT_TRUE(probes.isConnected(PROBE_PIT));
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_scan_yields_and_reports_pit_fault_before_meat_readings);
    RUN_TEST(test_stalled_conversion_invalidates_readings_and_retries_after_wrap);
    return UNITY_END();
}
