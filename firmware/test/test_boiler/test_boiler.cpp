#include <unity.h>

#include "boiler_controller.h"

using namespace fervet;

void setUp() {}
void tearDown() {}

void test_opentherm_f88_codec() {
    TEST_ASSERT_EQUAL_HEX16(0x3780, encode_f88(55.5f));
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 55.5f, decode_f88(0x3780));

    TEST_ASSERT_EQUAL_HEX16(0x0000, encode_f88(0.0f));
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 0.0f, decode_f88(0x0000));

    uint16_t neg = encode_f88(-10.25f);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, -10.25f, decode_f88(neg));

    // Clamp extreme values cleanly
    TEST_ASSERT_FLOAT_WITHIN(0.05f, 127.99f, decode_f88(encode_f88(250.0f)));
    TEST_ASSERT_FLOAT_WITHIN(0.05f, -128.0f, decode_f88(encode_f88(-250.0f)));
}

void test_opentherm_frame_encode_decode_and_parity() {
    uint32_t frame = encode_opentherm_frame(OtMsgType::kWriteData, ot_id::kTSet, encode_f88(55.5f));
    TEST_ASSERT_TRUE(check_opentherm_parity(frame));

    OpenThermFrame decoded;
    TEST_ASSERT_TRUE(decode_opentherm_frame(frame, decoded));
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(OtMsgType::kWriteData), static_cast<uint8_t>(decoded.msg_type));
    TEST_ASSERT_EQUAL_UINT8(ot_id::kTSet, decoded.data_id);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 55.5f, decode_f88(decoded.data_value));

    // Flip a single bit -> parity check must fail
    uint32_t corrupted = frame ^ 0x00000004UL;
    TEST_ASSERT_FALSE(check_opentherm_parity(corrupted));
    TEST_ASSERT_FALSE(decode_opentherm_frame(corrupted, decoded));
    TEST_ASSERT_FALSE(decoded.parity_ok);
}

void test_protocol_profiles() {
    BoilerController ctrl("opentherm");
    TEST_ASSERT_EQUAL_STRING("opentherm", ctrl.state().driver.c_str());

    TEST_ASSERT_TRUE(ctrl.set_profile("ebus"));
    TEST_ASSERT_EQUAL_STRING("ebus", ctrl.state().driver.c_str());

    TEST_ASSERT_TRUE(ctrl.set_profile("ems"));
    TEST_ASSERT_EQUAL_STRING("ems", ctrl.state().driver.c_str());

    TEST_ASSERT_TRUE(ctrl.set_profile("demo"));
    TEST_ASSERT_EQUAL_STRING("demo", ctrl.state().driver.c_str());
    TEST_ASSERT_TRUE(ctrl.state().connected);

    TEST_ASSERT_FALSE(ctrl.set_profile("invalid_bus"));
    TEST_ASSERT_EQUAL_STRING("demo", ctrl.state().driver.c_str());
}

void test_setpoint_clamping_and_max_flow_limit() {
    BoilerController ctrl("opentherm");

    ctrl.set_ch_setpoint_c(10.0f);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 25.0f, ctrl.state().ch_setpoint_c);

    ctrl.set_ch_setpoint_c(95.0f);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 75.0f, ctrl.state().ch_setpoint_c);

    // Underfloor heating max flow cap at 45.0 C must also pull down current CH setpoint
    ctrl.set_max_flow_temp_c(45.0f);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 45.0f, ctrl.state().max_flow_temp_c);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 45.0f, ctrl.state().ch_setpoint_c);

    ctrl.set_ch_setpoint_c(60.0f);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 45.0f, ctrl.state().ch_setpoint_c);

    // DHW clamping: 35.0 - 60.0 C
    ctrl.set_dhw_setpoint_c(20.0f);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 35.0f, ctrl.state().dhw_setpoint_c);

    ctrl.set_dhw_setpoint_c(72.0f);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 60.0f, ctrl.state().dhw_setpoint_c);
}

