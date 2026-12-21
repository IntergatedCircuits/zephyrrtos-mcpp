// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <limits>
#include <ratio>
#include <utility>
#include <type_traits>
#include <zephyr/kernel.h>

namespace zephyr
{
/// @brief  A @ref TrivialClock class that wraps the Zephyr kernel tick counter (the uptime).
/// @note   Without @c CONFIG_TIMEOUT_64BIT, the tick count is 32 bits wide and wraps around.
///         Deadlines given to the _until APIs are then compared with a wrap-safe signed
///         difference, so they must lie within half of the tick range from the current time.
class tick_timer
{
  public:
    using rep = ::k_ticks_t;
    using period = std::ratio<1, Z_HZ_ticks>;
    using duration = std::chrono::duration<rep, period>;
    using time_point = std::chrono::time_point<tick_timer>;
    static constexpr bool is_steady = true;

    /// @brief  Wraps the current kernel tick count into a clock time point.
    /// @return The current tick count as time_point
    /// @remark Thread and ISR context callable
    [[nodiscard]] static time_point now()
    {
        return time_point{duration{static_cast<rep>(::k_uptime_ticks())}};
    }
};

/// @brief  Dedicated @ref tick_timer::duration expression that ensures
///         infinite wait time on an operation.
inline constexpr tick_timer::duration forever{K_TICKS_FOREVER};

/// @deprecated Renamed to @ref forever, as some C libraries' @c <math.h> declares
///             an @c infinity() function, which makes it ambiguous after
///             @c using @c namespace @c zephyr.
[[deprecated("renamed to forever")]] inline constexpr tick_timer::duration infinity = forever;

namespace detail
{
/// @brief  The longest finite wait time, in ticks. @c K_TICKS_FOREVER is -1, which is
///         the maximum of the unsigned 32-bit tick type; the signed 64-bit one has no
///         other reserved positive value.
inline constexpr tick_timer::rep max_finite_ticks =
    std::numeric_limits<tick_timer::rep>::max() - (std::is_signed_v<tick_timer::rep> ? 0 : 1);

/// @brief  The largest count of a duration of @p Period, which converts to ticks
///         without overflowing the conversion and without exceeding @ref max_finite_ticks.
template <class Period>
consteval std::intmax_t max_convertible_count()
{
    // ticks per unit of Period: num / den, the conversion multiplies by num first
    using ratio = std::ratio_divide<Period, tick_timer::period>;
    constexpr auto imax = std::numeric_limits<std::intmax_t>::max();
    constexpr auto no_overflow = imax / ratio::num;
    constexpr auto max_units = static_cast<std::intmax_t>(max_finite_ticks) / ratio::num;
    constexpr auto in_range = (max_units > imax / ratio::den) ? imax : max_units * ratio::den;
    return std::min(no_overflow, in_range);
}
} // namespace detail

/// @brief  Converts a duration to the underlying tick count.
///         The result is rounded up, so a wait lasts at least the given duration,
///         and it is saturated below @ref forever, so a finite duration never
///         turns into an infinite wait. Negative durations convert to 0.
/// @param  rel_time: time duration
/// @return Tick count
template <class Rep, class Period>
[[nodiscard]] constexpr tick_timer::rep to_ticks(const std::chrono::duration<Rep, Period>& rel_time)
{
    if (rel_time <= rel_time.zero())
    {
        return 0;
    }
    constexpr auto limit = detail::max_convertible_count<Period>();
    if constexpr (std::is_floating_point_v<Rep>)
    {
        if (rel_time.count() > static_cast<Rep>(limit))
        {
            return detail::max_finite_ticks;
        }
    }
    else
    {
        if (std::cmp_greater(rel_time.count(), limit))
        {
            return detail::max_finite_ticks;
        }
    }
    return std::min(std::chrono::ceil<tick_timer::duration>(rel_time).count(),
                    detail::max_finite_ticks);
}

/// @brief  Converts a @ref tick_timer::duration to the underlying tick count.
///         This is the only conversion that yields an infinite wait, for @ref forever.
///         Other negative durations convert to 0 (the kernel would take them as absolute
///         timeouts).
/// @param  rel_time: time duration in ticks
/// @return Tick count
[[nodiscard]] constexpr tick_timer::rep to_ticks(const tick_timer::duration& rel_time)
{
    if ((rel_time == forever) || (rel_time >= tick_timer::duration::zero()))
    {
        return rel_time.count();
    }
    return 0;
}

/// @brief  Converts @ref tick_timer::time_point to the underlying tick count.
/// @param  time: time point from the start of the tick_timer
/// @return Tick count
[[nodiscard]] constexpr tick_timer::rep to_ticks(const tick_timer::time_point& time)
{
    return time.time_since_epoch().count();
}

/// @brief  Converts a duration to a kernel timeout, the same way as @ref to_ticks.
/// @param  rel_time: time duration
/// @return The relative kernel timeout
template <class Rep, class Period>
[[nodiscard]] constexpr ::k_timeout_t to_timeout(const std::chrono::duration<Rep, Period>& rel_time)
{
    return Z_TIMEOUT_TICKS(to_ticks(rel_time));
}

#ifdef CONFIG_TIMEOUT_64BIT
/// @brief  Converts a @ref tick_timer::time_point to an absolute kernel timeout.
/// @param  time: the deadline
/// @return The absolute kernel timeout
[[nodiscard]] constexpr ::k_timeout_t to_timeout(const tick_timer::time_point& time)
{
    return K_TIMEOUT_ABS_TICKS(to_ticks(time));
}
#endif

/// @brief  Calculates the remaining time until a deadline.
/// @param  abs_time: the deadline
/// @return The remaining time, or zero if the deadline has passed
template <class Clock, class Duration>
[[nodiscard]] auto duration_until(const std::chrono::time_point<Clock, Duration>& abs_time)
{
    const auto now = Clock::now();
    using result_type = decltype(abs_time - now);
    return (abs_time > now) ? result_type(abs_time - now) : result_type::zero();
}

/// @brief  Calculates the remaining time until a @ref tick_timer deadline.
///         The deadline is rounded up to a tick. The tick counter wraps around without
///         @c CONFIG_TIMEOUT_64BIT, so the deadline is compared with a signed difference:
///         it must lie within half of the tick range from the current time.
/// @param  abs_time: the deadline
/// @return The remaining time, or zero if the deadline has passed
template <class Duration>
[[nodiscard]] tick_timer::duration
duration_until(const std::chrono::time_point<tick_timer, Duration>& abs_time)
{
    using signed_rep = std::make_signed_t<tick_timer::rep>;
    using unsigned_rep = std::make_unsigned_t<tick_timer::rep>;
    using wide_rep = std::common_type_t<typename Duration::rep, tick_timer::rep>;
    using wide_ticks = std::chrono::duration<wide_rep, tick_timer::period>;

    // round the deadline up to a tick, then truncate it to the tick counter's width
    auto deadline = std::chrono::duration_cast<wide_ticks>(abs_time.time_since_epoch());
    if (deadline < abs_time.time_since_epoch())
    {
        deadline += wide_ticks(1);
    }
    // the difference is calculated unsigned, so that it wraps around instead of overflowing
    const auto diff = static_cast<signed_rep>(
        static_cast<unsigned_rep>(static_cast<unsigned_rep>(deadline.count()) -
                                  static_cast<unsigned_rep>(to_ticks(tick_timer::now()))));
    return (diff > 0) ? tick_timer::duration(static_cast<tick_timer::rep>(diff))
                      : tick_timer::duration::zero();
}

} // namespace zephyr
