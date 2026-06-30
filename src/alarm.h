#ifndef ALARM_H_
#define ALARM_H_

#include <functional>
#include <pico/critical_section.h>

extern critical_section_t *__alarm_cs;

void init_alarm();
void set_alarm_at(int hour, int minute, int second,
                  std::function<void()> alarm_fn);
void set_alarm_after(int delay_ms, std::function<void()> alarm_fn);
void safe_printf(const char *format, ...);

#endif /* ALARM_H_ */
