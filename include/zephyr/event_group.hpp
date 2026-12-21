// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <chrono>
#include <cstdint>
#include <limits>
#include "zephyr/tick_timer.hpp"

namespace zephyr
{
/// @brief  The flags of an @ref event_group.
using events = std::uint32_t;

/// @brief  This class is a lightweight condition variable, allows threads to block
///         until a combination of flags has been set. The key difference to a condition variable
///         is that here the waiting side chooses the wait strategy:
///          1. whether to wait for a combination of flags (all) or one of many (any)
///          2. whether to consume the flag when receiving it (default) or not (shared)
/// @note   The member functions name the type @c zephyr::events, as @ref ::k_event
///         has a member named @c events.
class event_group final : public ::k_event
{
  public:
    // kernel objects are neither copyable nor movable
    event_group(const event_group&) = delete;
    event_group& operator=(const event_group&) = delete;
    event_group(event_group&&) = delete;
    event_group& operator=(event_group&&) = delete;

    /// @brief  Constructs an event_group with no flags set.
    /// @remark Thread context callable
    event_group() { ::k_event_init(this); }
    ~event_group() = default;

    /// @brief  Sets the provided flags in the condition.
    /// @param  flags: the flags to activate
    /// @return The flags of @p flags that were already set before
    /// @remark Thread and ISR context callable
    zephyr::events set(zephyr::events flags) { return ::k_event_post(this, flags); }

    /// @brief  Removes the provided flags from the condition.
    /// @param  flags: the flags to deactivate
    /// @return The flags of @p flags that were set before
    /// @remark Thread and ISR context callable
    zephyr::events clear(zephyr::events flags) { return ::k_event_clear(this, flags); }

    /// @brief  Modifies the provided flags in the condition according to the mask.
    /// @param  flags: the flags to activate/deactivate
    /// @param  mask: the mask determining which flags to modify
    /// @return The flags of @p mask that were set before
    /// @remark Thread and ISR context callable
    zephyr::events modify(zephyr::events flags, zephyr::events mask)
    {
        return ::k_event_set_masked(this, flags, mask);
    }

    /// @brief  Reads the current flags status.
    /// @return The currently active flags
    /// @remark Thread and ISR context callable
    [[nodiscard]] zephyr::events get() const
    {
        return ::k_event_test(const_cast<event_group*>(this),
                              std::numeric_limits<zephyr::events>::max());
    }

    /// @brief  Blocks the current thread until any of the provided flags is raised.
    ///         When a flag unblocks the thread, it will be cleared.
    /// @param  flags: selection of flags to wait on
    /// @param  rel_time: duration to wait for the activation
    /// @return the raised flag(s) that caused the activation, or 0 if timed out
    /// @remark Thread context callable
    template <class Rep, class Period>
    [[nodiscard]] zephyr::events wait_any_for(zephyr::events flags,
                                              const std::chrono::duration<Rep, Period>& rel_time)
    {
        return ::k_event_wait_safe(this, flags, false, to_timeout(rel_time));
    }

    /// @brief  Blocks the current thread until any of the provided flags is raised.
    ///         When a flag unblocks the thread, it will be cleared.
    /// @param  flags: selection of flags to wait on
    /// @param  abs_time: deadline to wait for the activation
    /// @return the raised flag(s) that caused the activation, or 0 if timed out
    /// @remark Thread context callable
    template <class Clock, class Duration>
    [[nodiscard]] zephyr::events
    wait_any_until(zephyr::events flags, const std::chrono::time_point<Clock, Duration>& abs_time)
    {
        return wait_any_for(flags, duration_until(abs_time));
    }

    /// @brief  Blocks the current thread indefinitely until any of the provided flags is raised.
    ///         When a flag unblocks the thread, it will be cleared.
    /// @param  flags: selection of flags to wait on
    /// @return the raised flag(s) that caused the activation
    /// @remark Thread context callable
    zephyr::events wait_any(zephyr::events flags) { return wait_any_for(flags, forever); }

    /// @brief  Blocks the current thread until all of the provided flags are raised.
    ///         When the thread is unblocked, the required flags will be cleared.
    /// @param  flags: combination of flags to wait on
    /// @param  rel_time: duration to wait for the activation
    /// @return the raised flag(s) that caused the activation, or 0 if timed out
    /// @remark Thread context callable
    template <class Rep, class Period>
    [[nodiscard]] zephyr::events wait_all_for(zephyr::events flags,
                                              const std::chrono::duration<Rep, Period>& rel_time)
    {
        return ::k_event_wait_all_safe(this, flags, false, to_timeout(rel_time));
    }

