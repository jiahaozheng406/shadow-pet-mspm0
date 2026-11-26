#include "tjc.h"

#include <stddef.h>
#include <string.h>

#define RGB(r, g, b) (((r) >> 3) * 2048 + ((g) >> 2) * 32 + ((b) >> 3))
#define BACKGROUND RGB(10, 15, 31)
#define CARD RGB(21, 29, 52)
#define INK RGB(16, 23, 48)
#define MUTED RGB(146, 167, 204)
#define WHITE RGB(248, 250, 255)
#define TRACK RGB(39, 50, 78)
#define MINT RGB(153, 245, 200)
#define GOLD RGB(255, 208, 118)
#define PINK RGB(255, 157, 205)
#define LAVENDER RGB(185, 176, 255)
#define ORANGE RGB(255, 136, 85)
#define MOTION_MS 320u

#ifndef SHADOW_PET_HCSR04
static const unsigned mood_color[] = {MINT, GOLD, PINK, LAVENDER, ORANGE, GOLD};
#endif
static char tx[2400];
static size_t tx_length, tx_read;
static bool tx_overflow;

static void append(const char *text)
{
    size_t length = strlen(text);
    if (length <= sizeof tx - tx_length) {
        memcpy(tx + tx_length, text, length);
        tx_length += length;
    } else {
        tx_overflow = true;
    }
}

static char *decimal(char buffer[12], int value)
{
    char *p = buffer + 11;
    unsigned n = value < 0 ? 0u - (unsigned)value : (unsigned)value;
    *p = '\0';
    do {
        *--p = (char)('0' + n % 10u);
        n /= 10u;
    } while (n);
    if (value < 0) {
        *--p = '-';
    }
    return p;
}

#ifndef SHADOW_PET_HCSR04
static const char *temperature_text(char buffer[24], const char *prefix,
    int tenths, const char *suffix)
{
    char whole[12];
    char *end = buffer;
    while (*prefix) {
        *end++ = *prefix++;
    }
    if (tenths < 0) {
        *end++ = '-';
        tenths = -tenths;
    }
    const char *integer = decimal(whole, tenths / 10);
    while (*integer) {
        *end++ = *integer++;
    }
    *end++ = '.';
    *end++ = (char)('0' + tenths % 10);
    while (*suffix) {
        *end++ = *suffix++;
    }
    *end = '\0';
    return buffer;
}
#endif

static void command(const char *name, const int *params, size_t count, const char *label)
{
    size_t start = tx_length;
    char number[12];
    tx_overflow = false;
    append(name);
    for (size_t i = 0; i < count; i++) {
        append(i ? "," : " ");
        append(decimal(number, params[i]));
    }
    if (label) {
        append(",\"");
        append(label);
        append("\"");
    }
    append("\xff\xff\xff");
    if (tx_overflow) {
        tx_length = start;
    }
}

static void rect(int x, int y, int w, int h, int color)
{
    command("fill", (int[]){x, y, w, h, color}, 5, NULL);
}

static void dot(int x, int y, int radius, int color)
{
    command("cirs", (int[]){x, y, radius, color}, 4, NULL);
}

static void stroke(int x, int y, int x2, int y2, int color)
{
    command("line", (int[]){x, y, x2, y2, color}, 5, NULL);
}

static void label(int x, int y, int w, int h, int ink, int paper, const char *text)
{
    command("xstr", (int[]){x, y, w, h, 0, ink, paper, 0, 1, 1}, 10, text);
}

#ifndef SHADOW_PET_HCSR04
static void shell(void)
{
    command("cls", (int[]){BACKGROUND}, 1, NULL);
    rect(12, 12, 4, 23, LAVENDER);
    label(23, 10, 162, 25, WHITE, BACKGROUND, "SHADOW PET");
    rect(12, 46, 191, 155, CARD);
    rect(212, 46, 96, 155, CARD);
    label(222, 53, 77, 20, MUTED, CARD, "LIGHT ADC");
    label(222, 151, 77, 20, MUTED, CARD, "TEMP");
    rect(12, 211, 296, 22, CARD);
    label(20, 212, 126, 20, MUTED, CARD, "S1: SENSORS");
    label(152, 212, 151, 20, MUTED, CARD, "S2 HOLD: RESET");
}

