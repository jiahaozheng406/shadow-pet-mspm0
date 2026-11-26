/*
 * Copyright (c) 2022, Texas Instruments Incorporated
 * All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
 *
 * *  Redistributions of source code must retain the above copyright
 *    notice, this list of conditions and the following disclaimer.
 *
 * *  Redistributions in binary form must reproduce the above copyright
 *    notice, this list of conditions and the following disclaimer in the
 *    documentation and/or other materials provided with the distribution.
 *
 * *  Neither the name of Texas Instruments Incorporated nor the names of
 *    its contributors may be used to endorse or promote products derived
 *    from this software without specific prior written permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS"
 * AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO,
 * THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR
 * PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT OWNER OR
 * CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL,
 * EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
 * PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS;
 * OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY,
 * WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR
 * OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE,
 * EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

/* OPA/ADC and backchannel setup adapted from TI's LP-MSPM0G3507
 * out_of_box/ti_msp_dl_config.c. The pet scans ADC0 by software trigger.
 */
#include "ti_msp_dl_config.h"
#include "pet.h"
#ifdef SHADOW_PET_TJC
#include "tjc.h"
#endif
#ifdef SHADOW_PET_HCSR04
#include "hcsr04.h"
#include "presence.h"
#endif

#include <string.h>

#define CPU_HZ 32000000u
#define RGB_RED DL_GPIO_PIN_26
#define RGB_GREEN DL_GPIO_PIN_27
#define RGB_BLUE DL_GPIO_PIN_22
#define RGB_ALL (RGB_RED | RGB_GREEN | RGB_BLUE)
#define BUTTON DL_GPIO_PIN_21
#define DIAGNOSTIC_BUTTON DL_GPIO_PIN_18
#define PETTING_INPUT DL_GPIO_PIN_19  /* PB19, BoosterPack 23 */
#define OSC_DELAY 32u
#ifndef SHADOW_PET_TJC
#define OLED_I2C I2C1
#define OLED_FIFO_BYTES 8u
#endif

static volatile uint32_t milliseconds;
static volatile uint32_t led_mask;
static volatile uint8_t blue_duty;
#ifndef SHADOW_PET_TJC
static uint8_t desired[1024];
static uint8_t shown[1024];
static uint8_t known_pages;
static uint8_t oled_address;
static uint8_t page_cursor;
#endif

void SysTick_Handler(void)
{
    milliseconds++;
    uint32_t pins = led_mask;
    if ((milliseconds & 7u) < blue_duty) {
        pins |= RGB_BLUE;
    }
    DL_GPIO_clearPins(GPIOB, RGB_ALL & ~pins);
    DL_GPIO_setPins(GPIOB, pins);
}

static void io_init(void)
{
    DL_GPIO_initDigitalOutput(IOMUX_PINCM57);
    DL_GPIO_initDigitalOutput(IOMUX_PINCM58);
    DL_GPIO_initDigitalOutput(IOMUX_PINCM50);
    DL_GPIO_clearPins(GPIOB, RGB_ALL);
    DL_GPIO_enableOutput(GPIOB, RGB_ALL);

    DL_GPIO_initDigitalInputFeatures(IOMUX_PINCM49, DL_GPIO_INVERSION_DISABLE,
        DL_GPIO_RESISTOR_PULL_UP, DL_GPIO_HYSTERESIS_ENABLE, DL_GPIO_WAKEUP_DISABLE);

#ifdef SHADOW_PET_TJC
    DL_GPIO_initDigitalInputFeatures(IOMUX_PINCM40, DL_GPIO_INVERSION_DISABLE,
        DL_GPIO_RESISTOR_PULL_UP, DL_GPIO_HYSTERESIS_ENABLE, DL_GPIO_WAKEUP_DISABLE);
    DL_GPIO_initPeripheralOutputFunction(IOMUX_PINCM19, IOMUX_PINCM19_PF_UART1_TX);
#else
    DL_GPIO_initPeripheralInputFunction(IOMUX_PINCM15, IOMUX_PINCM15_PF_I2C1_SCL);
    DL_GPIO_initPeripheralInputFunction(IOMUX_PINCM16, IOMUX_PINCM16_PF_I2C1_SDA);
    DL_GPIO_enableHiZ(IOMUX_PINCM15);
    DL_GPIO_enableHiZ(IOMUX_PINCM16);
#endif
    DL_GPIO_initPeripheralOutputFunction(IOMUX_PINCM21, IOMUX_PINCM21_PF_UART0_TX);
#ifdef SHADOW_PET_HCSR04
    DL_GPIO_initDigitalInputFeatures(IOMUX_PINCM45, DL_GPIO_INVERSION_DISABLE,
        DL_GPIO_RESISTOR_PULL_UP, DL_GPIO_HYSTERESIS_ENABLE, DL_GPIO_WAKEUP_DISABLE);
#endif
}

