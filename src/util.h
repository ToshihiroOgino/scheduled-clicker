#ifndef UTIL_H_
#define UTIL_H_

#include <format>
#include <string_view>
#include <utility>

/**
 * \brief Initialize the critical section used by safe_printf().
 * Must be called once at startup, before any alarm callback (which runs in
 * interrupt context) or the second core can call safe_printf().
 */
void init_safe_printf(bool enable);

/**
 * \brief Write an already-formatted message. Prefer safe_printf().
 */
void safe_write(std::string_view message);

/**
 * \brief A thread-safe logging function that can be called from an alarm
 * callback (interrupt context). init_safe_printf() must have been called first.
 */
template <typename... Args>
void safe_printf(std::format_string<Args...> format, Args &&...args) {
  safe_write(std::format(format, std::forward<Args>(args)...));
}

#endif /* UTIL_H_ */
