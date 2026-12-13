#pragma once
#include <stdint.h>

static uint32_t fakeNow;
inline uint32_t millis() { return fakeNow; }
static struct { void println(const char*) {} } Serial;
