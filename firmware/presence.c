#include "presence.h"

#define STARTLE_MS 1100u
#define DIFFERENCE_ENTER_CM 8
#define DIFFERENCE_EXIT_CM 5
#define IDLE_EYE_RADIUS 8u
#define SUPER_NEAR_CM 5u
#define PETTING_ENTER_SAMPLES 31u  /* 600 ms between first and last samples at 20 ms. */
#define PETTING_RELEASE_SAMPLES 4u

#ifdef SHADOW_PET_HCSR04_DUAL
#define ENTER_CM 30u
#define EXIT_CM 38u
static const uint8_t eye_radius[] = {13u, 22u, 30u, 37u};
static const uint8_t eye_boundary[] = {24u, 16u, 9u};
#else
#define ENTER_CM 55u
#define EXIT_CM 60u
static const uint8_t eye_radius[] = {8u, 14u, 29u, 40u};
static const uint8_t eye_boundary[] = {32u, 15u, SUPER_NEAR_CM};
#endif

static void update_eye_band(Presence *presence, unsigned margin)
{
    unsigned band = presence->eye_band;
    while (band < sizeof eye_boundary / sizeof eye_boundary[0]) {
        unsigned boundary = eye_boundary[band];
        unsigned enter_margin = boundary == SUPER_NEAR_CM ? 0u : margin;
        if (presence->range_cm + enter_margin > boundary) {
            break;
        }
        band++;
    }
    while (band > 0u && presence->range_cm > eye_boundary[band - 1u] + margin) {
        band--;
    }
    presence->eye_band = (uint8_t)band;
}

void presence_update(Presence *presence, uint16_t range_cm)
{
    if (!presence->near) {
        if (range_cm == 0 || range_cm > ENTER_CM) {
            presence->near_samples = 0;
        } else if (++presence->near_samples >= 3u) {
            presence->near = true;
            presence->range_cm = range_cm;
            update_eye_band(presence, 0);
        }
        return;
    }

    if (range_cm == 0 || range_cm >= EXIT_CM) {
        if (++presence->away_samples >= 5u) {
            *presence = (Presence){0};
        }
        return;
    }

    presence->away_samples = 0;
    int delta = (int)range_cm - (int)presence->range_cm;
    presence->range_cm = (uint16_t)((int)presence->range_cm +
        (delta + (delta < 0 ? -1 : 1)) / 2);
    update_eye_band(presence, 1);
}

unsigned darkness_gate(const Darkness *darkness)
{
    unsigned reference = (unsigned)(darkness->reference_q8 / 256);
    return 10u + reference / 20u;
}

void darkness_update(Darkness *darkness, const Pet *pet, uint32_t now)
{
    if (now - pet->boot < PET_CALIBRATION_MS || !darkness->ready) {
        darkness->reference_q8 = (int32_t)pet->filtered * 256;
        darkness->ready = true;
        return;
    }
    int gate = (int)darkness_gate(darkness);
    int32_t current = (int32_t)pet->filtered * 256;
    int drop = (int)((darkness->reference_q8 - current) / 256);
    if (drop < gate / 2) {
        darkness->dipped = false;
    }
    if (drop < gate) {
        darkness->low_samples = 0;
    } else if (!darkness->dipped && ++darkness->low_samples >= 3u) {
        darkness->started_at = now;
        darkness->dipped = true;
    }
    /* Track gradual room changes. Hold the reference while confirming a drop. */
    if (drop < gate || (darkness->dipped && now - darkness->started_at >= STARTLE_MS)) {
        darkness->reference_q8 += (current - darkness->reference_q8) / 90;
    }
}

bool darkness_active(const Darkness *darkness, uint32_t now)
{
    return darkness->started_at != 0 && now - darkness->started_at < STARTLE_MS;
}

RangeFace presence_face(const Presence *left, const Presence *right, int8_t *wider_side)
{
    if (!left->near || !right->near) {
        *wider_side = 0;
        if (!left->near && !right->near) {
            return presence_demo(PET_ASLEEP);
        }
        return (RangeFace){.radius = {left->near ? eye_radius[left->eye_band] : IDLE_EYE_RADIUS,
            right->near ? eye_radius[right->eye_band] : IDLE_EYE_RADIUS},
            .mood = PET_AWAKE};
    }

    int difference = (int)left->range_cm - (int)right->range_cm;
    if (difference >= DIFFERENCE_ENTER_CM) {
        *wider_side = 1;
    } else if (difference <= -DIFFERENCE_ENTER_CM) {
        *wider_side = -1;
    } else if ((*wider_side > 0 && difference <= DIFFERENCE_EXIT_CM) ||
        (*wider_side < 0 && difference >= -DIFFERENCE_EXIT_CM)) {
        *wider_side = 0;
    }
    uint8_t a = eye_radius[left->eye_band];
    uint8_t b = eye_radius[right->eye_band];
    if (*wider_side == 0) {
        a = b = a > b ? a : b;
    } else if ((*wider_side < 0 && a <= b) || (*wider_side > 0 && b <= a)) {
        uint8_t larger = a > b ? a : b;
        a = *wider_side < 0 ? larger : (uint8_t)(larger - 5u);
        b = *wider_side > 0 ? larger : (uint8_t)(larger - 5u);
    }
    return (RangeFace){.radius = {a, b}, .mood = PET_AWAKE};
}

RangeFace presence_demo(PetMood mood)
{
    uint8_t radius = mood == PET_SURPRISED ? 37u : mood == PET_ASLEEP || mood == PET_COMFY ? 0u :
        mood == PET_RESTLESS ? 25u : 13u;
    return (RangeFace){.radius = {radius, radius}, .mood = mood};
}

void petting_sample(Petting *petting, uint32_t now, bool level_high)
{
    bool near = !level_high;
    if (near == petting->near) {
        petting->samples = 0;
    } else if (++petting->samples >= (near ? PETTING_ENTER_SAMPLES : PETTING_RELEASE_SAMPLES)) {
        petting->near = near;
        petting->samples = 0;
    }
    if (petting->near) {
        petting->last_touch = now;
    }
}

bool petting_active(const Petting *petting, uint32_t now)
{
    return petting->last_touch != 0 && now - petting->last_touch < 850u;
}