    /// @brief  Blocks the current thread until all of the provided flags are raised.
    ///         When the thread is unblocked, the required flags will be cleared.
    /// @param  flags: combination of flags to wait on
    /// @param  abs_time: deadline to wait for the activation
    /// @return the raised flag(s) that caused the activation, or 0 if timed out
    /// @remark Thread context callable
    template <class Clock, class Duration>
    [[nodiscard]] zephyr::events
    wait_all_until(zephyr::events flags, const std::chrono::time_point<Clock, Duration>& abs_time)
    {
        return wait_all_for(flags, duration_until(abs_time));
    }

    /// @brief  Blocks the current thread indefinitely until all of the provided flags are raised.
    ///         When the thread is unblocked, the required flags will be cleared.
    /// @param  flags: combination of flags to wait on
    /// @return the raised flag(s) that caused the activation
    /// @remark Thread context callable
    zephyr::events wait_all(zephyr::events flags) { return wait_all_for(flags, forever); }

    /// @brief  Blocks the current thread until any of the provided flags is raised.
    ///         Doesn't modify the flags upon activation.
    /// @param  flags: selection of flags to wait on
    /// @param  rel_time: duration to wait for the activation
    /// @return the raised flag(s) that caused the activation, or 0 if timed out
    /// @remark Thread context callable
    template <class Rep, class Period>
    [[nodiscard]] zephyr::events
    shared_wait_any_for(zephyr::events flags, const std::chrono::duration<Rep, Period>& rel_time)
    {
        return ::k_event_wait(this, flags, false, to_timeout(rel_time));
    }

    /// @brief  Blocks the current thread until any of the provided flags is raised.
    ///         Doesn't modify the flags upon activation.
    /// @param  flags: selection of flags to wait on
    /// @param  abs_time: deadline to wait for the activation
    /// @return the raised flag(s) that caused the activation, or 0 if timed out
    /// @remark Thread context callable
    template <class Clock, class Duration>
    [[nodiscard]] zephyr::events
    shared_wait_any_until(zephyr::events flags,
                          const std::chrono::time_point<Clock, Duration>& abs_time)
    {
        return shared_wait_any_for(flags, duration_until(abs_time));
    }

    /// @brief  Blocks the current thread indefinitely until any of the provided flags is raised.
    ///         Doesn't modify the flags upon activation.
    /// @param  flags: selection of flags to wait on
    /// @return the raised flag(s) that caused the activation
    /// @remark Thread context callable
    zephyr::events shared_wait_any(zephyr::events flags)
    {
        return shared_wait_any_for(flags, forever);
    }

    /// @brief  Blocks the current thread until all of the provided flags are raised.
    ///         Doesn't modify the flags upon activation.
    /// @param  flags: combination of flags to wait on
    /// @param  rel_time: duration to wait for the activation
    /// @return the raised flag(s) that caused the activation, or 0 if timed out
    /// @remark Thread context callable
    template <class Rep, class Period>
    [[nodiscard]] zephyr::events
    shared_wait_all_for(zephyr::events flags, const std::chrono::duration<Rep, Period>& rel_time)
    {
        return ::k_event_wait_all(this, flags, false, to_timeout(rel_time));
    }

    /// @brief  Blocks the current thread until all of the provided flags are raised.
    ///         Doesn't modify the flags upon activation.
    /// @param  flags: combination of flags to wait on
    /// @param  abs_time: deadline to wait for the activation
    /// @return the raised flag(s) that caused the activation, or 0 if timed out
    /// @remark Thread context callable
    template <class Clock, class Duration>
    [[nodiscard]] zephyr::events
    shared_wait_all_until(zephyr::events flags,
                          const std::chrono::time_point<Clock, Duration>& abs_time)
    {
        return shared_wait_all_for(flags, duration_until(abs_time));
    }

    /// @brief  Blocks the current thread indefinitely until all of the provided flags are raised.
    ///         Doesn't modify the flags upon activation.
    /// @param  flags: combination of flags to wait on
    /// @return the raised flag(s) that caused the activation
    /// @remark Thread context callable
    zephyr::events shared_wait_all(zephyr::events flags)
    {
        return shared_wait_all_for(flags, forever);
    }
};

} // namespace zephyr
