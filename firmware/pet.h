#ifndef SHADOW_PET_H
#define SHADOW_PET_H

#include <stdbool.h>
#include <stdint.h>

#define PET_CALIBRATION_MS 1000u

typedef enum {
    PET_AWAKE, PET_SURPRISED, PET_HEART, PET_ASLEEP, PET_RESTLESS, PET_SUNNY, PET_COMFY
} PetMood;

typedef struct {
    uint32_t boot, shadow_at, tap_at, expression_at, candidate_at;
    int32_t baseline_q8, noise_q8;
    uint16_t filtered, threshold;
    int8_t direction, candidate;
    bool sampled, pending_tap;
    PetMood mood;
} Pet;

void pet_reset(Pet *pet, uint32_t now);
void pet_tick(Pet *pet, uint32_t now, uint16_t light);
int pet_light_delta(const Pet *pet);
void pet_draw(PetMood mood, uint32_t now, uint8_t frame[1024]);
const char *pet_name(PetMood mood);

#endif
