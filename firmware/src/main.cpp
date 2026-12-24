#include <Arduino.h>
#include <ArduinoJson.h>
#include <ESPmDNS.h>
#include <Preferences.h>
#include <WebServer.h>
#include <WebSocketsClient.h>
#include <WiFi.h>

#include "boiler_controller.h"

namespace {

constexpr uint8_t kPinBusTx = 4;
constexpr uint8_t kPinBusRx = 5;
constexpr uint8_t kPinBusModeSel = 6;
constexpr uint8_t kPinStatusLed = 7;
constexpr uint8_t kPinBootBtn = 9;
constexpr const char* kFirmwareVersion = "0.1.0";

Preferences prefs;
WebServer server(80);
WebSocketsClient wsClient;
fervet::BoilerController controller("opentherm");

String deviceId;
String wifiSsid;
String wifiPass;
String cloudHost;
uint16_t cloudPort = 443;
String cloudToken;
bool cloudEnabled = false;
uint32_t lastPushMs = 0;
uint32_t lastTickMs = 0;

String buildInfoJson() {
    const auto& st = controller.state();
    JsonDocument doc;
    doc["device_id"] = deviceId;
    doc["firmware"] = kFirmwareVersion;
    doc["driver"] = st.driver;
    doc["protocol"] = st.driver;
    String out;
    serializeJson(doc, out);
    return out;
}

String buildStateJson() {
    const auto& st = controller.state();
    JsonDocument doc;
    doc["device_id"] = deviceId;
    doc["driver"] = st.driver;
    doc["connected"] = st.connected;
    doc["ch_enabled"] = st.ch_enabled;
    doc["dhw_enabled"] = st.dhw_enabled;
    doc["ch_active"] = st.ch_active;
    doc["dhw_active"] = st.dhw_active;
    doc["flame_on"] = st.flame_on;
    doc["fault_active"] = st.fault_active;
    doc["anti_freeze_active"] = st.anti_freeze_active;
    doc["max_temp_clamped"] = st.max_temp_clamped;
    doc["ch_setpoint_c"] = st.ch_setpoint_c;
    doc["dhw_setpoint_c"] = st.dhw_setpoint_c;
    doc["max_flow_temp_c"] = st.max_flow_temp_c;
    doc["flow_temp_c"] = st.flow_temp_c;
    doc["return_temp_c"] = st.return_temp_c;
    doc["dhw_temp_c"] = st.dhw_temp_c;
    doc["modulation_pct"] = st.modulation_pct;
    doc["water_pressure_bar"] = st.water_pressure_bar;
    doc["fault_code"] = st.fault_code;
    doc["status"] = st.status;
    doc["uptime_s"] = millis() / 1000U;
    String out;
    serializeJson(doc, out);
    return out;
}

void applyBusModePin() {
    const auto& drv = controller.state().driver;
    // LOW = OpenTherm voltage/current modulation, HIGH = eBus / EMS UART mode
    digitalWrite(kPinBusModeSel, (drv == "ebus" || drv == "ems") ? HIGH : LOW);
}

void applyCommandJson(const String& body) {
    JsonDocument doc;
    if (deserializeJson(doc, body) != DeserializationError::Ok) {
        return;
    }
    if (doc["driver"].is<const char*>()) {
        String drv = doc["driver"].as<String>();
        if (controller.set_profile(drv.c_str())) {
            prefs.putString("driver", drv);
            applyBusModePin();
        }
    }
    if (doc["max_flow_temp_c"].is<float>()) {
        controller.set_max_flow_temp_c(doc["max_flow_temp_c"].as<float>());
        prefs.putFloat("max_flow_c", controller.state().max_flow_temp_c);
    }
    if (doc["ch_enabled"].is<bool>()) {
        controller.set_ch_enabled(doc["ch_enabled"].as<bool>());
    }
    if (doc["dhw_enabled"].is<bool>()) {
        controller.set_dhw_enabled(doc["dhw_enabled"].as<bool>());
    }
    if (doc["ch_setpoint_c"].is<float>()) {
        controller.set_ch_setpoint_c(doc["ch_setpoint_c"].as<float>());
        prefs.putFloat("ch_sp_c", controller.state().ch_setpoint_c);
    }
    if (doc["dhw_setpoint_c"].is<float>()) {
        controller.set_dhw_setpoint_c(doc["dhw_setpoint_c"].as<float>());
        prefs.putFloat("dhw_sp_c", controller.state().dhw_setpoint_c);
    }
}

void pushCloudState() {
    if (!cloudEnabled || !wsClient.isConnected()) {
        return;
    }
    String payload = "{\"type\":\"state\",\"payload\":" + buildStateJson() + "}";
    wsClient.sendTXT(payload);
}

void setupHttpApi() {
    server.on("/api/v1/info", HTTP_GET, []() {
        server.send(200, "application/json", buildInfoJson());
    });
    server.on("/api/v1/state", HTTP_GET, []() {
        server.send(200, "application/json", buildStateJson());
    });
    server.on("/api/v1/command", HTTP_POST, []() {
        applyCommandJson(server.arg("plain"));
        pushCloudState();
        server.send(200, "application/json", buildStateJson());
    });
    server.on("/", HTTP_GET, []() {
        String html = "<!doctype html><meta charset=utf-8><title>Fervet</title>"
                      "<h1>Limen Fervet (" + deviceId + ")</h1>"
                      "<p>Local API active at <code>/api/v1/state</code>.</p>";
        server.send(200, "text/html", html);
    });
    server.begin();
}

void onWsEvent(WStype_t type, uint8_t* payload, size_t length) {
    if (type == WStype_CONNECTED) {
        pushCloudState();
    } else if (type == WStype_TEXT) {
        String msg(reinterpret_cast<const char*>(payload), length);
        applyCommandJson(msg);
        pushCloudState();
    }
}

}  // namespace