static void eye_pair(PetMood mood, bool blink)
{
    for (int x = 81; x <= 135; x += 54) {
        if (mood == PET_HEART) {
            dot(x - 5, 119, 6, INK);
            dot(x + 5, 119, 6, INK);
            for (int row = 0; row < 10; row += 2) {
                rect(x - 9 + row, 122 + row, 19 - 2 * row, 2, INK);
            }
        } else if (mood == PET_SUNNY) {
            rect(x - 11, 122, 23, 5, INK);
            rect(x - 2, 113, 5, 23, INK);
        } else if (mood == PET_ASLEEP || blink) {
            rect(x - 11, 125, 23, 4, INK);
        } else {
            dot(x, 124, mood == PET_SURPRISED ? 13 : 10, INK);
            dot(x + 3, 120, 3, WHITE);
        }
    }
}

static void restless_motion(bool right)
{
    int direction = right ? 4 : -4;
    rect(68, 113, 26, 23, ORANGE);
    rect(122, 113, 26, 23, ORANGE);
    for (int x = 81; x <= 135; x += 54) {
        dot(x + direction, 124, 8, INK);
        dot(x + direction + 2, 121, 2, WHITE);
    }
    rect(96, 136, 24, 16, ORANGE);
    dot(108 + direction, 143, right ? 7 : 4, INK);
    rect(29, 112, 18, 43, CARD);
    rect(170, 112, 18, 43, CARD);
    int x = right ? 172 : 31;
    stroke(x, 132, x + 11, 123, GOLD);
    stroke(x + 11, 123, x + 9, 135, GOLD);
    stroke(x + 9, 135, x + 16, 129, GOLD);
    stroke(x + 4, 145, x + 13, 141, ORANGE);
}

static void face(PetMood mood, bool blink)
{
    int color = (int)mood_color[mood];
    rect(13, 47, 189, 153, CARD);
    label(23, 53, 165, 20, color, CARD, pet_name(mood));
    dot(74, 100, 17, color);
    dot(142, 100, 17, color);
    dot(74, 100, 8, WHITE);
    dot(142, 100, 8, WHITE);
    rect(76, 108, 65, 48, color);
    dot(76, 132, 24, color);
    dot(141, 132, 24, color);
    dot(71, 141, 4, PINK);
    dot(145, 141, 4, PINK);
    if (mood == PET_RESTLESS) {
        restless_motion(false);
        return;
    }
    eye_pair(mood, blink);
    if (mood == PET_SURPRISED) {
        dot(108, 142, 7, INK);
    } else if (mood == PET_ASLEEP) {
        rect(104, 141, 9, 4, INK);
        label(158, 74, 30, 22, LAVENDER, CARD, "Zz");
    } else if (mood == PET_SUNNY) {
        dot(108, 142, 7, INK);
        stroke(163, 91, 175, 83, GOLD);
        stroke(168, 102, 184, 101, GOLD);
        stroke(53, 91, 41, 83, GOLD);
        stroke(48, 102, 32, 101, GOLD);
    } else {
        stroke(99, 140, 103, 145, INK);
        rect(103, 145, 11, 2, INK);
        stroke(113, 145, 117, 140, INK);
    }
    rect(75, 176, 67, 3, TRACK);
    dot(78 + 12 * mood, 177, 4, color);
}

static void sensors(const Pet *pet, uint16_t raw, bool adc_ok, bool manual,
    const Breath *breath, PetMood mood)
{
    bool warming = mood == PET_RESTLESS;
    char number[12];
    char degrees[24];
    int delta = pet_light_delta(pet);
    int contrast = delta < 0 ? -delta : delta;
    int threshold = pet->threshold;
    int width = adc_ok ? contrast * 74 / (2 * threshold) : 0;
    int accent = warming ? ORANGE : pet->direction ? GOLD : MINT;
    bool temp_ok = adc_ok && breath->temperature != BREATH_TEMP_UNKNOWN;
    const char *mode = !adc_ok ? "ADC ERR" : warming ? "BREATH!" :
        temp_ok && !breath->ready ? "CALIBRATE" :
        manual ? "S2 DEMO" : pet->direction < 0 ? "SHADOW" :
        pet->direction > 0 ? "SUNBEAM" : "LIVE";

    label(213, 12, 95, 22, accent, CARD, mode);
    label(222, 76, 75, 23, WHITE, CARD, adc_ok ? decimal(number, raw) : "--");
    rect(222, 105, 74, 6, TRACK);
    if (width > 0) {
        rect(222, 105, width > 74 ? 74 : width, 6, accent);
    }
    rect(259, 104, 1, 8, WHITE);
    label(222, 117, 74, 19, MUTED, CARD, adc_ok ? decimal(number, delta) : "--");
    rect(222, 141, 74, 1, TRACK);
    label(222, 168, 82, 17, warming ? ORANGE : LAVENDER, CARD,
        temp_ok ? temperature_text(degrees, "", breath->temperature, " C") : "--");
    label(222, 184, 82, 16, MUTED, CARD,
        temp_ok ? temperature_text(degrees, "PEAK+", breath->peak, "") : "PEAK --");
}
#endif

