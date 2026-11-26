#ifndef SHADOW_PET_BREATH_H
#define SHADOW_PET_BREATH_H

#include <stdbool.h>
#include <stdint.h>

#define BREATH_SAMPLE_MS 100u
#define BREATH_WARMUP_MS 3000u
#define BREATH_TRIGGER_TENTHS 5
#define BREATH_HISTORY 20u
#define BREATH_TEMP_UNKNOWN (-999)

typedef struct {
    uint32_t started_at, fired_at;
    int32_t fast_q8, baseline_q8;
    int16_t history[BREATH_HISTORY];
    int16_t temperature, peak;
    uint8_t cursor, confirmed;
    bool ready, fired;
} Breath;

void breath_reset(Breath *breath);
void breath_sample(Breath *breath, uint32_t now, int tenths);
bool breath_active(const Breath *breath, uint32_t now);

#endif