static void adc_init(void)
{
    static const DL_OPA_Config opa = {
        .pselChannel = DL_OPA_PSEL_IN0_POS,
        .nselChannel = DL_OPA_NSEL_IN0_NEG,
        .mselChannel = DL_OPA_MSEL_OPEN,
        .gain = DL_OPA_GAIN_N0_P1,
        .outputPinState = DL_OPA_OUTPUT_PIN_ENABLED,
        .choppingMode = DL_OPA_CHOPPING_MODE_DISABLE,
    };
    static const DL_ADC12_ClockConfig clock = {
        .clockSel = DL_ADC12_CLOCK_SYSOSC,
        .divideRatio = DL_ADC12_CLOCK_DIVIDE_4,
        .freqRange = DL_ADC12_CLOCK_FREQ_RANGE_24_TO_32,
    };
    DL_OPA_reset(OPA0);
    DL_ADC12_reset(ADC0);
    DL_OPA_enablePower(OPA0);
    DL_ADC12_enablePower(ADC0);
    delay_cycles(OSC_DELAY);
    DL_SYSCTL_setVBOOSTConfig(DL_SYSCTL_VBOOST_ONALWAYS);
    DL_SYSCTL_enableMFCLK();
    DL_OPA_disableRailToRailInput(OPA0);
    DL_OPA_setGainBandwidth(OPA0, DL_OPA_GBW_HIGH);
    DL_OPA_init(OPA0, (DL_OPA_Config *)&opa);
    DL_OPA_enable(OPA0);

    DL_ADC12_setClockConfig(ADC0, (DL_ADC12_ClockConfig *)&clock);
#ifdef SHADOW_PET_TJC
    DL_ADC12_initSeqSample(ADC0, DL_ADC12_REPEAT_MODE_DISABLED,
        DL_ADC12_SAMPLING_SOURCE_AUTO, DL_ADC12_TRIG_SRC_SOFTWARE,
        DL_ADC12_SEQ_START_ADDR_00, DL_ADC12_SEQ_END_ADDR_01,
        DL_ADC12_SAMP_CONV_RES_12_BIT, DL_ADC12_SAMP_CONV_DATA_FORMAT_UNSIGNED);
    DL_ADC12_configConversionMem(ADC0, DL_ADC12_MEM_IDX_1, DL_ADC12_INPUT_CHAN_5,
        DL_ADC12_REFERENCE_VOLTAGE_VDDA, DL_ADC12_SAMPLE_TIMER_SOURCE_SCOMP0,
        DL_ADC12_AVERAGING_MODE_DISABLED, DL_ADC12_BURN_OUT_SOURCE_DISABLED,
        DL_ADC12_TRIGGER_MODE_AUTO_NEXT, DL_ADC12_WINDOWS_COMP_MODE_DISABLED);
#else
    DL_ADC12_initSingleSample(ADC0, DL_ADC12_REPEAT_MODE_DISABLED,
        DL_ADC12_SAMPLING_SOURCE_AUTO, DL_ADC12_TRIG_SRC_SOFTWARE,
        DL_ADC12_SAMP_CONV_RES_12_BIT, DL_ADC12_SAMP_CONV_DATA_FORMAT_UNSIGNED);
#endif
    DL_ADC12_configConversionMem(ADC0, DL_ADC12_MEM_IDX_0, DL_ADC12_INPUT_CHAN_7,
        DL_ADC12_REFERENCE_VOLTAGE_VDDA, DL_ADC12_SAMPLE_TIMER_SOURCE_SCOMP0,
        DL_ADC12_AVERAGING_MODE_DISABLED, DL_ADC12_BURN_OUT_SOURCE_DISABLED,
        DL_ADC12_TRIGGER_MODE_AUTO_NEXT, DL_ADC12_WINDOWS_COMP_MODE_DISABLED);
    DL_ADC12_setSampleTime0(ADC0, 160u);
    DL_ADC12_setPowerDownMode(ADC0, DL_ADC12_POWER_DOWN_MODE_MANUAL);
}

