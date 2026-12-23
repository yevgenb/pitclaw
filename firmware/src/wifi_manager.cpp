#include "wifi_manager.h"

#ifndef NATIVE_BUILD
#include <Arduino.h>
#include <LittleFS.h>
#include <ctime>
#include <esp_system.h>
#include <ping/ping_sock.h>

static void startNetworkTime() {
    // Keep the device clock in UTC; web clients format it in their local zone.
    // SNTP runs in the background and retries without delaying probe/control work.
    configTime(0, 0, "pool.ntp.org", "time.nist.gov", "time.google.com");
}
#endif

WifiManager::WifiManager()
    : _apMode(false)
    , _connected(false)
    , _bootFailCount(0)
    , _lastReconnectMs(0)
    , _reconnectIntervalMs(RECONNECT_BASE_MS)
    , _mdnsStarted(false)
    , _lastConnectionCheckMs(0)
{
}

void WifiManager::begin(const char* ssid, const char* password) {
#ifndef NATIVE_BUILD
    if (!_logStarted) {
        _logStorageAvailable = LittleFS.totalBytes() > 0;
        if (_logStorageAvailable) _eventLog.load(LittleFS);
        _logStarted = true;
        recordNetworkEvent(WifiEventLog::Boot, uint8_t(esp_reset_reason()));
        WiFi.onEvent([this](WiFiEvent_t event, WiFiEventInfo_t info) {
            // A late reply/timeout from an earlier association must be discarded.
            if (event == ARDUINO_EVENT_WIFI_STA_DISCONNECTED || event == ARDUINO_EVENT_WIFI_STA_STOP ||
                event == ARDUINO_EVENT_WIFI_STA_GOT_IP || event == ARDUINO_EVENT_WIFI_STA_LOST_IP)
                ++_linkGeneration;
            switch (event) {
                case ARDUINO_EVENT_WIFI_STA_START: recordNetworkEvent(WifiEventLog::Started); break;
                case ARDUINO_EVENT_WIFI_STA_STOP: recordNetworkEvent(WifiEventLog::Stopped); break;
                case ARDUINO_EVENT_WIFI_STA_CONNECTED: recordNetworkEvent(WifiEventLog::Associated); break;
                case ARDUINO_EVENT_WIFI_STA_DISCONNECTED:
                    recordNetworkEvent(WifiEventLog::Disconnected, info.wifi_sta_disconnected.reason); break;
                case ARDUINO_EVENT_WIFI_STA_GOT_IP: recordNetworkEvent(WifiEventLog::GotIP); break;
                case ARDUINO_EVENT_WIFI_STA_LOST_IP: recordNetworkEvent(WifiEventLog::LostIP); break;
                case ARDUINO_EVENT_WIFI_STA_AUTHMODE_CHANGE: recordNetworkEvent(WifiEventLog::AuthChanged); break;
                default: break;
            }
        });
    }
    Serial.println("[WIFI] Initializing WiFi manager...");

    // Set hostname before connecting
    WiFi.setHostname(WIFI_HOSTNAME);

    // Configure WiFiManager
    _wifiManager.setConfigPortalTimeout(0);    // Stay available until setup is complete
    _wifiManager.setConnectTimeout(15);         // 15 second connect timeout
    _wifiManager.setDebugOutput(true);

    WiFi.mode(WIFI_STA);
    if ((ssid == nullptr || ssid[0] == '\0') && !_wifiManager.getWiFiIsSaved()) {
        Serial.println("[WIFI] No saved network; starting setup AP.");
        startAP();
        return;
    }

    // If explicit credentials are provided, try connecting with them first
    if (ssid != nullptr && ssid[0] != '\0') {
        Serial.printf("[WIFI] Attempting connection to '%s'...\n", ssid);
        WiFi.mode(WIFI_STA);
        WiFi.begin(ssid, password);

        // Wait up to 15 seconds for connection
        unsigned long startMs = millis();
        while (WiFi.status() != WL_CONNECTED && millis() - startMs < 15000) {
            delay(250);
            Serial.print(".");
        }
        Serial.println();

        if (WiFi.status() == WL_CONNECTED) {
            _connected = true;
            _apMode = false;
            Serial.printf("[WIFI] Connected to '%s', IP: %s\n",
                          ssid, WiFi.localIP().toString().c_str());
            setupMDNS();
            startNetworkTime();
            return;
        }

        Serial.printf("[WIFI] Failed to connect to '%s'\n", ssid);
        _bootFailCount++;
    }

    // Try WiFiManager autoConnect (uses saved credentials)
    // Attempt up to MAX_BOOT_FAILURES times before falling back to AP
    while (_bootFailCount < MAX_BOOT_FAILURES) {
        Serial.printf("[WIFI] Auto-connect attempt %d/%d...\n",
                      _bootFailCount + 1, MAX_BOOT_FAILURES);

        // autoConnect returns true if connected, false if portal timed out
        // It will use saved credentials first, then open portal if they fail
        WiFi.mode(WIFI_STA);

        // Try a simple reconnect with saved credentials
        WiFi.begin();
        unsigned long startMs = millis();
        while (WiFi.status() != WL_CONNECTED && millis() - startMs < 15000) {
            delay(250);
            Serial.print(".");
        }
        Serial.println();

        if (WiFi.status() == WL_CONNECTED) {
            _connected = true;
            _apMode = false;
            Serial.printf("[WIFI] Connected! IP: %s\n",
                          WiFi.localIP().toString().c_str());
            setupMDNS();
            startNetworkTime();
            return;
        }

        _bootFailCount++;
        Serial.printf("[WIFI] Connection attempt failed (%d/%d)\n",
                      _bootFailCount, MAX_BOOT_FAILURES);
    }

    // All attempts failed -- fall back to AP captive portal
    Serial.println("[WIFI] All connection attempts failed, starting AP mode...");
    startAP();
#endif
}

