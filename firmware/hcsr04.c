#include "hcsr04.h"
#include "ti_msp_dl_config.h"

#define PING_INTERVAL_MS 65u
#define ECHO_TIMEOUT_MS 40u
#define TICKS_PER_CM (32u * 58u)   /* TIMG12 at 32 MHz, 58 us/cm */

typedef enum { IDLE, WAIT_RISE, WAIT_FALL, COMPLETE } EchoState;
typedef struct {
    uint32_t trig_pin, echo_pin, trig_mux, echo_mux;
} RangePins;

static const RangePins pins[HCSR04_CHANNELS] = {
    {DL_GPIO_PIN_8, DL_GPIO_PIN_7, IOMUX_PINCM25, IOMUX_PINCM24},
#ifdef SHADOW_PET_HCSR04_DUAL
    {DL_GPIO_PIN_17, DL_GPIO_PIN_6, IOMUX_PINCM43, IOMUX_PINCM23},
#endif
};
static volatile unsigned active_channel = HCSR04_CHANNELS - 1u;
static volatile EchoState state;
static volatile uint32_t rise_count, pulse_ticks;
static uint32_t echo_mask;

void hcsr04_init(void)
{
    const DL_TimerG_ClockConfig clock = {
        .clockSel = DL_TIMER_CLOCK_BUSCLK, .divideRatio = DL_TIMER_CLOCK_DIVIDE_1,
    };
    const DL_TimerG_TimerConfig timer = {
        .period = UINT32_MAX, .timerMode = DL_TIMER_TIMER_MODE_PERIODIC,
        .startTimer = DL_TIMER_STOP,
    };
    DL_TimerG_reset(TIMG12);
    DL_TimerG_enablePower(TIMG12);
    delay_cycles(32u);
    DL_TimerG_setClockConfig(TIMG12, &clock);
    DL_TimerG_initTimerMode(TIMG12, &timer);
    DL_TimerG_enableClock(TIMG12);
    DL_TimerG_startCounter(TIMG12);

    for (unsigned i = 0; i < HCSR04_CHANNELS; i++) {
        const RangePins *sensor = &pins[i];
        DL_GPIO_initDigitalOutput(sensor->trig_mux);
        DL_GPIO_clearPins(GPIOB, sensor->trig_pin);
        DL_GPIO_enableOutput(GPIOB, sensor->trig_pin);
        DL_GPIO_initDigitalInputFeatures(sensor->echo_mux, DL_GPIO_INVERSION_DISABLE,
            DL_GPIO_RESISTOR_NONE, DL_GPIO_HYSTERESIS_ENABLE, DL_GPIO_WAKEUP_DISABLE);
        echo_mask |= sensor->echo_pin;
    }
    uint32_t polarity = DL_GPIO_PIN_7_EDGE_RISE_FALL;
#ifdef SHADOW_PET_HCSR04_DUAL
    polarity |= DL_GPIO_PIN_6_EDGE_RISE_FALL;
#endif
    DL_GPIO_setLowerPinsPolarity(GPIOB, polarity);
    DL_GPIO_clearInterruptStatus(GPIOB, echo_mask);
    DL_GPIO_enableInterrupt(GPIOB, echo_mask);
    NVIC_EnableIRQ(GPIOB_INT_IRQn);
}

void GROUP1_IRQHandler(void)
{
    uint32_t pending = DL_GPIO_getEnabledInterruptStatus(GPIOB, echo_mask);
    DL_GPIO_clearInterruptStatus(GPIOB, pending);
    uint32_t echo = pins[active_channel].echo_pin;
    if (pending & echo) {
        uint32_t count = DL_TimerG_getTimerCount(TIMG12);
        bool high = (DL_GPIO_readPins(GPIOB, echo) & echo) != 0;
        if (state == WAIT_RISE && high) {
            rise_count = count;
            state = WAIT_FALL;
        } else if (state == WAIT_FALL && !high) {
            pulse_ticks = rise_count - count;
            state = COMPLETE;
        }
    }
}

bool hcsr04_poll(uint32_t now, unsigned *channel, uint16_t *range_cm)
{
    static uint32_t ping_at;
    if (state == COMPLETE) {
        uint32_t cm = (pulse_ticks + TICKS_PER_CM / 2u) / TICKS_PER_CM;
        state = IDLE;
        *channel = active_channel;
        *range_cm = (cm >= 2u && cm <= 400u) ? (uint16_t)cm : 0;
        return true;
    }
    if (state != IDLE && now - ping_at >= ECHO_TIMEOUT_MS) {
        state = IDLE;
        *channel = active_channel;
        *range_cm = 0;
        return true;
    }
    if (state == IDLE && now - ping_at >= PING_INTERVAL_MS) {
        ping_at = now;
        /* Only one module transmits at a time. */
        active_channel = (active_channel + 1u) % HCSR04_CHANNELS;
        const RangePins *sensor = &pins[active_channel];
        if (DL_GPIO_readPins(GPIOB, sensor->echo_pin) & sensor->echo_pin) {
            *channel = active_channel;
            *range_cm = 0;
            return true;
        }
        state = WAIT_RISE;
        DL_GPIO_setPins(GPIOB, sensor->trig_pin);
        delay_cycles(480u);
        DL_GPIO_clearPins(GPIOB, sensor->trig_pin);
    }
    return false;
}