static bool adc_read(uint16_t *value)
{
    uint32_t ready = DL_ADC12_INTERRUPT_MEM0_RESULT_LOADED;
#ifdef SHADOW_PET_TJC
    ready |= DL_ADC12_INTERRUPT_MEM1_RESULT_LOADED;
#endif
    DL_ADC12_clearInterruptStatus(ADC0, ready);
    DL_ADC12_enableConversions(ADC0);
    DL_ADC12_startConversion(ADC0);
    uint32_t start = milliseconds;
    while ((DL_ADC12_getRawInterruptStatus(ADC0, ready) & ready) != ready) {
        if (milliseconds - start >= 2u) {
            DL_ADC12_stopConversion(ADC0);
            DL_ADC12_disableConversions(ADC0);
            return false;
        }
    }
    *value = DL_ADC12_getMemResult(ADC0, DL_ADC12_MEM_IDX_0);
    return true;
}

static void uart_init(UART_Regs *uart, uint16_t baud_integer, uint8_t baud_fraction)
{
    static const DL_UART_Main_ClockConfig clock = {
        .clockSel = DL_UART_MAIN_CLOCK_BUSCLK,
        .divideRatio = DL_UART_MAIN_CLOCK_DIVIDE_RATIO_1,
    };
    static const DL_UART_Main_Config config = {
        .mode = DL_UART_MAIN_MODE_NORMAL,
        .direction = DL_UART_MAIN_DIRECTION_TX,
        .flowControl = DL_UART_MAIN_FLOW_CONTROL_NONE,
        .parity = DL_UART_MAIN_PARITY_NONE,
        .wordLength = DL_UART_MAIN_WORD_LENGTH_8_BITS,
        .stopBits = DL_UART_MAIN_STOP_BITS_ONE,
    };
    DL_UART_Main_reset(uart);
    DL_UART_Main_enablePower(uart);
    delay_cycles(OSC_DELAY);
    DL_UART_Main_setClockConfig(uart, (DL_UART_Main_ClockConfig *)&clock);
    DL_UART_Main_init(uart, (DL_UART_Main_Config *)&config);
    DL_UART_Main_setOversampling(uart, DL_UART_MAIN_OVERSAMPLING_RATE_16X);
    DL_UART_Main_setBaudRateDivisor(uart, baud_integer, baud_fraction);
    DL_UART_Main_enableFIFOs(uart);
    DL_UART_Main_enable(uart);
}

static void uart_text(const char *text)
{
    while (*text) {
        uint32_t start = milliseconds;
        while (DL_UART_Main_isTXFIFOFull(UART0)) {
            if (milliseconds - start >= 2u) {
                return;
            }
        }
        DL_UART_Main_transmitData(UART0, (uint8_t)*text++);
    }
}

static void uart_number(uint16_t value)
{
    char buffer[6] = {0};
    unsigned i = sizeof buffer - 1u;
    do {
        buffer[--i] = (char)('0' + value % 10u);
        value /= 10u;
    } while (value);
    uart_text(buffer + i);
}

#ifdef SHADOW_PET_TJC

static int board_temperature(uint32_t total, unsigned samples)
{
    /* TI out_of_box/thermistor.c regression, evaluated with fewer multiplies. */
    if (samples == 0 || total < samples * 1200u || total > samples * 2750u) {
        return BREATH_TEMP_UNKNOWN;
    }
    float voltage = (float)total / (float)samples * (3.30f / 4096.0f);
    float celsius = (((-1.158754f * voltage + 48.69521f) * voltage - 198.8841f) *
        voltage + 472.8797f) * voltage - 423.2811f;
    return (int)(celsius * 10 + (celsius < 0 ? -0.5f : 0.5f));
}
#else
static void i2c_init(void)
{
    static const DL_I2C_ClockConfig clock = {
        .clockSel = DL_I2C_CLOCK_BUSCLK, .divideRatio = DL_I2C_CLOCK_DIVIDE_1,
    };
    DL_I2C_reset(OLED_I2C);
    DL_I2C_enablePower(OLED_I2C);
    delay_cycles(OSC_DELAY);
    DL_I2C_setClockConfig(OLED_I2C, (DL_I2C_ClockConfig *)&clock);
    DL_I2C_disableAnalogGlitchFilter(OLED_I2C);
    DL_I2C_resetControllerTransfer(OLED_I2C);
    DL_I2C_setTimerPeriod(OLED_I2C, 7u);
    DL_I2C_enableControllerClockStretching(OLED_I2C);
    DL_I2C_enableController(OLED_I2C);
}