void setup() {
    Serial.begin(115200);
    // Wi-Fi only (no BLE): explicitly keep Bluetooth disabled
    btStop();

    pinMode(kPinBusTx, OUTPUT);
    pinMode(kPinBusRx, INPUT_PULLUP);
    pinMode(kPinBusModeSel, OUTPUT);
    pinMode(kPinStatusLed, OUTPUT);
    pinMode(kPinBootBtn, INPUT_PULLUP);
    digitalWrite(kPinBusTx, LOW);
    digitalWrite(kPinStatusLed, LOW);

    prefs.begin("fervet", false);
    uint64_t mac = ESP.getEfuseMac();
    char idBuf[24];
    snprintf(idBuf, sizeof(idBuf), "fervet-%04x", static_cast<uint16_t>(mac & 0xFFFF));
    deviceId = prefs.getString("device_id", idBuf);

    String savedDriver = prefs.getString("driver", "opentherm");
    controller.set_profile(savedDriver.c_str());
    controller.set_max_flow_temp_c(prefs.getFloat("max_flow_c", fervet::kMaxChSetpointC));
    controller.set_ch_setpoint_c(prefs.getFloat("ch_sp_c", 50.0f));
    controller.set_dhw_setpoint_c(prefs.getFloat("dhw_sp_c", 48.0f));
    applyBusModePin();

    wifiSsid = prefs.getString("wifi_ssid", "");
    wifiPass = prefs.getString("wifi_pass", "");
    cloudHost = prefs.getString("cloud_host", "");
    cloudPort = prefs.getUShort("cloud_port", 443);
    cloudToken = prefs.getString("cloud_token", "");

    if (wifiSsid.length() > 0) {
        WiFi.mode(WIFI_STA);
        WiFi.begin(wifiSsid.c_str(), wifiPass.c_str());
        uint32_t start = millis();
        while (WiFi.status() != WL_CONNECTED && millis() - start < 15000) {
            delay(100);
        }
    }

    if (WiFi.status() == WL_CONNECTED) {
        if (MDNS.begin(deviceId.c_str())) {
            MDNS.addService("fervet", "tcp", 80);
            MDNS.addServiceTxt("fervet", "tcp", "id", deviceId);
            MDNS.addServiceTxt("fervet", "tcp", "driver", controller.state().driver.c_str());
        }
        if (cloudHost.length() > 0) {
            cloudEnabled = true;
            String path = "/ws/device?id=" + deviceId + "&token=" + cloudToken;
            wsClient.beginSSL(cloudHost.c_str(), cloudPort, path.c_str());
            wsClient.onEvent(onWsEvent);
            wsClient.setReconnectInterval(5000);
        }
    } else {
        // Fallback onboarding SoftAP with per-device passphrase
        WiFi.mode(WIFI_AP);
        String apPass = prefs.getString("ap_pass", "fervet-setup-2026");
        WiFi.softAP(deviceId.c_str(), apPass.c_str());
    }

    setupHttpApi();
    lastTickMs = millis();
}

void loop() {
    const uint32_t now = millis();
    if (now - lastTickMs >= 1000U) {
        controller.tick_demo(now - lastTickMs);
        lastTickMs = now;
    }

    const auto& st = controller.state();
    bool ledOn = st.connected && (!st.flame_on || ((now / 500U) % 2U == 0U));
    digitalWrite(kPinStatusLed, ledOn ? HIGH : LOW);

    server.handleClient();
    if (cloudEnabled) {
        wsClient.loop();
        if (now - lastPushMs >= 10000U) {
            pushCloudState();
            lastPushMs = now;
        }
    }
    delay(2);
}
