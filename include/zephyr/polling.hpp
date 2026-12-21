// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <array>
#include <chrono>
#include <cstddef>
#include <optional>
#include <tuple>
#include "zephyr/message_queue.hpp"
#include "zephyr/semaphore.hpp"
#include "zephyr/tick_timer.hpp"

namespace zephyr
{
/// @brief  A poll signal: an event that a @ref poll_event can wait on, carrying a result value.
class signal final : public ::k_poll_signal
{
  public:
    // kernel objects are neither copyable nor movable
    signal(const signal&) = delete;
    signal& operator=(const signal&) = delete;
    signal(signal&&) = delete;
    signal& operator=(signal&&) = delete;

    /// @brief  Constructs a signal in the unsignaled state.
    signal() { ::k_poll_signal_init(this); }
    ~signal() = default;

    /// @brief  Signals the signal with a result value, waking the threads polling it.
    ///         It stays signaled until @ref reset.
    /// @param  result: the value to store in the signal
    /// @remark Thread and ISR context callable
    void raise(int result) { std::ignore = ::k_poll_signal_raise(this, result); }

    /// @brief  Resets the signal to the unsignaled state.
    /// @remark Thread and ISR context callable
    void reset() { ::k_poll_signal_reset(this); }

    /// @brief  Reads the state of the signal.
    /// @return The result value if the signal is signaled, empty otherwise
    /// @remark Thread and ISR context callable
    [[nodiscard]] std::optional<int> check() const
    {
        unsigned int signaled = 0;
        int result = 0;
        ::k_poll_signal_check(const_cast<signal*>(this), &signaled, &result);
        if (signaled == 0U)
        {
            return std::nullopt;
        }
        return result;
    }
};

/// @brief  The description of one condition for @ref poll_for, which only notifies
///         about the condition: the polling thread still has to take the semaphore,
///         or get the message.
/// @note   Unlike the kernel objects, the descriptions are copyable, so they can
///         be collected in an array. Don't copy one while it is being polled.
class poll_event final : public ::k_poll_event
{
  public:
    /// @brief  Waits for the signal to be raised.
    /// @param  sig: the signal to wait for
    explicit poll_event(::k_poll_signal& sig)
    {
        ::k_poll_event_init(this, K_POLL_TYPE_SIGNAL, K_POLL_MODE_NOTIFY_ONLY, &sig);
    }

    /// @brief  Waits for the message queue to have a message.
    /// @param  msgq: the message queue to wait for
    explicit poll_event(::k_msgq& msgq)
    {
        ::k_poll_event_init(this, K_POLL_TYPE_MSGQ_DATA_AVAILABLE, K_POLL_MODE_NOTIFY_ONLY, &msgq);
    }

    /// @brief  Waits for the semaphore to be available.
    /// @param  sem: the semaphore to wait for
    explicit poll_event(::k_sem& sem)
    {
        ::k_poll_event_init(this, K_POLL_TYPE_SEM_AVAILABLE, K_POLL_MODE_NOTIFY_ONLY, &sem);
    }

    /// @brief  Clears the state that the last poll left, before polling again.
    void reset_state() { this->state = K_POLL_STATE_NOT_READY; }
};

/// @brief  Waits until at least one of the conditions is fulfilled, at most the given
///         time duration. The fulfilled conditions are marked in their @c state field.
/// @param  events: the conditions to wait for
/// @param  rel_time: duration to wait for a condition
/// @return 0 if a condition is fulfilled, -EAGAIN if timed out,
///         -EINTR if the poll was interrupted (e.g. a polled queue was flushed)
/// @remark Thread context callable
template <std::size_t N, class Rep, class Period>
[[nodiscard]] int poll_for(std::array<::k_poll_event, N>& events,
                           const std::chrono::duration<Rep, Period>& rel_time)
{
    return ::k_poll(events.data(), static_cast<int>(events.size()), to_timeout(rel_time));
}

/// @brief  Waits until at least one of the conditions is fulfilled, at most until
///         the given deadline. The fulfilled conditions are marked in their @c state field.
/// @param  events: the conditions to wait for
/// @param  abs_time: deadline to wait until a condition is fulfilled
/// @return 0 if a condition is fulfilled, -EAGAIN if timed out,
///         -EINTR if the poll was interrupted (e.g. a polled queue was flushed)
/// @remark Thread context callable
template <std::size_t N, class Clock, class Duration>
[[nodiscard]] int poll_until(std::array<::k_poll_event, N>& events,
                             const std::chrono::time_point<Clock, Duration>& abs_time)
{
    return poll_for(events, duration_until(abs_time));
}

} // namespace zephyr
