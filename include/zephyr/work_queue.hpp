// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <chrono>
#include <span>
#include "zephyr/polling.hpp"
#include "zephyr/tick_timer.hpp"

namespace zephyr
{
/// @brief  A work item: a function that a work queue thread calls when the item is submitted.
/// @note   The submit and schedule functions return the kernel's result:
///         0 if the item was already queued, 1 if it got queued, 2 if it was running
///         and got queued again, or a negative errno if it can't be queued.
class work final : public ::k_work
{
  public:
    // kernel objects are neither copyable nor movable
    work(const work&) = delete;
    work& operator=(const work&) = delete;
    work(work&&) = delete;
    work& operator=(work&&) = delete;

    /// @brief  Constructs an idle work item.
    /// @param  fn: the function to call when the item is processed
    explicit work(void (*fn)(work*))
    {
        ::k_work_init(this, reinterpret_cast<k_work_handler_t>(fn));
    }
    ~work() = default;

    /// @brief  Queues the item to the system work queue.
    /// @return The submission result, see @ref work
    /// @remark Thread and ISR context callable
    int submit() { return ::k_work_submit(this); }

    /// @brief  Queues the item to the given work queue.
    /// @param  queue: the work queue that processes the item
    /// @return The submission result, see @ref work
    /// @remark Thread and ISR context callable
    int submit(::k_work_q& queue) { return ::k_work_submit_to_queue(&queue, this); }

    /// @brief  Removes the item from its queue, if it hasn't started running yet.
    /// @return 0 if the item is idle now, or the busy status bits (@c K_WORK_RUNNING etc.)
    /// @remark Thread and ISR context callable
    int cancel() { return ::k_work_cancel(this); }

    /// @brief  Determines if the item is queued, or running.
    /// @return true if the item is pending, false if it is idle
    /// @remark Thread and ISR context callable
    [[nodiscard]] bool is_pending() const { return ::k_work_is_pending(this); }
};

/// @brief  A work item that gets queued when one of its poll events is fulfilled,
///         or when the timeout expires.
class work_poll final : public ::k_work_poll
{
  public:
    // kernel objects are neither copyable nor movable
    work_poll(const work_poll&) = delete;
    work_poll& operator=(const work_poll&) = delete;
    work_poll(work_poll&&) = delete;
    work_poll& operator=(work_poll&&) = delete;

    /// @brief  Constructs an idle work item.
    /// @param  fn: the function to call when the item is processed
    explicit work_poll(void (*fn)(work_poll*))
    {
        ::k_work_poll_init(this, reinterpret_cast<k_work_handler_t>(fn));
    }
    ~work_poll() = default;

    /// @brief  Starts watching the events, to queue the item to the system work queue.
    /// @param  events: the conditions to watch, they must stay valid until the item runs
    /// @param  rel_time: the time after which the item is queued without any event
    /// @return 0 if the item started watching the events, a negative errno otherwise
    /// @remark Thread context callable
    template <class Rep, class Period>
    int submit(std::span<poll_event> events, const std::chrono::duration<Rep, Period>& rel_time)
    {
        return ::k_work_poll_submit(this, events.data(), static_cast<int>(events.size()),
                                    to_timeout(rel_time));
    }

    /// @brief  Starts watching the events, to queue the item to the given work queue.
    /// @param  queue: the work queue that processes the item
    /// @param  events: the conditions to watch, they must stay valid until the item runs
    /// @param  rel_time: the time after which the item is queued without any event
    /// @return 0 if the item started watching the events, a negative errno otherwise
    /// @remark Thread context callable
    template <class Rep, class Period>
    int submit(::k_work_q& queue, std::span<poll_event> events,
               const std::chrono::duration<Rep, Period>& rel_time)
    {
        return ::k_work_poll_submit_to_queue(&queue, this, events.data(),
                                             static_cast<int>(events.size()), to_timeout(rel_time));
    }