static bool i2c_write(uint8_t address, uint8_t control, const uint8_t *data, unsigned length)
{
    const uint32_t errors = DL_I2C_INTERRUPT_CONTROLLER_NACK |
                            DL_I2C_INTERRUPT_CONTROLLER_ARBITRATION_LOST;
    const uint32_t done = DL_I2C_INTERRUPT_CONTROLLER_TX_DONE;
    uint8_t packet[OLED_FIFO_BYTES] = {control};
    memcpy(packet + 1, data, length);

    uint32_t start = milliseconds;
    while (!(DL_I2C_getControllerStatus(OLED_I2C) & DL_I2C_CONTROLLER_STATUS_IDLE) ||
           (DL_I2C_getControllerStatus(OLED_I2C) & DL_I2C_CONTROLLER_STATUS_BUSY_BUS)) {
        if (milliseconds - start >= 4u) {
            return false;
        }
    }
    DL_I2C_clearInterruptStatus(OLED_I2C, errors | done);
    DL_I2C_flushControllerTXFIFO(OLED_I2C);
    if (DL_I2C_fillControllerTXFIFO(OLED_I2C, packet, length + 1u) != length + 1u) {
        return false;
    }
    DL_I2C_startControllerTransfer(OLED_I2C, address, DL_I2C_CONTROLLER_DIRECTION_TX, length + 1u);
    start = milliseconds;
    for (;;) {
        uint32_t flags = DL_I2C_getRawInterruptStatus(OLED_I2C, errors | done);
        if ((flags & errors) || milliseconds - start >= 4u) {
            return false;
        }
        if (flags & done) {
            return true;
        }
    }
}

static bool oled_init(uint8_t address)
{
    /* A command and its parameters stay within the same transaction. */
    static const uint8_t commands[][8] = {
        {5, 0xae, 0xd5, 0x80, 0xa8, 0x3f},
        {5, 0xd3, 0x00, 0x40, 0x8d, 0x14},
        {6, 0x20, 0x00, 0xa1, 0xc8, 0xda, 0x12},
        {6, 0x81, 0x7f, 0xd9, 0xf1, 0xdb, 0x40},
        {4, 0xa4, 0xa6, 0x2e, 0xaf},
    };
    for (unsigned i = 0; i < sizeof commands / sizeof commands[0]; i++) {
        if (!i2c_write(address, 0x00, commands[i] + 1, commands[i][0])) {
            return false;
        }
    }
    known_pages = 0;
    return true;
}

static bool oled_update_page(void)
{
    for (unsigned pass = 0; pass < 8; pass++) {
        unsigned page = page_cursor;
        page_cursor = (page_cursor + 1u) & 7u;
        unsigned offset = page * 128u;
        if ((known_pages & (1u << page)) && !memcmp(desired + offset, shown + offset, 128)) {
            continue;
        }

        uint8_t position[] = {0x21, 0, 127, 0x22, (uint8_t)page, (uint8_t)page};
        if (!i2c_write(oled_address, 0x00, position, sizeof position)) {
            return false;
        }
        for (unsigned column = 0; column < 128; column += OLED_FIFO_BYTES - 1u) {
            unsigned length = 128u - column;
            if (length >= OLED_FIFO_BYTES) {
                length = OLED_FIFO_BYTES - 1u;
            }
            if (!i2c_write(oled_address, 0x40, desired + offset + column, length)) {
                return false;
            }
        }
        memcpy(shown + offset, desired + offset, 128);
        known_pages |= (uint8_t)(1u << page);
        break;
    }
    return true;
}
#endif

static void show_led(PetMood mood, uint32_t now, bool shadow)
{
    led_mask = 0;
    blue_duty = 0;
    switch (mood) {
    case PET_AWAKE:
        led_mask = RGB_GREEN | (shadow ? RGB_RED : 0u);
        break;
    case PET_SURPRISED:
        led_mask = RGB_RED | RGB_GREEN;
        break;
    case PET_HEART:
        led_mask = RGB_RED | RGB_BLUE;
        break;
    case PET_COMFY:
        led_mask = RGB_RED;
        blue_duty = 4;
        break;
    case PET_RESTLESS:
        led_mask = (now % 520u < 260u) ? RGB_RED : RGB_RED | RGB_GREEN;
        break;
    case PET_SUNNY:
        led_mask = RGB_RED | RGB_GREEN;
        blue_duty = 1;
        break;
    case PET_ASLEEP: {
        uint32_t phase = now % 2400u;
        if (phase > 1200u) {
            phase = 2400u - phase;
        }
        blue_duty = (uint8_t)(phase / 150u);
        break;
    }
    }
}

