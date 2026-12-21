// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <tuple>
#include "zephyr/tick_timer.hpp"
#include <zephyr/kernel.h>

namespace zephyr
{
/// @brief  A thread of execution (a kernel thread), running on a stack that the caller
///         provides (@c K_THREAD_STACK_DEFINE).
///
/// The object is the kernel thread: it must outlive the thread's execution.
/// Destroying the object of a running thread aborts it where it is: it doesn't
/// release the mutexes or other resources the thread holds. Prefer making the
/// thread end, and @ref join it, before destroying its object.
class thread final : public ::k_thread
{
  public:
    // kernel objects are neither copyable nor movable
    thread(const thread&) = delete;
    thread& operator=(const thread&) = delete;
    thread(thread&&) = delete;
    thread& operator=(thread&&) = delete;

    /// @brief  The thread priority: lower values are more urgent.
    ///         Negative values are cooperative (the thread isn't preempted by other threads),
    ///         the others are preemptible (see @c K_PRIO_COOP and @c K_PRIO_PREEMPT).
    using priority = int;

    /// @brief  Creates the thread, and starts it after the given delay.
    /// @param  stack: the thread's stack, defined by @c K_THREAD_STACK_DEFINE
    /// @param  entry: the thread function
    /// @param  p1: the first parameter of the thread function
    /// @param  p2: the second parameter of the thread function
    /// @param  p3: the third parameter of the thread function
    /// @param  prio: the initial priority
    /// @param  options: the thread options (@c K_ESSENTIAL, @c K_FP_REGS etc.)
    /// @param  delay: the time to wait before the thread starts, or @ref forever
    ///         to start it with @c k_thread_start()
    /// @remark Thread context callable
    template <std::size_t STACK_SIZE, class Rep = tick_timer::rep,
              class Period = tick_timer::period>
    // the stack type is dictated by zephyr's K_THREAD_STACK_DEFINE
    // NOLINTNEXTLINE(cppcoreguidelines-avoid-c-arrays,modernize-avoid-c-arrays)
    thread(k_thread_stack_t (&stack)[STACK_SIZE], k_thread_entry_t entry, void* p1, void* p2,
           void* p3, priority prio, std::uint32_t options = {},
           const std::chrono::duration<Rep, Period>& delay = tick_timer::duration::zero())
    {
        ::k_thread_create(this, stack, STACK_SIZE - K_THREAD_STACK_RESERVED, entry, p1, p2, p3,
                          prio, options, to_timeout(delay));
    }

    /// @brief  Aborts the thread, if it hasn't ended yet (see the class description).
    /// @remark Thread context callable, but not from the thread's own context
    ~thread()
    {
        __ASSERT_NO_MSG(::k_current_get() != this);
        ::k_thread_abort(this);
    }

    /// @brief  Returns the currently executing thread.
    /// @return Pointer to the currently executing thread
    /// @note   The pointer is only a @ref thread if the current thread was created
    ///         through this class.
    /// @remark Thread context callable
    [[nodiscard]] static thread* get_current()
    {
        // NOLINTNEXTLINE(cppcoreguidelines-pro-type-static-cast-downcast): see the note
        return static_cast<thread*>(::k_current_get());
    }

    /// @deprecated Renamed to @ref get_current.
    [[deprecated("renamed to get_current")]] static thread* current() { return get_current(); }

    /// @brief  Reads the thread's friendly name.
    /// @return Pointer to the thread's name, or nullptr without @c CONFIG_THREAD_NAME
    /// @remark Thread and ISR context callable
    [[nodiscard]] const char* get_name() const
    {
        return ::k_thread_name_get(const_cast<thread*>(this));
    }

    /// @brief  Sets the thread's friendly name (truncated to @c CONFIG_THREAD_MAX_NAME_LEN).
    /// @param  name: the new name
    /// @return true if successful, false without @c CONFIG_THREAD_NAME
    /// @remark Thread context callable
    bool set_name(const char* name) { return ::k_thread_name_set(this, name) == 0; }

