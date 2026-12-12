#pragma once

#include "config.h"
#include <atomic>

#ifndef NATIVE_BUILD
#include <ESPAsyncWebServer.h>
#include <ElegantOTA.h>
#endif

/// Manages over-the-air firmware updates via ElegantOTA.
/// Registers the /update endpoint on the existing AsyncWebServer.
class OtaManager {
public:
    OtaManager();

    /// Register OTA routes on the given web server.
    /// Call once from setup() after web server is created and WiFi is up.
    void begin(AsyncWebServer* server);

    /// Service OTA events. Call every loop().
    /// Mostly a no-op since ElegantOTA handles updates asynchronously,
    /// but keeps the interface consistent with other managers.
    void update();

    /// Whether an OTA update is currently in progress.
    bool isUpdating() const;

    /// Progress of current update as a percentage (0-100).
    uint8_t getProgress() const;

private:
    std::atomic<bool> _updating;
    uint8_t  _progress;
};
