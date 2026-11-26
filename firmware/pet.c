#include "pet.h"

#include <string.h>

#define MIN_DEVIATION 8
#define MAX_DEVIATION 64
#define ENTER_MS 40u
#define MIN_TAP_MS 60u
#define MAX_TAP_MS 950u
#define DOUBLE_GAP_MS 500u
#define SLEEP_MS 1550u

void pet_reset(Pet *pet, uint32_t now)
{
    *pet = (Pet){.boot = now, .mood = PET_AWAKE, .threshold = MIN_DEVIATION};
}

int pet_light_delta(const Pet *pet)
{
    return (int)pet->filtered - (int)(pet->baseline_q8 / 256);
}

void pet_tick(Pet *pet, uint32_t now, uint16_t light)
{
    if (!pet->sampled) {
        pet->sampled = true;
        pet->filtered = light;
        pet->baseline_q8 = (int32_t)light * 256;
    }
    uint16_t previous = pet->filtered;
    pet->filtered = (uint16_t)((pet->filtered + light + 1u) / 2u);
    bool calibrating = now - pet->boot < PET_CALIBRATION_MS;
    int delta = pet_light_delta(pet);
    int threshold = pet->threshold;
    bool quiet = !pet->direction && delta < threshold / 2 && delta > -threshold / 2;
    if (calibrating || quiet) {
        int step = (int)pet->filtered - previous;
        int noise = (step < 0 ? -step : step) * 256;
        pet->noise_q8 += (noise - pet->noise_q8) / 16;
        unsigned gate = MIN_DEVIATION + 3u * (unsigned)(pet->noise_q8 / 256);
        pet->threshold = gate > MAX_DEVIATION ? MAX_DEVIATION : (uint16_t)gate;
    }
    if (calibrating) {
        pet->baseline_q8 = (int32_t)pet->filtered * 256;
        return;
    }
    if (quiet) {
        pet->baseline_q8 += ((int32_t)pet->filtered * 256 - pet->baseline_q8) / 64;
    }

    if ((pet->mood == PET_SURPRISED && now - pet->expression_at >= 1350u) ||
        (pet->mood == PET_HEART && now - pet->expression_at >= 2000u) ||
        (pet->mood == PET_SUNNY && pet->direction <= 0 && now - pet->expression_at >= 1000u)) {
        pet->mood = PET_AWAKE;
    }

    if (pet->direction) {
        uint32_t duration = now - pet->shadow_at;
        if (delta * pet->direction <= threshold / 2) {
            int8_t direction = pet->direction;
            pet->direction = 0;
            pet->candidate = 0;
            if (direction > 0) {
                pet->expression_at = now;
            } else if (pet->mood == PET_ASLEEP) {
                pet->mood = PET_AWAKE;
            } else if (duration >= MIN_TAP_MS && duration <= MAX_TAP_MS) {
                if (pet->pending_tap && pet->shadow_at - pet->tap_at <= DOUBLE_GAP_MS) {
                    pet->mood = PET_HEART;
                    pet->expression_at = now;
                    pet->pending_tap = false;
                } else {
                    pet->pending_tap = true;
                    pet->tap_at = now;
                }
            }
        } else if (pet->direction < 0 && duration >= SLEEP_MS) {
            pet->mood = PET_ASLEEP;
            pet->pending_tap = false;
        }
    } else {
        int8_t direction = delta >= threshold ? 1 : (delta <= -threshold ? -1 : 0);
        if (direction && direction == pet->candidate) {
            if (now - pet->candidate_at >= ENTER_MS) {
                pet->direction = direction;
                pet->shadow_at = pet->candidate_at;
                if (direction > 0) {
                    pet->mood = PET_SUNNY;
                    pet->pending_tap = false;
                }
            }
        } else {
            pet->candidate = direction;
            pet->candidate_at = now;
        }
    }

    if (pet->pending_tap && !pet->direction && !pet->candidate &&
        now - pet->tap_at >= DOUBLE_GAP_MS) {
        pet->pending_tap = false;
        pet->mood = PET_SURPRISED;
        pet->expression_at = now;
    }
}

const char *pet_name(PetMood mood)
{
    static const char *const names[] = {"AWAKE", "SURPRISED", "HEART", "ASLEEP", "RESTLESS", "SUNBEAM", "COMFY"};
    return names[mood];
}

static void rectangle(uint8_t *frame, int x, int y, int w, int h)
{
    for (int row = y; row < y + h; row++) {
        for (int col = x; col < x + w; col++) {
            if (row >= 0 && row < 64 && col >= 0 && col < 128) {
                frame[(row / 8) * 128 + col] |= (uint8_t)(1u << (row % 8));
            }
        }
    }
}

static void eye(uint8_t *frame, int x, int y, int w, int h)
{
    rectangle(frame, x + 3, y, w - 6, h);
    rectangle(frame, x, y + 3, w, h - 6);
    rectangle(frame, x + 1, y + 1, w - 2, h - 2);
}

static void heart(uint8_t *frame, int x, int y)
{
    static const uint8_t rows[] = {0x66, 0xff, 0xff, 0xff, 0x7e, 0x3c, 0x18};
    for (unsigned row = 0; row < sizeof rows; row++) {
        for (unsigned col = 0; col < 8; col++) {
            if (rows[row] & (1u << col)) {
                rectangle(frame, x + (int)col * 3, y + (int)row * 3, 3, 3);
            }
        }
    }
}

void pet_draw(PetMood mood, uint32_t now, uint8_t frame[1024])
{
    memset(frame, 0, 1024);
    if (mood == PET_HEART) {
        int y = (now % 560u < 280u) ? 17 : 19;
        heart(frame, 24, y);
        heart(frame, 80, y);
        rectangle(frame, 58, 48, 12, 3);
    } else if (mood == PET_ASLEEP) {
        rectangle(frame, 24, 32, 29, 3);
        rectangle(frame, 75, 32, 29, 3);
        rectangle(frame, 60, 45, 8, 2);
        int z = (int)((now / 380u) % 3u);
        rectangle(frame, 108 + z * 4, 14 - z * 3, 8, 2);
        rectangle(frame, 108 + z * 4, 20 - z * 3, 8, 2);
        for (int i = 0; i < 5; i++) {
            rectangle(frame, 114 + z * 4 - i, 15 - z * 3 + i, 2, 2);
        }
    } else if (mood == PET_SURPRISED) {
        eye(frame, 22, 12, 29, 28);
        eye(frame, 77, 12, 29, 28);
        rectangle(frame, 58, 46, 12, 9);
    } else if (mood == PET_SUNNY) {
        rectangle(frame, 24, 27, 25, 5);
        rectangle(frame, 34, 17, 5, 25);
        rectangle(frame, 78, 27, 25, 5);
        rectangle(frame, 88, 17, 5, 25);
        rectangle(frame, 55, 47, 18, 5);
    } else {
        int offset = now % 4600u > 3900u ? 3 : 0;
        if (now % 3200u >= 3080u) {
            rectangle(frame, 24 + offset, 30, 28, 4);
            rectangle(frame, 76 + offset, 30, 28, 4);
        } else {
            eye(frame, 24 + offset, 18, 26, 19);
            eye(frame, 76 + offset, 18, 26, 19);
        }
        rectangle(frame, 54, 44, 3, 4);
        rectangle(frame, 57, 48, 14, 3);
        rectangle(frame, 71, 44, 3, 4);
    }
}