void test_opentherm_telemetry_and_modulation_state() {
    BoilerController ctrl("opentherm");
    ctrl.set_ch_enabled(true);
    ctrl.set_ch_setpoint_c(58.0f);

    // Verify outbound status & setpoint frames have valid parity
    OpenThermFrame st_req;
    TEST_ASSERT_TRUE(decode_opentherm_frame(ctrl.build_opentherm_status_frame(), st_req));
    TEST_ASSERT_EQUAL_UINT8(ot_id::kStatus, st_req.data_id);
    TEST_ASSERT_TRUE((st_req.data_value & (1U << 8U)) != 0U);  // CH enable bit

    OpenThermFrame sp_req;
    TEST_ASSERT_TRUE(decode_opentherm_frame(ctrl.build_opentherm_ch_setpoint_frame(), sp_req));
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 58.0f, decode_f88(sp_req.data_value));

    // Apply inbound OpenTherm READ-ACK responses from boiler
    uint32_t status_ack = encode_opentherm_frame(OtMsgType::kReadAck, ot_id::kStatus, 0x000A);  // CH active + Flame ON
    uint32_t mod_ack = encode_opentherm_frame(OtMsgType::kReadAck, ot_id::kRelModLevel, encode_f88(62.5f));
    uint32_t flow_ack = encode_opentherm_frame(OtMsgType::kReadAck, ot_id::kTBoiler, encode_f88(56.25f));
    uint32_t press_ack = encode_opentherm_frame(OtMsgType::kReadAck, ot_id::kChPressure, encode_f88(1.65f));

    TEST_ASSERT_TRUE(ctrl.apply_opentherm_response(status_ack));
    TEST_ASSERT_TRUE(ctrl.apply_opentherm_response(mod_ack));
    TEST_ASSERT_TRUE(ctrl.apply_opentherm_response(flow_ack));
    TEST_ASSERT_TRUE(ctrl.apply_opentherm_response(press_ack));

    TEST_ASSERT_TRUE(ctrl.state().connected);
    TEST_ASSERT_TRUE(ctrl.state().ch_active);
    TEST_ASSERT_TRUE(ctrl.state().flame_on);
    TEST_ASSERT_FLOAT_WITHIN(0.05f, 62.5f, ctrl.state().modulation_pct);
    TEST_ASSERT_FLOAT_WITHIN(0.05f, 56.25f, ctrl.state().flow_temp_c);
    TEST_ASSERT_FLOAT_WITHIN(0.05f, 1.65f, ctrl.state().water_pressure_bar);
    TEST_ASSERT_EQUAL_STRING("heating", ctrl.state().status.c_str());

    // Corrupted parity response must be rejected
    TEST_ASSERT_FALSE(ctrl.apply_opentherm_response(mod_ack ^ 0x1UL));
}

void test_fault_handling_disables_demand_and_flame() {
    BoilerController ctrl("opentherm");
    ctrl.set_ch_enabled(true);

    uint32_t fault_status = encode_opentherm_frame(OtMsgType::kReadAck, ot_id::kStatus, 0x000B);  // Fault + CH + Flame
    uint32_t oem_fault = encode_opentherm_frame(OtMsgType::kReadAck, ot_id::kAsfFlags, 0x0112);   // OEM fault 0x12 (18)

    TEST_ASSERT_TRUE(ctrl.apply_opentherm_response(fault_status));
    TEST_ASSERT_TRUE(ctrl.apply_opentherm_response(oem_fault));

    TEST_ASSERT_TRUE(ctrl.state().fault_active);
    TEST_ASSERT_EQUAL_UINT8(0x12, ctrl.state().fault_code);
    TEST_ASSERT_FALSE(ctrl.state().flame_on);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 0.0f, ctrl.state().modulation_pct);
    TEST_ASSERT_FALSE(ctrl.effective_ch_demand());
    TEST_ASSERT_EQUAL_STRING("fault", ctrl.state().status.c_str());
}

void test_anti_freeze_and_max_temp_safety_clamps() {
    BoilerController ctrl("ebus");
    ctrl.set_ch_enabled(false);
    ctrl.set_max_flow_temp_c(50.0f);

    // Cold water (< 5.0 C) must activate anti-freeze demand at minimum 25.0 C flow setpoint
    ctrl.apply_telemetry(3.5f, 3.0f, 15.0f, 0.0f, 1.4f, false, 0);
    TEST_ASSERT_TRUE(ctrl.state().anti_freeze_active);
    TEST_ASSERT_TRUE(ctrl.effective_ch_demand());
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 25.0f, ctrl.effective_ch_setpoint_c());
    TEST_ASSERT_EQUAL_STRING("anti_freeze", ctrl.state().status.c_str());

    // Hysteresis: still active at 6.5 C, releases at 8.5 C
    ctrl.apply_telemetry(6.5f, 5.0f, 18.0f, 25.0f, 1.4f, true, 0);
    TEST_ASSERT_TRUE(ctrl.state().anti_freeze_active);
    ctrl.apply_telemetry(8.5f, 7.0f, 20.0f, 0.0f, 1.4f, false, 0);
    TEST_ASSERT_FALSE(ctrl.state().anti_freeze_active);
    TEST_ASSERT_FALSE(ctrl.effective_ch_demand());

    // Over max_flow_temp_c + 2.0 C (52.5 C >= 52.0 C) must clamp demand and zero modulation
    ctrl.set_ch_enabled(true);
    ctrl.apply_telemetry(52.5f, 46.0f, 45.0f, 70.0f, 1.6f, true, 0);
    TEST_ASSERT_TRUE(ctrl.state().max_temp_clamped);
    TEST_ASSERT_FALSE(ctrl.effective_ch_demand());
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 0.0f, ctrl.state().modulation_pct);
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_opentherm_f88_codec);
    RUN_TEST(test_opentherm_frame_encode_decode_and_parity);
    RUN_TEST(test_protocol_profiles);
    RUN_TEST(test_setpoint_clamping_and_max_flow_limit);
    RUN_TEST(test_opentherm_telemetry_and_modulation_state);
    RUN_TEST(test_fault_handling_disables_demand_and_flame);
    RUN_TEST(test_anti_freeze_and_max_temp_safety_clamps);
    return UNITY_END();
}
