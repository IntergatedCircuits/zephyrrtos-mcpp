// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <chrono>
#include <cstddef>
#include "zephyr/tick_timer.hpp"

namespace zephyr
{
/// @brief  Counting semaphore class, implements the std::counting_semaphore API
///         on a kernel semaphore.
/// @tparam COUNT: the maximum value of the internal counter
template <std::ptrdiff_t COUNT>
class counting_semaphore final : public ::k_sem
{
    static_assert((COUNT > 0) and (static_cast<std::size_t>(COUNT) <= K_SEM_MAX_LIMIT),
                  "the maximum count must be in the kernel semaphore's range");

  public:
    // kernel objects are neither copyable nor movable
    counting_semaphore(const counting_semaphore&) = delete;
    counting_semaphore& operator=(const counting_semaphore&) = delete;
    counting_semaphore(counting_semaphore&&) = delete;
    counting_semaphore& operator=(counting_semaphore&&) = delete;

    /// @brief  Maximum value of the internal counter.
    [[nodiscard]] static constexpr std::ptrdiff_t max() { return COUNT; }

    /// @brief  Constructs a counting semaphore.
    /// @param  desired: the initial value of the counter, at most @ref max
    explicit counting_semaphore(std::ptrdiff_t desired)
    {
        __ASSERT_NO_MSG((desired >= 0) and (desired <= COUNT));
        ::k_sem_init(this, static_cast<unsigned int>(desired), static_cast<unsigned int>(COUNT));
    }
    ~counting_semaphore() = default;

    /// @brief  Makes the semaphore available a given number of times.
    /// @param  update: the number of available signals to send
    /// @note   The counter saturates at @ref max, the excess signals are lost.
    /// @remark Thread and ISR context callable
    void release(std::ptrdiff_t update = 1)
    {
        __ASSERT_NO_MSG(update >= 0);
        for (; update > 0; --update)
        {
            ::k_sem_give(this);
        }
    }

    /// @brief  Waits indefinitely until the semaphore is available, then takes it.
    /// @remark Thread context callable
    void acquire()
    {
        [[maybe_unused]] const int ret = ::k_sem_take(this, K_FOREVER);
        // only k_sem_reset() fails the waiting threads, which this wrapper doesn't use
        __ASSERT_NO_MSG(ret == 0);
    }

    /// @brief  Tries to take the semaphore if it is available.
    /// @return true if successful, false if the semaphore is unavailable
    /// @remark Thread and ISR context callable
    [[nodiscard]] bool try_acquire() { return ::k_sem_take(this, K_NO_WAIT) == 0; }

    /// @brief  Tries to take the semaphore within the given time duration.
    /// @param  rel_time: duration to wait for the semaphore to become available
    /// @return true if successful, false if the semaphore is unavailable
    /// @remark Thread context callable
    template <class Rep, class Period>
    [[nodiscard]] bool try_acquire_for(const std::chrono::duration<Rep, Period>& rel_time)
    {
        return ::k_sem_take(this, to_timeout(rel_time)) == 0;
    }

    /// @brief  Tries to take the semaphore until the given deadline.
    /// @param  abs_time: deadline to wait until the semaphore becomes available
    /// @return true if successful, false if the semaphore is unavailable
    /// @remark Thread context callable
    template <class Clock, class Duration>
    [[nodiscard]] bool try_acquire_until(const std::chrono::time_point<Clock, Duration>& abs_time)
    {
        return try_acquire_for(duration_until(abs_time));
    }

    /// @brief  Function to observe the semaphore's current acquirable count.
    /// @return The semaphore's acquirable count
    /// @remark Thread and ISR context callable
    [[nodiscard]] std::ptrdiff_t get_count() const
    {
        return static_cast<std::ptrdiff_t>(
            ::k_sem_count_get(const_cast<counting_semaphore*>(this)));
    }
};

/// @brief  Binary semaphore class, a counting semaphore with a maximum of 1.
using binary_semaphore = counting_semaphore<1>;

} // namespace zephyr
