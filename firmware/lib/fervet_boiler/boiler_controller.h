#pragma once

#include <cstdint>
#include <string>

namespace fervet {

// OpenTherm message types (bits 30..28)
enum class OtMsgType : uint8_t {
    kReadData = 0,
    kWriteData = 1,
    kInvalidData = 2,
    kReserved = 3,
    kReadAck = 4,
    kWriteAck = 5,
    kDataInvalid = 6,
    kUnknownDataId = 7,
};

// Standard OpenTherm Data IDs
namespace ot_id {
constexpr uint8_t kStatus = 0;
constexpr uint8_t kTSet = 1;
constexpr uint8_t kAsfFlags = 5;
constexpr uint8_t kRelModLevel = 17;
constexpr uint8_t kChPressure = 18;
constexpr uint8_t kTBoiler = 25;
constexpr uint8_t kTDhw = 26;
constexpr uint8_t kTReturn = 28;
constexpr uint8_t kTDhwSet = 56;
}  // namespace ot_id

struct OpenThermFrame {
    OtMsgType msg_type = OtMsgType::kReadData;
    uint8_t data_id = 0;
    uint16_t data_value = 0;
    bool parity_ok = false;
};

// OpenTherm 32-bit frame codec with even parity and f8.8 fixed-point helpers.
uint32_t encode_opentherm_frame(OtMsgType msg_type, uint8_t data_id, uint16_t data_value);
bool check_opentherm_parity(uint32_t raw_frame);
bool decode_opentherm_frame(uint32_t raw_frame, OpenThermFrame& out);
uint16_t encode_f88(float value);
float decode_f88(uint16_t raw);

// Safety bounds
constexpr float kMinChSetpointC = 25.0f;
constexpr float kMaxChSetpointC = 75.0f;
constexpr float kMinDhwSetpointC = 35.0f;
constexpr float kMaxDhwSetpointC = 60.0f;
constexpr float kAntiFreezeTriggerC = 5.0f;
constexpr float kAntiFreezeReleaseC = 8.0f;
constexpr float kMinWaterPressureBar = 0.8f;
constexpr float kMaxWaterPressureBar = 2.8f;

struct BoilerState {
    std::string driver = "opentherm";  // opentherm | ebus | ems | demo
    bool connected = false;
    bool ch_enabled = false;
    bool dhw_enabled = true;
    bool ch_active = false;
    bool dhw_active = false;
    bool flame_on = false;
    bool fault_active = false;
    bool anti_freeze_active = false;
    bool max_temp_clamped = false;

    float ch_setpoint_c = 50.0f;
    float dhw_setpoint_c = 48.0f;
    float max_flow_temp_c = kMaxChSetpointC;
    float flow_temp_c = 22.0f;
    float return_temp_c = 20.0f;
    float dhw_temp_c = 42.0f;
    float modulation_pct = 0.0f;
    float water_pressure_bar = 1.5f;

    uint8_t fault_code = 0;
    std::string status = "idle";  // idle | heating | dhw | anti_freeze | fault
};

class BoilerController {
public:
    explicit BoilerController(const std::string& driver = "opentherm");

    bool set_profile(const std::string& driver);
    void set_connected(bool connected);
    void set_ch_enabled(bool enabled);
    void set_dhw_enabled(bool enabled);
    void set_ch_setpoint_c(float temp_c);
    void set_dhw_setpoint_c(float temp_c);
    void set_max_flow_temp_c(float max_temp_c);

    // Returns the clamped effective CH flow setpoint (respecting max_flow_temp_c and anti-freeze).
    float effective_ch_setpoint_c() const;
    bool effective_ch_demand() const;

    // Build outbound OpenTherm master frames reflecting current state and safety clamps.
    uint32_t build_opentherm_status_frame() const;
    uint32_t build_opentherm_ch_setpoint_frame() const;
    uint32_t build_opentherm_dhw_setpoint_frame() const;

    // Apply an inbound OpenTherm slave response frame; returns false on parity/type error.
    bool apply_opentherm_response(uint32_t raw_frame);

    // Apply telemetry from eBus, EMS, or demo profiles.
    void apply_telemetry(float flow_temp_c,
                         float return_temp_c,
                         float dhw_temp_c,
                         float modulation_pct,
                         float water_pressure_bar,
                         bool flame_on,
                         uint8_t fault_code);

    // Advance demo simulation or safety state machine.
    void tick_demo(uint32_t dt_ms);

    const BoilerState& state() const { return state_; }

private:
    void recompute_safety_and_status();

    BoilerState state_;
};

}  // namespace fervet