    /// @brief  Reads the thread's current priority.
    /// @return The thread's priority
    /// @remark Thread and ISR context callable
    [[nodiscard]] priority get_priority() const
    {
        return ::k_thread_priority_get(const_cast<thread*>(this));
    }

    /// @brief  Changes the thread's priority.
    /// @param  prio: the new priority
    /// @remark Thread and ISR context callable
    void set_priority(priority prio) { ::k_thread_priority_set(this, prio); }

    /// @brief  Waits for the thread to finish execution.
    ///         Returns immediately if the thread has already finished.
    /// @note   A thread can't join itself, nor a thread that is joining it.
    /// @remark Thread context callable
    void join()
    {
        [[maybe_unused]] const int ret = ::k_thread_join(this, K_FOREVER);
        __ASSERT_NO_MSG(ret == 0);
    }

    /// @brief  Waits for the thread to finish execution, at most the given time duration.
    /// @param  rel_time: duration to wait for the thread to finish
    /// @return true if the thread has finished, false if timed out
    /// @remark Thread context callable
    template <class Rep, class Period>
    [[nodiscard]] bool try_join_for(const std::chrono::duration<Rep, Period>& rel_time)
    {
        return ::k_thread_join(this, to_timeout(rel_time)) == 0;
    }

    /// @brief  Waits for the thread to finish execution, at most until the given deadline.
    /// @param  abs_time: deadline to wait until the thread finishes
    /// @return true if the thread has finished, false if timed out
    /// @remark Thread context callable
    template <class Clock, class Duration>
    [[nodiscard]] bool try_join_until(const std::chrono::time_point<Clock, Duration>& abs_time)
    {
        return try_join_for(duration_until(abs_time));
    }

    /// @brief  Suspends the execution of the thread, until @ref resume is called.
    /// @remark Thread context callable
    void suspend() { ::k_thread_suspend(this); }

    /// @brief  Resumes the execution of the suspended thread.
    /// @remark Thread and ISR context callable
    void resume() { ::k_thread_resume(this); }

    /// @brief  Ends the thread's sleep early; no effect if the thread is not sleeping.
    /// @remark Thread and ISR context callable
    void wakeup() { ::k_wakeup(this); }

    /// @brief  Stops the thread's execution where it is, without releasing its resources.
    /// @remark Thread and ISR context callable
    void abort() { ::k_thread_abort(this); }
};

namespace this_thread
{
/// @brief  Gives up the CPU to the other ready threads of the same or a higher priority.
/// @remark Thread context callable
inline void yield()
{
    ::k_yield();
}

/// @brief  Determines if the current context may block.
/// @return true in thread context, false in ISR context or before the scheduler runs
/// @remark Thread and ISR context callable
[[nodiscard]] inline bool can_yield()
{
    return ::k_can_yield();
}

/// @brief  Determines if the current thread is preemptible.
/// @return true if the current thread has a preemptible priority, and the scheduler isn't
///         locked, false otherwise
/// @remark Thread context callable
[[nodiscard]] inline bool preemptible()
{
    return ::k_is_preempt_thread() != 0;
}

/// @brief  Blocks the current thread for at least the given time duration.
/// @param  rel_time: the duration to sleep, @ref forever sleeps until @ref thread::wakeup
/// @note   The sleep ends early when another context calls @ref thread::wakeup.
/// @remark Thread context callable
template <class Rep, class Period>
inline void sleep_for(const std::chrono::duration<Rep, Period>& rel_time)
{
    std::ignore = ::k_sleep(to_timeout(rel_time));
}

/// @brief  Blocks the current thread until the given deadline.
/// @param  abs_time: the deadline to sleep until
/// @note   The sleep ends early when another context calls @ref thread::wakeup.
/// @remark Thread context callable
template <class Clock, class Duration>
inline void sleep_until(const std::chrono::time_point<Clock, Duration>& abs_time)
{
    sleep_for(duration_until(abs_time));
}

} // namespace this_thread
} // namespace zephyr
