#ifndef SHADOW_PET_TJC_H
#define SHADOW_PET_TJC_H

#include "pet.h"
#include "breath.h"

typedef struct {
    uint16_t low, high;
    bool open;
} LightPanel;

#ifdef SHADOW_PET_HCSR04
#include "presence.h"
void tjc_range_update(uint32_t now, const RangeFace *view,
    uint16_t raw, bool adc_ok, const LightPanel *panel, const Darkness *darkness);
#else
void tjc_update(uint32_t now, PetMood mood, const Pet *pet, uint16_t raw,
    bool adc_ok, bool manual, const Breath *breath, const LightPanel *panel);
#endif
bool tjc_next_byte(uint8_t *byte);

#endif
