#include "breath.h"

#define MIN_RISE_TENTHS 3
#define ANIMATION_MS 4000u
#define REFRACTORY_MS 7000u

void breath_reset(Breath *breath)
{
    *breath = (Breath){.temperature = BREATH_TEMP_UNKNOWN};
}

void breath_sample(Breath *breath, uint32_t now, int tenths)
{
    if (tenths == BREATH_TEMP_UNKNOWN) {
        breath_reset(breath);
        return;
    }

    int32_t sample_q8 = tenths * 256;
    if (breath->temperature == BREATH_TEMP_UNKNOWN) {
        breath->started_at = now;
        breath->fast_q8 = breath->baseline_q8 = sample_q8;
    }
    breath->fast_q8 += (sample_q8 - breath->fast_q8) / 2;
    breath->temperature = (int16_t)((breath->fast_q8 + (breath->fast_q8 < 0 ? -128 : 128)) / 256);
    int preceding = breath->history[breath->cursor];
    breath->history[breath->cursor] = breath->temperature;
    breath->cursor = (uint8_t)((breath->cursor + 1u) % BREATH_HISTORY);

    if (now - breath->started_at < BREATH_WARMUP_MS) {
        breath->baseline_q8 = breath->fast_q8;
        return;
    }
    breath->ready = true;

    int delta = (int)((breath->fast_q8 - breath->baseline_q8) / 256);
    int rise = breath->temperature - preceding;
    if (delta > breath->peak) {
        breath->peak = (int16_t)delta;
    }
    if (delta >= BREATH_TRIGGER_TENTHS && rise >= MIN_RISE_TENTHS &&
        (!breath->fired || now - breath->fired_at >= REFRACTORY_MS)) {
        if (++breath->confirmed >= 2u) {
            breath->fired = true;
            breath->fired_at = now;
            breath->confirmed = 0;
        }
    } else {
        breath->confirmed = 0;
    }

    /* At 100 ms per sample, the baseline tracks room changes over about 12 s. */
    breath->baseline_q8 += (breath->fast_q8 - breath->baseline_q8) / 120;
}

bool breath_active(const Breath *breath, uint32_t now)
{
    return breath->fired && now - breath->fired_at < ANIMATION_MS;
}
