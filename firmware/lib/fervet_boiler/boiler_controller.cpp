#include "boiler_controller.h"

#include <algorithm>
#include <cmath>

namespace fervet {

namespace {

uint8_t popcount32(uint32_t v) {
    uint8_t count = 0;
    while (v != 0U) {
        count += static_cast<uint8_t>(v & 1U);
        v >>= 1U;
    }
    return count;
}

float clampf(float v, float lo, float hi) {
    return std::max(lo, std::min(hi, v));
}

}  // namespace

uint32_t encode_opentherm_frame(OtMsgType msg_type, uint8_t data_id, uint16_t data_value) {
    uint32_t body = (static_cast<uint32_t>(static_cast<uint8_t>(msg_type) & 0x07U) << 28U) |
                    (static_cast<uint32_t>(data_id) << 16U) |
                    static_cast<uint32_t>(data_value);
    if ((popcount32(body) & 1U) != 0U) {
        body |= (1UL << 31U);
    }
    return body;
}

bool check_opentherm_parity(uint32_t raw_frame) {
    return (popcount32(raw_frame) & 1U) == 0U;
}

bool decode_opentherm_frame(uint32_t raw_frame, OpenThermFrame& out) {
    out.parity_ok = check_opentherm_parity(raw_frame);
    out.msg_type = static_cast<OtMsgType>((raw_frame >> 28U) & 0x07U);
    out.data_id = static_cast<uint8_t>((raw_frame >> 16U) & 0xFFU);
    out.data_value = static_cast<uint16_t>(raw_frame & 0xFFFFU);
    return out.parity_ok;
}

uint16_t encode_f88(float value) {
    float clamped = clampf(value, -128.0f, 127.99609375f);
    int32_t scaled = static_cast<int32_t>(std::lround(clamped * 256.0f));
    if (scaled < -32768) {
        scaled = -32768;
    } else if (scaled > 32767) {
        scaled = 32767;
    }
    return static_cast<uint16_t>(static_cast<int16_t>(scaled));
}

float decode_f88(uint16_t raw) {
    return static_cast<float>(static_cast<int16_t>(raw)) / 256.0f;
}

BoilerController::BoilerController(const std::string& driver) {
    if (!set_profile(driver)) {
        state_.driver = "opentherm";
    }
    recompute_safety_and_status();
}

bool BoilerController::set_profile(const std::string& driver) {
    if (driver == "opentherm" || driver == "ebus" || driver == "ems" || driver == "demo") {
        state_.driver = driver;
        if (driver == "demo") {
            state_.connected = true;
        }
        recompute_safety_and_status();
        return true;
    }
    return false;
}

void BoilerController::set_connected(bool connected) {
    state_.connected = connected;
}

void BoilerController::set_ch_enabled(bool enabled) {
    state_.ch_enabled = enabled;
    recompute_safety_and_status();
}

void BoilerController::set_dhw_enabled(bool enabled) {
    state_.dhw_enabled = enabled;
    recompute_safety_and_status();
}

void BoilerController::set_ch_setpoint_c(float temp_c) {
    float upper = clampf(state_.max_flow_temp_c, kMinChSetpointC, kMaxChSetpointC);
    state_.ch_setpoint_c = clampf(temp_c, kMinChSetpointC, upper);
    recompute_safety_and_status();
}

void BoilerController::set_dhw_setpoint_c(float temp_c) {
    state_.dhw_setpoint_c = clampf(temp_c, kMinDhwSetpointC, kMaxDhwSetpointC);
    recompute_safety_and_status();
}

void BoilerController::set_max_flow_temp_c(float max_temp_c) {
    state_.max_flow_temp_c = clampf(max_temp_c, kMinChSetpointC, kMaxChSetpointC);
    if (state_.ch_setpoint_c > state_.max_flow_temp_c) {
        state_.ch_setpoint_c = state_.max_flow_temp_c;
    }
    recompute_safety_and_status();
}

float BoilerController::effective_ch_setpoint_c() const {
    float target = clampf(state_.ch_setpoint_c, kMinChSetpointC, state_.max_flow_temp_c);
    if (state_.anti_freeze_active && !state_.ch_enabled) {
        return kMinChSetpointC;
    }
    return target;
}

bool BoilerController::effective_ch_demand() const {
    if (state_.fault_active || state_.max_temp_clamped) {
        return false;
    }
    return state_.ch_enabled || state_.anti_freeze_active;
}

uint32_t BoilerController::build_opentherm_status_frame() const {
    uint16_t master_flags = 0;
    if (effective_ch_demand()) {
        master_flags |= (1U << 8U);  // CH enable
    }
    if (state_.dhw_enabled && !state_.fault_active) {
        master_flags |= (1U << 9U);  // DHW enable
    }
    return encode_opentherm_frame(OtMsgType::kReadData, ot_id::kStatus, master_flags);
}

uint32_t BoilerController::build_opentherm_ch_setpoint_frame() const {
    float target = effective_ch_demand() ? effective_ch_setpoint_c() : 0.0f;
    return encode_opentherm_frame(OtMsgType::kWriteData, ot_id::kTSet, encode_f88(target));
}

uint32_t BoilerController::build_opentherm_dhw_setpoint_frame() const {
    return encode_opentherm_frame(OtMsgType::kWriteData, ot_id::kTDhwSet, encode_f88(state_.dhw_setpoint_c));
}

bool BoilerController::apply_opentherm_response(uint32_t raw_frame) {
    OpenThermFrame frame;
    if (!decode_opentherm_frame(raw_frame, frame)) {
        return false;
    }
    if (frame.msg_type != OtMsgType::kReadAck && frame.msg_type != OtMsgType::kWriteAck) {
        return false;
    }

    state_.connected = true;
    switch (frame.data_id) {
        case ot_id::kStatus: {
            uint8_t slave_flags = static_cast<uint8_t>(frame.data_value & 0xFFU);
            state_.fault_active = (slave_flags & 0x01U) != 0U;
            state_.ch_active = (slave_flags & 0x02U) != 0U;
            state_.dhw_active = (slave_flags & 0x04U) != 0U;
            state_.flame_on = (slave_flags & 0x08U) != 0U;
            if (!state_.fault_active) {
                state_.fault_code = 0;
            } else if (state_.fault_code == 0) {
                state_.fault_code = 1;  // Generic fault until ID 5 reports specific OEM code
            }
            break;
        }
        case ot_id::kAsfFlags: {
            uint8_t oem_code = static_cast<uint8_t>(frame.data_value & 0xFFU);
            uint8_t asf_flags = static_cast<uint8_t>((frame.data_value >> 8U) & 0xFFU);
            state_.fault_code = oem_code != 0 ? oem_code : asf_flags;
            if (state_.fault_code != 0) {
                state_.fault_active = true;
            }
            break;
        }
        case ot_id::kRelModLevel:
            state_.modulation_pct = clampf(decode_f88(frame.data_value), 0.0f, 100.0f);
            break;
        case ot_id::kChPressure:
            state_.water_pressure_bar = clampf(decode_f88(frame.data_value), 0.0f, 6.0f);
            break;
        case ot_id::kTBoiler:
            state_.flow_temp_c = clampf(decode_f88(frame.data_value), -20.0f, 120.0f);
            break;
        case ot_id::kTDhw:
            state_.dhw_temp_c = clampf(decode_f88(frame.data_value), 0.0f, 95.0f);
            break;
        case ot_id::kTReturn:
            state_.return_temp_c = clampf(decode_f88(frame.data_value), -20.0f, 120.0f);
            break;
        default:
            break;
    }
    recompute_safety_and_status();
    return true;
}

void BoilerController::apply_telemetry(float flow_temp_c,
                                       float return_temp_c,
                                       float dhw_temp_c,
                                       float modulation_pct,
                                       float water_pressure_bar,
                                       bool flame_on,
                                       uint8_t fault_code) {
    state_.connected = true;
    state_.flow_temp_c = clampf(flow_temp_c, -20.0f, 120.0f);
    state_.return_temp_c = clampf(return_temp_c, -20.0f, 120.0f);
    state_.dhw_temp_c = clampf(dhw_temp_c, 0.0f, 95.0f);
    state_.modulation_pct = clampf(modulation_pct, 0.0f, 100.0f);
    state_.water_pressure_bar = clampf(water_pressure_bar, 0.0f, 6.0f);
    state_.flame_on = flame_on;
    state_.fault_code = fault_code;
    state_.fault_active = (fault_code != 0);
    recompute_safety_and_status();
}

void BoilerController::tick_demo(uint32_t dt_ms) {
    if (state_.driver != "demo") {
        return;
    }
    state_.connected = true;
    const float dt_s = static_cast<float>(dt_ms) / 1000.0f;
    recompute_safety_and_status();

    if (state_.fault_active) {
        state_.flame_on = false;
        state_.modulation_pct = 0.0f;
        return;
    }

    if (effective_ch_demand()) {
        float target = effective_ch_setpoint_c();
        float err = target - state_.flow_temp_c;
        if (err > 0.5f) {
            state_.flame_on = true;
            state_.ch_active = true;
            state_.modulation_pct = clampf(err * 5.0f, 15.0f, 100.0f);
            state_.flow_temp_c += (state_.modulation_pct * 0.015f) * dt_s;
            state_.return_temp_c += (state_.flow_temp_c - state_.return_temp_c - 6.0f) * 0.1f * dt_s;
        } else {
            state_.flame_on = false;
            state_.ch_active = false;
            state_.modulation_pct = 0.0f;
            state_.flow_temp_c = std::max(20.0f, state_.flow_temp_c - 0.15f * dt_s);
        }
    } else {
        state_.flame_on = false;
        state_.ch_active = false;
        state_.modulation_pct = 0.0f;
        state_.flow_temp_c = std::max(20.0f, state_.flow_temp_c - 0.15f * dt_s);
        state_.return_temp_c = std::max(19.0f, state_.return_temp_c - 0.12f * dt_s);
    }

    recompute_safety_and_status();
}

void BoilerController::recompute_safety_and_status() {
    // Anti-freeze hysteresis
    if (state_.flow_temp_c < kAntiFreezeTriggerC) {
        state_.anti_freeze_active = true;
    } else if (state_.flow_temp_c >= kAntiFreezeReleaseC) {
        state_.anti_freeze_active = false;
    }

    // Max-temperature safety clamp
    state_.max_temp_clamped = (state_.flow_temp_c >= state_.max_flow_temp_c + 2.0f);

    if (state_.fault_code != 0) {
        state_.fault_active = true;
    }
    if (state_.fault_active) {
        state_.flame_on = false;
        state_.ch_active = false;
        state_.dhw_active = false;
        state_.modulation_pct = 0.0f;
        state_.status = "fault";
        return;
    }

    if (state_.max_temp_clamped) {
        state_.modulation_pct = 0.0f;
    }

    if (state_.anti_freeze_active) {
        state_.status = "anti_freeze";
    } else if (state_.dhw_active) {
        state_.status = "dhw";
    } else if (state_.ch_active || (state_.flame_on && state_.ch_enabled)) {
        state_.status = "heating";
    } else {
        state_.status = "idle";
    }
}

}  // namespace fervet
