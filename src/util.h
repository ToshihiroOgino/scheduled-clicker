#ifndef UTIL_H_
#define UTIL_H_

/**
 * \brief Initialize the critical section used by safe_printf().
 * Must be called once at startup, before any alarm callback (which runs in
 * interrupt context) or the second core can call safe_printf().
 */
void init_safe_printf(bool enabled);

/**
 * \brief A thread-safe printf function that can be called from an alarm
 * callback (interrupt context). init_safe_printf() must have been called first.
 */
void safe_printf(const char *format, ...);

#endif /* UTIL_H_ */