static void light_panel(uint16_t raw, int baseline, unsigned gate, bool adc_ok,
    const LightPanel *panel, bool full)
{
    static const char *const titles[] = {"LIVE ADC", "BASE", "MIN", "MAX", "SPAN", "GATE"};
    static int last_values[6];
    static const char *last_status;
    if (full) {
        command("cls", (int[]){BACKGROUND}, 1, NULL);
        label(16, 10, 190, 25, WHITE, BACKGROUND, "D1 SENSOR TEST");
        label(16, 40, 285, 22, MUTED, BACKGROUND, "COVER D1, THEN SHINE A LIGHT");
        for (int i = 0; i < 6; i++) {
            int x = 16 + 100 * (i % 3);
            int y = 68 + 58 * (i / 3);
            rect(x, y, 88, 51, CARD);
            label(x + 8, y + 4, 72, 20, MUTED, CARD, titles[i]);
        }
        label(16, 213, 286, 20, MUTED, BACKGROUND, "S1: BACK TO PET");
    }
    bool valid = adc_ok && panel->low <= panel->high;
    const int values[] = {raw, baseline, panel->low, panel->high,
        panel->high - panel->low, (int)gate};
    char number[12];
    for (int i = 0; i < 6; i++) {
        int value = valid ? values[i] : -1;
        if (!full && last_values[i] == value) {
            continue;
        }
        last_values[i] = value;
        int x = 24 + 100 * (i % 3);
        int y = 94 + 58 * (i / 3);
        label(x, y, 72, 20, i == 4 ? GOLD : MINT, CARD,
            valid ? decimal(number, values[i]) : "--");
    }
    const char *status = !adc_ok ? "ADC TIMEOUT" : raw <= 16 ? "NEAR MIN. ADD LIGHT" :
        raw >= 4079 ? "NEAR MAX. COVER D1" : "WATCH MIN, MAX AND SPAN";
    if (full || last_status != status) {
        label(16, 185, 286, 20, valid ? WHITE : GOLD, BACKGROUND, status);
        last_status = status;
    }
}

#ifdef SHADOW_PET_HCSR04
static int face_body(PetMood mood)
{
    return mood == PET_COMFY ? RGB(104, 65, 93) : mood == PET_RESTLESS ? RGB(151, 63, 35) :
        mood == PET_SURPRISED ? RGB(66, 53, 113) : RGB(29, 61, 73);
}

static int face_accent(PetMood mood)
{
    return mood == PET_COMFY ? RGB(255, 224, 204) : mood == PET_RESTLESS ? GOLD :
        mood == PET_SURPRISED ? LAVENDER : mood == PET_ASLEEP ? MUTED : MINT;
}

static void draw_eye(unsigned side, int radius, int previous, int body, int accent, bool comfy)
{
    int x = side == 0 ? 119 : 201;
    const int y = 113;
    if (radius < previous) {
        dot(x, y, previous, body);
    }
    if (comfy) {
        dot(x, y + 4, 17, accent);
        rect(x - 17, y + 6, 35, 17, body);
        dot(x, y + 6, 13, body);
        return;
    }
    if (!radius) {
        stroke(x - 11, y, x - 8, y + 3, accent);
        rect(x - 8, y + 3, 17, 3, accent);
        stroke(x + 8, y + 3, x + 11, y, accent);
        return;
    }

    dot(x, y, radius, accent);
    dot(x, y + radius / 9, radius * 3 / 5, INK);
    dot(x - radius / 5, y - radius / 8, 1 + radius / 7, WHITE);
}