void WifiManager::update(bool otaInProgress) {
#ifndef NATIVE_BUILD
    unsigned long now = millis();
    if (_logStorageAvailable) _eventLog.persist(LittleFS, now);
    if (_manuallyDisconnected) return;

    // If we are in AP mode, let WiFiManager handle portal clients.
    // WiFiManager's process() services the captive portal in non-blocking mode.
    if (_apMode) {
        _wifiManager.process();

        // Check if a client has connected us to a network via the portal
        if (WiFi.status() == WL_CONNECTED) {
            // process() normally destroys the portal after saving credentials.
            // Stopping it twice dereferences the library's released server.
            if (_wifiManager.getConfigPortalActive()) _wifiManager.stopConfigPortal();
            _apMode = false;
            _connected = true;
            _reconnectIntervalMs = RECONNECT_BASE_MS;
            Serial.printf("[WIFI] Connected via portal! IP: %s\n",
                          WiFi.localIP().toString().c_str());
            setupMDNS();
            startNetworkTime();
        }
        return;
    }

    // Let the station shut down without sleeping in the control loop. Manual
    // disconnect and setup mode cancel this step through resetGateway().
    if (_recovery == Recovery::RadioOff) {
        if (uint32_t(now - _radioStoppedAt) < 1000) return;
        _recovery = Recovery::VerifyingReconnect;
        _lastConnectionCheckMs = _lastReconnectMs = now;
        _reconnectIntervalMs = RECONNECT_BASE_MS;
        WiFi.mode(WIFI_STA);
        WiFi.begin();  // Use saved credentials and request a fresh IP.
        return;
    }

    // Station mode: periodic connection health check
    if (now - _lastConnectionCheckMs < CONNECTION_CHECK_MS) {
        return;
    }
    _lastConnectionCheckMs = now;

    bool currentlyConnected = (WiFi.status() == WL_CONNECTED);

    if (currentlyConnected && !_connected) {
        // Just reconnected
        _connected = true;
        _reconnectIntervalMs = RECONNECT_BASE_MS;
        startNetworkTime();
        Serial.printf("[WIFI] Reconnected! IP: %s, RSSI: %d dBm\n",
                      WiFi.localIP().toString().c_str(), WiFi.RSSI());
        if (!_mdnsStarted) {
            setupMDNS();
        }
    }
    else if (!currentlyConnected && _connected) {
        // Just lost connection
        _connected = false;
        Serial.println("[WIFI] Connection lost, will attempt reconnection...");
    }

    // If disconnected, attempt reconnect with exponential backoff
    if (_connected) {
        checkGateway(now, otaInProgress);
    } else {
        _misses = 0;
        attemptReconnect();
    }
#endif
}

bool WifiManager::isConnected() const {
#ifndef NATIVE_BUILD
    return _connected && (WiFi.status() == WL_CONNECTED);
#else
    return false;
#endif
}

bool WifiManager::isAPMode() const {
    return _apMode;
}

String WifiManager::getIPAddress() const {
#ifndef NATIVE_BUILD
    if (_apMode) {
        return WiFi.softAPIP().toString();
    }
    if (_connected) {
        return WiFi.localIP().toString();
    }
#endif
    return String("0.0.0.0");
}