    /// @brief  Stops watching the events, if the item isn't queued yet.
    /// @return 0 if the item is canceled, -EINVAL if it is already queued or done
    /// @remark Thread and ISR context callable
    int cancel() { return ::k_work_poll_cancel(this); }
};

/// @brief  A work item that is queued after a delay.
///         The schedule functions return the same results as @ref work::submit.
class work_delayable final : public ::k_work_delayable
{
  public:
    // kernel objects are neither copyable nor movable
    work_delayable(const work_delayable&) = delete;
    work_delayable& operator=(const work_delayable&) = delete;
    work_delayable(work_delayable&&) = delete;
    work_delayable& operator=(work_delayable&&) = delete;

    /// @brief  Constructs an idle work item.
    /// @param  fn: the function to call when the item is processed
    explicit work_delayable(void (*fn)(work_delayable*))
    {
        ::k_work_init_delayable(this, reinterpret_cast<k_work_handler_t>(fn));
    }
    ~work_delayable() = default;

    /// @brief  Determines if the item is scheduled, queued, or running.
    /// @return true if the item is pending, false if it is idle
    /// @remark Thread and ISR context callable
    [[nodiscard]] bool is_pending() const { return ::k_work_delayable_is_pending(this); }

    /// @brief  The time when the scheduled item will be queued.
    /// @return The deadline of the delay, or the epoch if the item isn't scheduled
    /// @remark Thread and ISR context callable
    [[nodiscard]] tick_timer::time_point expiration() const
    {
        return tick_timer::time_point(tick_timer::duration(::k_work_delayable_expires_get(this)));
    }

    /// @brief  The time left until the scheduled item will be queued.
    /// @return The remaining delay, or zero if the item isn't scheduled
    /// @remark Thread and ISR context callable
    [[nodiscard]] tick_timer::duration remaining_time() const
    {
        return tick_timer::duration(::k_work_delayable_remaining_get(this));
    }

    /// @brief  Schedules the item to the system work queue, if it isn't scheduled yet.
    /// @param  rel_time: the delay before the item is queued
    /// @return The submission result, see @ref work
    /// @remark Thread and ISR context callable
    template <class Rep, class Period>
    int schedule(const std::chrono::duration<Rep, Period>& rel_time)
    {
        return ::k_work_schedule(this, to_timeout(rel_time));
    }

    /// @brief  Schedules the item to the given work queue, if it isn't scheduled yet.
    /// @param  queue: the work queue that processes the item
    /// @param  rel_time: the delay before the item is queued
    /// @return The submission result, see @ref work
    /// @remark Thread and ISR context callable
    template <class Rep, class Period>
    int schedule(::k_work_q& queue, const std::chrono::duration<Rep, Period>& rel_time)
    {
        return ::k_work_schedule_for_queue(&queue, this, to_timeout(rel_time));
    }

    /// @brief  Schedules the item to the system work queue, replacing the pending delay.
    /// @param  rel_time: the delay before the item is queued
    /// @return The submission result, see @ref work
    /// @remark Thread and ISR context callable
    template <class Rep, class Period>
    int reschedule(const std::chrono::duration<Rep, Period>& rel_time)
    {
        return ::k_work_reschedule(this, to_timeout(rel_time));
    }

    /// @brief  Schedules the item to the given work queue, replacing the pending delay.
    /// @param  queue: the work queue that processes the item
    /// @param  rel_time: the delay before the item is queued
    /// @return The submission result, see @ref work
    /// @remark Thread and ISR context callable
    template <class Rep, class Period>
    int reschedule(::k_work_q& queue, const std::chrono::duration<Rep, Period>& rel_time)
    {
        return ::k_work_reschedule_for_queue(&queue, this, to_timeout(rel_time));
    }

    /// @brief  Cancels the delay, and removes the item from its queue,
    ///         if it hasn't started running yet.
    /// @return 0 if the item is idle now, or the busy status bits (@c K_WORK_RUNNING etc.)
    /// @remark Thread and ISR context callable
    int cancel() { return ::k_work_cancel_delayable(this); }
};

} // namespace zephyr
