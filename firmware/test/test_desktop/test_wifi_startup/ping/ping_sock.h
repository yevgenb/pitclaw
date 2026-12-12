#pragma once
#include <cstdint>
#include <cstring>

// Drive the SDK completion callback separately from the firmware loop.
using esp_ping_handle_t = void*;
struct esp_ping_config_t {
    uint32_t count, interval_ms, timeout_ms, target_addr;
};
#define ESP_PING_DEFAULT_CONFIG() {}
inline void ip_addr_set_ip4_u32_val(uint32_t& target, uint32_t address) { target = address; }
struct esp_ping_callbacks_t {
    void* cb_args;
    void (*on_ping_end)(esp_ping_handle_t, void*);
};
constexpr int ESP_OK = 0, ESP_PING_PROF_REPLY = 1;
static struct {
    esp_ping_callbacks_t callbacks;
    esp_ping_config_t config;
    uint32_t replies;
    unsigned started;
    bool active, failCreate;
    void finish(bool reply) {
        replies = reply ? 1 : 0;
        callbacks.on_ping_end(this, callbacks.cb_args);
    }
} fakePing;

inline int esp_ping_new_session(const esp_ping_config_t* config, const esp_ping_callbacks_t* callbacks,
                                esp_ping_handle_t* session) {
    if (fakePing.active || fakePing.failCreate) return -1;
    fakePing.active = true;
    fakePing.config = *config;
    fakePing.callbacks = *callbacks;
    *session = &fakePing;
    return ESP_OK;
}
inline int esp_ping_start(esp_ping_handle_t) { ++fakePing.started; return ESP_OK; }
inline int esp_ping_delete_session(esp_ping_handle_t) { fakePing.active = false; return ESP_OK; }
inline int esp_ping_get_profile(esp_ping_handle_t, int, void* data, uint32_t size) {
    std::memcpy(data, &fakePing.replies, size);
    return ESP_OK;
}
