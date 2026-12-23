#pragma once

#include "config.h"
#include "wifi_event_log.h"
#include <atomic>

#ifndef NATIVE_BUILD
#include <WiFi.h>
#include <WiFiManager.h>
#include <ESPmDNS.h>
#endif

/// Manages Wi-Fi connectivity: attempts STA connection using stored
/// credentials via WiFiManager captive portal, falls back to AP mode
/// for initial setup, and handles mDNS registration.
class WifiManager {
public:
    WifiManager();

    /// Attempt STA connection with optional credentials; fall back to AP mode.
    /// If ssid/password are provided, they are set as WiFiManager defaults.
    /// If empty, WiFiManager uses its saved credentials or starts AP.
    /// Call once from setup().
    void begin(const char* ssid = nullptr, const char* password = nullptr);

    /// Monitor connection health and reconnect if needed. Call every loop().
    void update(bool otaInProgress = false);

    /// Whether the device is connected to a Wi-Fi network (STA mode).
    bool isConnected() const;

    bool gatewayLost() const { return _gatewayState == GatewayState::Lost; }

    /// Whether the device is running its own AP (setup mode).
    bool isAPMode() const;

    /// Current IP address as a human-readable string.
    String getIPAddress() const;

    /// SSID of the connected network (STA), AP name (AP mode), or empty string.
    String getSSID() const;

    /// Signal strength in dBm (STA mode only).
    int getRSSI() const;

    /// Returns the QR code data string for the AP setup network.
    /// Format: WIFI:T:WPA;S:BBQ-Setup;P:bbqsetup;;
    String getAPQRCodeData() const;

    /// Disconnect from Wi-Fi and stop auto-reconnect.
    /// User must call reconnect() or startAP() to resume.
    void disconnect();

    /// Trigger a reconnection attempt.
    void reconnect();

    /// Switch to AP mode (e.g., user-triggered from the UI).
    void startAP();

    // Release the application's HTTP listener before starting the portal.
    void onPortalStart(void (*callback)()) { _onPortalStart = callback; }

    WifiEventLog::Image eventLogSnapshot() const { return _eventLog.snapshot(); }
    bool eventLogPending() const { return _eventLog.pending(); }
    bool eventLogSaved() const { return _eventLog.lastSaveOK(); }
    bool eventLogStorageAvailable() const { return _logStorageAvailable; }

private:
    /// Start mDNS responder.
    void setupMDNS();

    /// Internal reconnect logic with backoff.
    void attemptReconnect();

    bool          _apMode;              // Currently in AP mode?
    bool          _connected;           // STA connected?
    bool          _manuallyDisconnected = false;
    uint8_t       _bootFailCount;       // Boot-time connection failures
    unsigned long _lastReconnectMs;     // Last reconnect attempt timestamp
    unsigned long _reconnectIntervalMs; // Current backoff interval
    bool          _mdnsStarted;         // mDNS registered?

    static const uint8_t  MAX_BOOT_FAILURES    = 3;
    static const unsigned long RECONNECT_BASE_MS = 5000;
    static const unsigned long RECONNECT_MAX_MS  = 60000;
    static const unsigned long CONNECTION_CHECK_MS = 10000;

    unsigned long _lastConnectionCheckMs;
    void (*_onPortalStart)() = nullptr;
    WifiEventLog _eventLog;
    bool _logStorageAvailable = false, _logStarted = false;
    mutable std::atomic<int8_t> _lastSignal{0};

    enum class GatewayState { Unknown, Unverified, Reachable, Lost };
    GatewayState _gatewayState = GatewayState::Unknown;

#ifndef NATIVE_BUILD
    void checkGateway(uint32_t now, bool otaInProgress);
    void startGatewayProbe(uint32_t gateway, uint32_t generation);
    void resetGateway();
    enum class Probe { Idle, Pending, Reply, Miss };
    std::atomic<Probe> _probe{Probe::Idle};
    std::atomic<uint32_t> _linkGeneration{0};
    uint32_t _probeGeneration = 0, _gatewayAddress = 0;
    uint8_t _misses = 0;
    enum class Recovery { Ready, VerifyingReconnect, RadioOff };
    Recovery _recovery = Recovery::Ready;
    bool _radioCooldown = false;
    uint32_t _radioStoppedAt = 0;
    void recordNetworkEvent(uint8_t kind, uint8_t reason = 0);
    WiFiManager   _wifiManager;
#endif
};
