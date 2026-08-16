#ifndef ALARM_H_
#define ALARM_H_

#include <functional>

/**
 * \brief Initialize the default alarm pool used by set_alarm_at() and
 * set_alarm_after(). Must be called once at startup, before any alarm is set.
 */
void init_alarm();

void set_alarm_at(int hour, int minute, int second,
                  std::function<void()> alarm_fn);
void set_alarm_after(int delay_ms, std::function<void()> alarm_fn);

#endif /* ALARM_H_ */
