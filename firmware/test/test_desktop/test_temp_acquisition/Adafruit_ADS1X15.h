#pragma once
#include "Wire.h"
#include <stdint.h>

constexpr int GAIN_ONE = 1;
constexpr uint16_t MUX_BY_CHANNEL[] = {0x4000, 0x5000, 0x6000, 0x7000};
static struct {
    bool ready, continuous;
    uint16_t mux;
    int16_t value;
    int starts, reads, polls;
} adc;

class Adafruit_ADS1115 {
public:
    bool begin(int, TwoWire*) { return true; }
    void setGain(int) {}
    void startADCReading(uint16_t mux, bool continuous) {
        adc.mux = mux;
        adc.continuous = continuous;
        ++adc.starts;
    }
    bool conversionComplete() { ++adc.polls; return adc.ready; }
    int16_t getLastConversionResults() { ++adc.reads; return adc.value; }
};