String WifiManager::getSSID() const {
#ifndef NATIVE_BUILD
    if (_apMode) {
        return String(AP_SSID);
    }
    if (_connected) {
        return WiFi.SSID();
    }
#endif
    return String("");
}

int WifiManager::getRSSI() const {
#ifndef NATIVE_BUILD
    if (_connected && !_apMode) {
        const int8_t signal = WiFi.RSSI();
        if (signal) _lastSignal.store(signal);
        return signal;
    }
#endif
    return 0;
}

#ifndef NATIVE_BUILD
void WifiManager::resetGateway() {
    ++_linkGeneration;
    _gatewayAddress = 0;
    _gatewayState = GatewayState::Unknown;
    _misses = 0;
    _recovery = Recovery::Ready;
    _radioCooldown = false;
}

void WifiManager::checkGateway(uint32_t now, bool otaInProgress) {
    constexpr uint8_t missLimit = 3;
    constexpr uint32_t radioCooldownMs = 5 * 60 * 1000;
    const uint32_t gateway = WiFi.gatewayIP();
    const uint32_t generation = _linkGeneration.load();
    const Probe result = _probe.load();
    if (result == Probe::Pending) return;
    const bool sameLink = _gatewayAddress == gateway && _probeGeneration == generation;
    if (!sameLink) _misses = 0;
    if (_gatewayAddress != gateway && gateway) {
        _gatewayState = GatewayState::Unknown;
        _recovery = Recovery::Ready;
        _gatewayAddress = gateway;
    }
    if (_radioCooldown && uint32_t(now - _radioStoppedAt) >= radioCooldownMs)
        _radioCooldown = false;
    if (!gateway || !uint32_t(WiFi.localIP())) {
        _probe.store(Probe::Idle);
        _misses = 0;
        return;
    }
    if (sameLink && result == Probe::Reply) {
        if (_gatewayState != GatewayState::Reachable)
            recordNetworkEvent(gatewayLost() ? WifiEventLog::GatewayRestored : WifiEventLog::GatewayVerified);
        _gatewayState = GatewayState::Reachable;
        _recovery = Recovery::Ready;
        _misses = 0;
    } else if (sameLink && result == Probe::Miss && _misses < missLimit) {
        if (++_misses == missLimit) {
            if (_gatewayState == GatewayState::Reachable) {
                _gatewayState = GatewayState::Lost;
                recordNetworkEvent(WifiEventLog::GatewayLost);
            } else if (_gatewayState == GatewayState::Unknown) {
                _gatewayState = GatewayState::Unverified;
                recordNetworkEvent(WifiEventLog::GatewayUnverified);
            }
        }
    }
    _probe.store(Probe::Idle);
    if (sameLink && result == Probe::Miss && gatewayLost() && _misses >= missLimit && !otaInProgress) {
        if (_recovery == Recovery::Ready) {
            recordNetworkEvent(WifiEventLog::GatewayReconnect);
            _recovery = Recovery::VerifyingReconnect;
            _lastReconnectMs = now;
            _misses = 0;
            _connected = false;
            WiFi.reconnect();
            return;
        }
        // A new association and DHCP lease do not prove packets are flowing.
        // Escalate only after three fresh misses on the reconnected link.
        if (!_radioCooldown) {
            recordNetworkEvent(WifiEventLog::GatewayRadioRestart);
            _recovery = Recovery::RadioOff;
            _radioStoppedAt = now;
            _radioCooldown = true;
            _misses = 0;
            _connected = false;
            if (_mdnsStarted) {
                MDNS.end();
                _mdnsStarted = false;
            }
            // Preserve the credentials even if the stale association refuses to disconnect.
            if (!WiFi.disconnect(true)) WiFi.mode(WIFI_OFF);
            return;
        }
    }
    startGatewayProbe(gateway, generation);
}

void WifiManager::startGatewayProbe(uint32_t gateway, uint32_t generation) {
    // One echo in the SDK's ping task. The control loop never waits for a reply.
    esp_ping_config_t config = ESP_PING_DEFAULT_CONFIG();
    config.count = 1;
    config.interval_ms = 0;
    config.timeout_ms = 1000;
    ip_addr_set_ip4_u32_val(config.target_addr, gateway);
    esp_ping_callbacks_t callbacks{};
    callbacks.cb_args = this;
    callbacks.on_ping_end = [](esp_ping_handle_t session, void* context) {
        uint32_t replies = 0;
        const auto status = esp_ping_get_profile(session, ESP_PING_PROF_REPLY, &replies, sizeof(replies));
        esp_ping_delete_session(session);
        Probe result = Probe::Idle;
        if (status == ESP_OK) result = replies ? Probe::Reply : Probe::Miss;
        static_cast<WifiManager*>(context)->_probe.store(result);
    };
    esp_ping_handle_t session{};
    if (esp_ping_new_session(&config, &callbacks, &session) != ESP_OK) return;
    _probeGeneration = generation;
    _probe.store(Probe::Pending);
    if (esp_ping_start(session) != ESP_OK) {
        esp_ping_delete_session(session);
        _probe.store(Probe::Idle);
    }
}