static void draw_face(PetMood mood, int body, int accent, bool clear_heat)
{
    if (clear_heat) {
        rect(136, 31, 49, 36, BACKGROUND);
    }
    dot(86, 64, 23, body);
    dot(234, 64, 23, body);
    dot(86, 64, 13, TRACK);
    dot(234, 64, 13, TRACK);
    rect(82, 70, 157, 103, body);
    dot(82, 121, 51, body);
    dot(238, 121, 51, body);
    int cheek = mood == PET_COMFY ? PINK : accent;
    dot(68, 140, 6, cheek);
    dot(252, 140, 6, cheek);
    if (mood == PET_RESTLESS) {
        for (int x = 142; x <= 178; x += 18) {
            stroke(x, 59, x + 5, 53, ORANGE);
            stroke(x + 5, 53, x, 45, GOLD);
            stroke(x, 45, x + 5, 38, GOLD);
        }
    }
    if (mood == PET_COMFY) {
        dot(160, 143, 14, accent);
        rect(146, 129, 29, 14, body);
        dot(160, 141, 10, body);
    } else if (mood == PET_SURPRISED || mood == PET_RESTLESS) {
        dot(160, 150, 7, accent);
        dot(160, 150, 4, body);
    } else if (mood == PET_ASLEEP) {
        rect(151, 149, 19, 3, accent);
    } else {
        stroke(151, 146, 156, 151, accent);
        rect(156, 151, 9, 2, accent);
        stroke(164, 151, 169, 146, accent);
    }
    const char *state = mood == PET_COMFY ? "SO COMFY" :
        mood == PET_RESTLESS ? "HOT" : mood == PET_SURPRISED ? "DARK" :
        mood == PET_ASLEEP ? "SLEEP" : "AFRAID";
    dot(118, 204, 14, CARD);
    dot(202, 204, 14, CARD);
    rect(118, 190, 85, 29, CARD);
    command("xstr", (int[]){118, 192, 85, 25, 0, accent, CARD, 1, 1, 1}, 10, state);
}

void tjc_range_update(uint32_t now, const RangeFace *view,
    uint16_t raw, bool adc_ok, const LightPanel *panel, const Darkness *darkness)
{
    static bool initialized, last_panel, synced;
    static RangeFace last;
    static uint32_t last_meter;

    if (now < 1500u || tx_read != tx_length) {
        return;
    }
    tx_read = tx_length = 0;
    if (!synced) {
        /* Finish any partial UART command left by a previous MCU reset. */
        append("\xff\xff\xff");
        synced = true;
    }
    if (panel->open) {
        if (!last_panel || now - last_meter >= 200u) {
            light_panel(raw, (int)(darkness->reference_q8 / 256), darkness_gate(darkness),
                adc_ok && darkness->ready, panel, !last_panel);
            last_panel = true;
            last_meter = now;
        }
        return;
    }

    bool full = !initialized || last_panel;
    last_panel = false;
    initialized = true;
    if (full) {
        command("cls", (int[]){BACKGROUND}, 1, NULL);
    }
    int body = face_body(view->mood);
    int accent = face_accent(view->mood);
    bool redraw_face = full || view->mood != last.mood;
    if (redraw_face) {
        draw_face(view->mood, body, accent, !full && last.mood == PET_RESTLESS);
    }
    for (unsigned side = 0; side < 2; side++) {
        if (redraw_face || view->radius[side] != last.radius[side]) {
            draw_eye(side, view->radius[side], redraw_face ? 0 : last.radius[side],
                body, accent, view->mood == PET_COMFY);
        }
    }
    last = *view;
}
#else
void tjc_update(uint32_t now, PetMood mood, const Pet *pet, uint16_t raw,
    bool adc_ok, bool manual, const Breath *breath, const LightPanel *panel)
{
    static bool initialized, last_blink, last_motion, last_panel;
    static PetMood last_mood;
    static uint32_t last_meter, last_motion_at;
    if (now < 1500u || tx_read != tx_length) {
        return;
    }
    tx_read = tx_length = 0;
    if (panel->open) {
        if (!last_panel || now - last_meter >= 200u) {
            light_panel(raw, (int)(pet->baseline_q8 / 256), pet->threshold,
                adc_ok, panel, !last_panel);
            last_panel = true;
            last_meter = now;
        }
        return;
    }
    bool blink = mood == PET_AWAKE && now % 4800u >= 4350u;
    bool full = !initialized || last_panel;
    last_panel = false;
    bool changed = full || mood != last_mood;
    bool warming = mood == PET_RESTLESS;
    if (changed) {
        if (full) {
            shell();
            initialized = true;
        }
        face(mood, blink);
        last_mood = mood;
        last_blink = blink;
        last_motion = false;
        last_motion_at = now;
    } else if (warming && now - last_motion_at >= MOTION_MS) {
        last_motion = !last_motion;
        restless_motion(last_motion);
        last_motion_at = now;
    } else if (blink != last_blink) {
        rect(69, 112, 24, 24, MINT);
        rect(123, 112, 24, 24, MINT);
        eye_pair(mood, blink);
        last_blink = blink;
    }
    if (changed || now - last_meter >= (warming ? 800u : 400u)) {
        sensors(pet, raw, adc_ok, manual, breath, mood);
        last_meter = now;
    }
}
#endif

bool tjc_next_byte(uint8_t *byte)
{
    if (tx_read == tx_length) {
        return false;
    }
    *byte = (uint8_t)tx[tx_read++];
    return true;
}
