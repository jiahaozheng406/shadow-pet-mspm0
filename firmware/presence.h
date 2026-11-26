#ifndef SHADOW_PET_PRESENCE_H
#define SHADOW_PET_PRESENCE_H

#include "pet.h"

typedef struct {
    uint16_t range_cm;
    uint8_t near_samples, away_samples, eye_band;
    bool near;
} Presence;

typedef struct {
    uint32_t started_at;
    int32_t reference_q8;
    uint8_t low_samples;
    bool dipped, ready;
} Darkness;

typedef struct {
    uint8_t radius[2];
    PetMood mood;
} RangeFace;

typedef struct {
    uint32_t last_touch;
    uint8_t samples;
    bool near;
} Petting;

/* A zero range represents an invalid or missing echo. */
void presence_update(Presence *presence, uint16_t range_cm);
void darkness_update(Darkness *darkness, const Pet *pet, uint32_t now);
bool darkness_active(const Darkness *darkness, uint32_t now);
unsigned darkness_gate(const Darkness *darkness);
RangeFace presence_face(const Presence *left, const Presence *right, int8_t *wider_side);
RangeFace presence_demo(PetMood mood);
/* Sample the infrared module's active-low D0 output every 20 ms. */
void petting_sample(Petting *petting, uint32_t now, bool level_high);
bool petting_active(const Petting *petting, uint32_t now);

#endif
