#include "ir.h"

#include "hardware/clocks.h"
#include "hardware/pwm.h"
#include "hardware/uart.h"
#include "pico/stdlib.h"

#define GPIO_PWM_PIN 15
#define GPIO_SENSOR_PIN 16
#define GPIO_IRQ_EVENT_MASK (GPIO_IRQ_EDGE_RISE | GPIO_IRQ_EDGE_FALL)

const int TOGGLE_SIGNAL[] = {
    0,      9004,   13482,  14074,  14611,  15202,  16861,  17478,  17989,
    18605,  20239,  20830,  22490,  23081,  23618,  24209,  24746,  25337,
    26995,  27587,  29246,  29863,  30374,  30965,  32624,  33242,  33753,
    34343,  34880,  35471,  36007,  36599,  38257,  38873,  39385,  39978,
    40511,  41104,  41640,  42231,  43889,  44482,  45018,  45608,  46145,
    46737,  47274,  47864,  48401,  48991,  49528,  50118,  51777,  52371,
    54028,  54620,  55155,  55748,  57405,  57998,  59656,  60248,  61905,
    62498,  64157,  64749,  66407,  66999,  107986, 116997, 121472, 122066,
    122601, 123193, 124850, 125443, 125979, 126572, 128228, 128822, 130479,
    131073, 131608, 132200, 132735, 133327, 134985, 135578, 137236, 137828,
    138363, 138956, 140614, 141206, 141742, 142334, 142870, 143462, 143998,
    144589, 146248, 146840, 147375, 147968, 148503, 149095, 149630, 150223,
    151880, 152472, 153009, 153601, 154136, 154729, 155264, 155856, 156391,
    156983, 157518, 158111, 159769, 160362, 162020, 162611, 163147, 163739,
    165398, 165989, 167648, 168240, 169898, 170491, 172150, 172742, 174400,
    174993,
};
const int TOGGLE_SIGNAL_LENGTH =
    sizeof(TOGGLE_SIGNAL) / sizeof(TOGGLE_SIGNAL[0]);

void init_pwm(uint &pwm_slice, unsigned long &pwm_wrap) {
	gpio_set_function(GPIO_PWM_PIN, GPIO_FUNC_PWM);
	pwm_slice = pwm_gpio_to_slice_num(GPIO_PWM_PIN);
	pwm_config config = pwm_get_default_config();
	// 38kHz
	pwm_wrap = clock_get_hz(clk_sys) / 38000 - 1;
	pwm_config_set_wrap(&config, pwm_wrap);
	pwm_init(pwm_slice, &config, true);
	pwm_set_gpio_level(GPIO_PWM_PIN, 0);
}

/**
 * \brief Play the recorded IR signal using PWM on GPIO_PWM_PIN
 * \return The number of state changes that were not played due to timing issues
 */
int ir_play_signal() {
	if (TOGGLE_SIGNAL_LENGTH == 0) {
		panic("No events to play.\n");
		return -1;
	}

	// Initialize PWM
	uint pwm_slice;
	unsigned long pwm_wrap;
	init_pwm(pwm_slice, pwm_wrap);

	// Play the signal
	bool state = true;
	size_t idx = 0;
	const auto begin_at = time_us_32();
	const auto duty_cycle_on = pwm_wrap / 4;
	const auto duty_cycle_off = 0;

	int state_changed = 0;

	while (idx < TOGGLE_SIGNAL_LENGTH) {
		const auto elapsed = time_us_32() - begin_at;
		if (elapsed >= TOGGLE_SIGNAL[idx]) {
			if (state) {
				pwm_set_gpio_level(GPIO_PWM_PIN, duty_cycle_on);
			} else {
				pwm_set_gpio_level(GPIO_PWM_PIN, duty_cycle_off);
			}
			state_changed++;
			state = !state;
			idx++;
		}
	}

	// Disable PWM
	gpio_init(GPIO_PWM_PIN);

	return TOGGLE_SIGNAL_LENGTH - state_changed;
}