void WifiManager::recordNetworkEvent(uint8_t kind, uint8_t reason) {
    WifiEventLog::Event event;
    event.kind = kind;
    event.reason = reason;
    event.uptimeMs = millis();
    const auto timestamp = std::time(nullptr);
    if (timestamp >= 1704067200) event.timestamp = uint32_t(timestamp);
    event.freeHeap = ESP.getFreeHeap();
    event.statusBits = WiFi.getStatusBits();
    event.status = uint8_t(WiFi.status());
    const int8_t signal = WiFi.RSSI();
    if (signal) _lastSignal.store(signal);
    event.rssi = signal ? signal : _lastSignal.load();
    const auto ip = WiFi.localIP(), gateway = WiFi.gatewayIP();
    for (unsigned i = 0; i < 4; ++i) { event.ip[i] = ip[i]; event.gateway[i] = gateway[i]; }
    if (kind == WifiEventLog::Boot) _eventLog.startBoot(event);
    else _eventLog.record(event);
}
#endif

String WifiManager::getAPQRCodeData() const {
    // Standard WiFi QR code format
    return String("WIFI:T:WPA;S:" AP_SSID ";P:" AP_PASSWORD ";;");
}

void WifiManager::disconnect() {
#ifndef NATIVE_BUILD
    Serial.println("[WIFI] Manual disconnect requested.");
    _connected = false;
    _apMode = false;
    _manuallyDisconnected = true;
    resetGateway();
    WiFi.disconnect(true);
#endif
}

void WifiManager::reconnect() {
#ifndef NATIVE_BUILD
    Serial.println("[WIFI] Manual reconnect requested.");
    _manuallyDisconnected = false;
    resetGateway();
    _reconnectIntervalMs = RECONNECT_BASE_MS;
    _connected = false;

    WiFi.mode(WIFI_STA); // Manual disconnect turns STA off; reconnect requires it enabled.
    WiFi.disconnect();
    delay(100);
    WiFi.reconnect();
#endif
}

void WifiManager::startAP() {
#ifndef NATIVE_BUILD
    if (_onPortalStart) _onPortalStart();
    Serial.println("[WIFI] Starting AP mode for configuration...");
    Serial.printf("[WIFI] AP SSID: %s, Password: %s\n", AP_SSID, AP_PASSWORD);

    _apMode = true;
    _connected = false;
    _manuallyDisconnected = false;
    resetGateway();

    // Stop any existing connection
    WiFi.disconnect(true);
    delay(100);

    // Start WiFiManager in non-blocking AP mode
    _wifiManager.setConfigPortalBlocking(false);
    _wifiManager.startConfigPortal(AP_SSID, AP_PASSWORD);

    Serial.printf("[WIFI] AP started. IP: %s\n",
                  WiFi.softAPIP().toString().c_str());
    Serial.printf("[WIFI] QR Code data: %s\n", getAPQRCodeData().c_str());
#endif
}

void WifiManager::setupMDNS() {
#ifndef NATIVE_BUILD
    if (_mdnsStarted) {
        MDNS.end();
    }

    if (MDNS.begin(MDNS_HOSTNAME)) {
        MDNS.addService("http", "tcp", WEB_PORT);
        _mdnsStarted = true;
        Serial.printf("[WIFI] mDNS started: http://%s.local\n", MDNS_HOSTNAME);
    } else {
        Serial.println("[WIFI] mDNS failed to start!");
        _mdnsStarted = false;
    }
#endif
}

void WifiManager::attemptReconnect() {
#ifndef NATIVE_BUILD
    unsigned long now = millis();

    // Respect backoff interval
    if (now - _lastReconnectMs < _reconnectIntervalMs) {
        return;
    }
    _lastReconnectMs = now;

    Serial.printf("[WIFI] Reconnecting (backoff: %lu ms)...\n", _reconnectIntervalMs);

    // reconnect() cannot re-enable a station that failed to start.
    if (WiFi.getMode() & WIFI_STA) WiFi.reconnect();
    else WiFi.begin();

    // Exponential backoff: double the interval, up to the max
    _reconnectIntervalMs = min(_reconnectIntervalMs * 2, RECONNECT_MAX_MS);
#endif
}
