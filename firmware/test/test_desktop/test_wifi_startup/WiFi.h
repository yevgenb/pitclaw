#pragma once
#include "Arduino.h"
#include <cstdio>
#include <functional>
constexpr int WIFI_OFF = 0;
constexpr int WIFI_STA = 1;
constexpr int WL_CONNECTED = 3;
struct FakeAddress {
    uint8_t bytes[4] = {192,168,4,1};
    uint8_t operator[](unsigned i) const { return bytes[i]; }
    operator uint32_t() const { return uint32_t(bytes[0]) | (uint32_t(bytes[1]) << 8) |
        (uint32_t(bytes[2]) << 16) | (uint32_t(bytes[3]) << 24); }
    String toString() const { char text[16]; snprintf(text,sizeof(text),"%u.%u.%u.%u",bytes[0],bytes[1],bytes[2],bytes[3]); return text; }
};
enum WiFiEvent_t { ARDUINO_EVENT_WIFI_STA_START, ARDUINO_EVENT_WIFI_STA_STOP,
    ARDUINO_EVENT_WIFI_STA_CONNECTED, ARDUINO_EVENT_WIFI_STA_DISCONNECTED,
    ARDUINO_EVENT_WIFI_STA_GOT_IP, ARDUINO_EVENT_WIFI_STA_LOST_IP,
    ARDUINO_EVENT_WIFI_STA_AUTHMODE_CHANGE };
struct WiFiEventInfo_t { struct { uint8_t reason = 0; } wifi_sta_disconnected; };
struct FakeWiFi {
    bool saved = false;
    bool connected = false;
    bool connectOnBegin = false;
    bool refuseDisconnect = false;
    bool failStart = false;
    unsigned beginCount = 0;
    int currentMode = 0;
    unsigned statusBits = 0;
    int8_t signal = -40;
    FakeAddress gateway;
    std::function<void(WiFiEvent_t, WiFiEventInfo_t)> callback;
    void onEvent(std::function<void(WiFiEvent_t, WiFiEventInfo_t)> handler) { callback = handler; }
    void emit(WiFiEvent_t event, uint8_t reason = 0) {
        WiFiEventInfo_t info; info.wifi_sta_disconnected.reason = reason;
        if (callback) callback(event, info);
    }
    unsigned getStatusBits() const { return statusBits; }
    void setHostname(const char*) {}
    int getMode() const { return currentMode; }
    void mode(int mode) {
        if (currentMode == mode || (failStart && mode == WIFI_STA)) return;
        currentMode = mode;
        if (mode == WIFI_OFF) {
            connected = false;
            statusBits = 0;
            emit(ARDUINO_EVENT_WIFI_STA_STOP);
        } else emit(ARDUINO_EVENT_WIFI_STA_START);
    }
    void begin() {
        mode(WIFI_STA);
        if (currentMode != WIFI_STA) return;
        ++beginCount; connected = connectOnBegin; statusBits = connected ? 48 : 0;
        if (connected) { emit(ARDUINO_EVENT_WIFI_STA_CONNECTED); emit(ARDUINO_EVENT_WIFI_STA_GOT_IP); } }
    void begin(const char*, const char*) { begin(); }
    int status() const { return connected ? WL_CONNECTED : 0; }
    bool disconnect(bool radioOff = false) {
        if (refuseDisconnect) return false;
        const bool wasConnected = connected; connected = false; statusBits = 0;
        if (wasConnected) emit(ARDUINO_EVENT_WIFI_STA_DISCONNECTED,8);
        if (radioOff) mode(WIFI_OFF);
        return true;
    }
    void reconnect() { if (currentMode & WIFI_STA) begin(); }
    FakeAddress localIP() const { return {}; }
    FakeAddress softAPIP() const { return {}; }
    FakeAddress gatewayIP() const { return gateway; }
    String SSID() const { return "test-network"; }
    int RSSI() const { return connected ? signal : 0; }
};
static FakeWiFi WiFi;
