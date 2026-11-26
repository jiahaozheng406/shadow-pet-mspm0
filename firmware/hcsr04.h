#ifndef SHADOW_PET_HCSR04_H
#define SHADOW_PET_HCSR04_H

#include <stdbool.h>
#include <stdint.h>

#ifdef SHADOW_PET_HCSR04_DUAL
#define HCSR04_CHANNELS 2u
#else
#define HCSR04_CHANNELS 1u
#endif

void hcsr04_init(void);
/* Returns true once per completed or timed-out measurement. */
bool hcsr04_poll(uint32_t now, unsigned *channel, uint16_t *range_cm);

#endif
