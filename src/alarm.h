#ifndef ALARM_H_
#define ALARM_H_

#include <functional>

void set_alarm_at(int hour, int minute, int second,
                  std::function<void()> alarm_fn);
void set_alarm_after(int delay_ms, std::function<void()> alarm_fn);

#endif /* ALARM_H_ */
