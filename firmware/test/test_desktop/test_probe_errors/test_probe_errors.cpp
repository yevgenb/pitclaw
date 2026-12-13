#include <unity.h>
#include "error_manager.h"
#include "error_manager.cpp"

static ErrorManager errors;
static ProbeState probes[3];
void setUp() {
    errors = ErrorManager();
    probes[0] = {true,false,false,250};
    probes[1] = probes[2] = {false,true,false,0};
}
void tearDown() {}
static void update() { errors.update(250,0,probes); }
void optional_meat_probes_are_not_errors() {
    update(); TEST_ASSERT_EQUAL_UINT8(0,errors.getErrorCount());
    probes[1]={true,false,false,160}; update();
    probes[1]={false,true,false,0}; update();
    TEST_ASSERT_EQUAL_UINT8(0,errors.getErrorCount());
}
void all_probes_unplugged_are_quiet() {
    probes[0]={false,true,false,0}; update();
    TEST_ASSERT_EQUAL_UINT8(0,errors.getErrorCount());
    TEST_ASSERT_EQUAL_UINT8(0,errors.probeErrorMask());
}
void meat_shorts_are_faults_and_unplugging_clears_them() {
    probes[1]=probes[2]={false,false,true,0}; update();
    TEST_ASSERT_EQUAL_UINT8(2,errors.getErrorCount());
    TEST_ASSERT_TRUE(errors.hasError(ErrorCode::PROBE_SHORT));
    probes[1]=probes[2]={false,true,false,0}; update();
    TEST_ASSERT_EQUAL_UINT8(0,errors.getErrorCount());
}
void pit_short_stays_visible() {
    probes[0]={false,false,true,0}; update();
    TEST_ASSERT_EQUAL_UINT8(1,errors.getErrorCount());
    TEST_ASSERT_TRUE(errors.hasError(ErrorCode::PROBE_SHORT));
}
void only_shorted_channels_appear_in_the_banner() {
    for(uint8_t i=0;i<3;++i) {
        probes[i] = {false,false,true,0};
        update();
        TEST_ASSERT_EQUAL_UINT8(1u << i, errors.probeErrorMask());
        probes[i] = {false,true,false,0};
        update();
        TEST_ASSERT_EQUAL_UINT8(0,errors.probeErrorMask());
        TEST_ASSERT_EQUAL_UINT8(0,errors.getErrorCount());
    }
}
int main() {
    UNITY_BEGIN();
    RUN_TEST(optional_meat_probes_are_not_errors); RUN_TEST(all_probes_unplugged_are_quiet);
    RUN_TEST(meat_shorts_are_faults_and_unplugging_clears_them); RUN_TEST(pit_short_stays_visible);
    RUN_TEST(only_shorted_channels_appear_in_the_banner);
    return UNITY_END();
}
