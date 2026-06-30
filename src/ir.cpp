#include "ir.h"

#include "hardware/clocks.h"
#include "hardware/pwm.h"
#include "hardware/uart.h"
#include "pico/stdlib.h"

IR::IR(uint pwm_pin)
    : pwm_pin(pwm_pin), pwm_slice(pwm_gpio_to_slice_num(pwm_pin)),
      pwm_wrap(clock_get_hz(clk_sys) / 38000 - 1) {
	mutex_init(&mtx);
}

IR::~IR() { gpio_deinit(pwm_pin); }

void _init_pwm(uint pwm_pin, uint pwm_slice, uint16_t pwm_wrap) {
	gpio_set_function(pwm_pin, GPIO_FUNC_PWM);
	pwm_config config = pwm_get_default_config();
	pwm_config_set_wrap(&config, pwm_wrap);
	pwm_init(pwm_slice, &config, true);
	pwm_set_gpio_level(pwm_pin, 0);
}

int IR::play() {
	mutex_enter_blocking(&mtx);

	_init_pwm(pwm_pin, pwm_slice, pwm_wrap);

	// Play the signal
	bool is_high = true;
	size_t idx = 0;
	const auto begin_at = time_us_32();
	const auto duty_cycle_on = pwm_wrap / 4;
	const auto duty_cycle_off = 0;
	int num_edge = 0;
	while (idx < signal_data.size()) {
		const auto elapsed = time_us_32() - begin_at;
		if (elapsed >= signal_data[idx]) {
			if (is_high) {
				pwm_set_gpio_level(pwm_pin, duty_cycle_on);
			} else {
				pwm_set_gpio_level(pwm_pin, duty_cycle_off);
			}
			num_edge++;
			is_high = !is_high;
			idx++;
		}
	}

	// Disable PWM
	gpio_deinit(pwm_pin);

	mutex_exit(&mtx);
	return signal_data.size() - num_edge;
}