int main(void)
{
    SYSCFG_DL_init();
    io_init();
    adc_init();
#ifdef SHADOW_PET_HCSR04
    hcsr04_init();
    Presence presence[HCSR04_CHANNELS] = {0};
    Darkness darkness = {0};
    Petting petting = {0};
    int8_t wider_side = 0;
    unsigned range_channel = 0;
    uint16_t range_cm = 0;
#endif
    uart_init(UART0, 17u, 23u);   /* 115200, XDS110 backchannel. */
#ifdef SHADOW_PET_TJC
    uart_init(UART1, 208u, 21u);  /* 9600, PA8 to the display RX. */
    Breath breath;
    breath_reset(&breath);
    LightPanel panel = {0};
    bool diagnostic_held = false;
    uint32_t diagnostic_pressed_at = 0;
    uint32_t last_temperature = 0;
    uint32_t temperature_sum = 0;
    unsigned temperature_samples = 0;
#else
    i2c_init();
#endif
    SysTick_Config(CPU_HZ / 1000u);

    Pet pet;
    pet_reset(&pet, 0);
    PetMood manual_mood = PET_AWAKE;
    bool held = false, manual = false;
    uint32_t pressed_at = 0, manual_at = 0;
    uint32_t last_sample = 0, last_report = 0;
#ifndef SHADOW_PET_TJC
    uint32_t last_frame = 0, last_probe = 0;
#endif
    uint16_t raw = 0;
    bool adc_ok = false;
    uart_text("ShadowPet LP-MSPM0G3507\r\n");

    for (;;) {
        uint32_t now = milliseconds;
        if (now - last_sample >= 20u) {
            last_sample = now;
#ifdef SHADOW_PET_HCSR04
            petting_sample(&petting, now, (DL_GPIO_readPins(GPIOB, PETTING_INPUT) & PETTING_INPUT) != 0);
#endif
            adc_ok = adc_read(&raw);
            if (adc_ok) {
                pet_tick(&pet, now, raw);
#ifdef SHADOW_PET_HCSR04
                darkness_update(&darkness, &pet, now);
#endif
#ifdef SHADOW_PET_TJC
                if (panel.open) {
                    if (raw < panel.low) { panel.low = raw; }
                    if (raw > panel.high) { panel.high = raw; }
                }
                temperature_sum += DL_ADC12_getMemResult(ADC0, DL_ADC12_MEM_IDX_1);
                temperature_samples++;
#endif
            }
#ifdef SHADOW_PET_TJC
            bool diagnostic_pressed = (DL_GPIO_readPins(GPIOA, DIAGNOSTIC_BUTTON) & DIAGNOSTIC_BUTTON) == 0;
            if (diagnostic_pressed && !diagnostic_held) {
                diagnostic_pressed_at = now;
            } else if (!diagnostic_pressed && diagnostic_held && now - diagnostic_pressed_at >= 35u) {
                panel = (LightPanel){.low = 4095u, .open = !panel.open};
            }
            diagnostic_held = diagnostic_pressed;

            if (now - last_temperature >= BREATH_SAMPLE_MS) {
                last_temperature = now;
                breath_sample(&breath, now, board_temperature(temperature_sum, temperature_samples));
                temperature_sum = 0;
                temperature_samples = 0;
            }
#endif
            bool pressed = (DL_GPIO_readPins(GPIOB, BUTTON) & BUTTON) == 0;
            if (pressed && !held) {
                pressed_at = now;
            } else if (!pressed && held && now - pressed_at >= 35u) {
                if (now - pressed_at >= 800u) {
                    pet_reset(&pet, now);
                    manual = false;
#ifdef SHADOW_PET_HCSR04
                    darkness = (Darkness){0};
                    petting = (Petting){0};
#endif
#ifdef SHADOW_PET_TJC
                    breath_reset(&breath);
                    last_temperature = now;
                    temperature_sum = 0;
                    temperature_samples = 0;
#endif
                } else {
#ifdef SHADOW_PET_HCSR04
                    manual_mood = manual_mood == PET_AWAKE ? PET_SURPRISED :
                        manual_mood == PET_SURPRISED ? PET_RESTLESS :
                        manual_mood == PET_RESTLESS ? PET_ASLEEP : PET_AWAKE;
#else
                    manual_mood = (PetMood)((manual_mood + 1u) % 4u);
#endif
                    manual_at = now;
                    manual = true;
                }
            }
            held = pressed;
        }

        if (manual && now - manual_at >= 3000u) {
            manual = false;
        }
#ifdef SHADOW_PET_HCSR04
        if (hcsr04_poll(now, &range_channel, &range_cm)) {
            presence_update(&presence[range_channel], range_cm);
        }
        RangeFace view = presence_face(&presence[0], &presence[HCSR04_CHANNELS - 1u],
            &wider_side);
        PetMood mood = petting_active(&petting, now) ? PET_COMFY :
            manual ? manual_mood : breath_active(&breath, now) ? PET_RESTLESS :
            darkness_active(&darkness, now) ? PET_SURPRISED : view.mood;
        bool light_shadow = false;
#else
        PetMood mood = manual ? manual_mood : pet.mood;
        bool light_shadow = pet.direction < 0;
#ifdef SHADOW_PET_TJC
        if (breath_active(&breath, now)) {
            mood = PET_RESTLESS;
        }
#endif
#endif
#ifdef SHADOW_PET_TJC
        if (panel.open) {
            led_mask = 0;
            blue_duty = 0;
        } else
#endif
        {
            show_led(mood, now, !manual && light_shadow);
        }
#ifdef SHADOW_PET_TJC
#ifdef SHADOW_PET_HCSR04
        if (manual || mood != view.mood) {
            view = presence_demo(mood);
        }
        tjc_range_update(now, &view, raw, adc_ok, &panel, &darkness);
#else
        tjc_update(now, mood, &pet, raw, adc_ok, manual, &breath, &panel);
#endif
        uint8_t byte;
        while (!DL_UART_Main_isTXFIFOFull(UART1) && tjc_next_byte(&byte)) {
            DL_UART_Main_transmitData(UART1, byte);
        }
#else
        if (now - last_frame >= 75u) {
            last_frame = now;
            pet_draw(mood, now, desired);
        }
        if (oled_address == 0 && now >= 120u && (last_probe == 0 || now - last_probe >= 2000u)) {
            last_probe = now;
            i2c_init();
            if (oled_init(0x3c)) {
                oled_address = 0x3c;
            } else if (oled_init(0x3d)) {
                oled_address = 0x3d;
            }
        }
        if (oled_address && !oled_update_page()) {
            oled_address = 0;
            last_probe = now;
        }
#endif
        if (now - last_report >= 250u) {
            last_report = now;
            uart_text(adc_ok ? "adc=" : "adc=TIMEOUT; last=");
            uart_number(raw);
            uart_text(" base=");
            uart_number((uint16_t)(pet.baseline_q8 / 256));
            uart_text(" gate=");
            uart_number(pet.threshold);
            uart_text(pet.direction < 0 ? " shadow=1" : " shadow=0");
            uart_text(" mode=");
            uart_text(manual ? "BUTTON/" : (now - pet.boot < PET_CALIBRATION_MS ? "CAL/" : "AUTO/"));
            uart_text(pet_name(mood));
#ifdef SHADOW_PET_HCSR04
            uart_text(" sensor=");
            uart_number((uint16_t)(range_channel + 1u));
            uart_text(" range_cm=");
            if (range_cm) { uart_number(range_cm); } else { uart_text("--"); }
#endif
#ifdef SHADOW_PET_TJC
            if (breath.temperature != BREATH_TEMP_UNKNOWN) {
                uart_text(" temp_tenths=");
                if (breath.temperature < 0) { uart_text("-"); }
                uart_number((uint16_t)(breath.temperature < 0 ? -breath.temperature : breath.temperature));
                uart_text(" heat_peak_tenths=");
                uart_number((uint16_t)breath.peak);
            }
            uart_text(" display=TJC_TX\r\n");
#else
            uart_text(oled_address == 0x3c ? " oled=3C\r\n" :
                      oled_address == 0x3d ? " oled=3D\r\n" : " oled=NONE\r\n");
#endif
        }
        __WFI();
    }
}
