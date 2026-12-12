#pragma once

#include "../log.h"
#include <kos.h>

void logSetEnabled(bool enabled);
void logSetDirectory(const char* directory);
void logInit(void);
void logClose(void);
void logEvent(const char* tag, const char* format, ...);

#include <arch/timer.h>
#include <stdint.h>

double ticks_to_microsecs(uint64_t ticks) {
    return (double)ticks * 0.08;
}