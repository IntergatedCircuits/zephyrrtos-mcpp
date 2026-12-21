// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <zephyr/kernel.h>
#include <zephyr/spinlock.h>

namespace zephyr
{
/// @brief  The kernel's spinlock, a lock that @ref critical_section takes.
///         Zero-initialize it: @c zephyr::spinlock lock{};
using spinlock = ::k_spinlock;

/// @brief  A scoped lock of a @ref spinlock: it masks the interrupts of the current CPU,
///         and on SMP it also excludes the other CPUs that take the same lock.
/// @note   It is not recursive: don't take the same spinlock again while holding it.
/// @remark Thread and ISR context callable
class critical_section final
{
  public:
    critical_section(const critical_section&) = delete;
    critical_section& operator=(const critical_section&) = delete;
    critical_section(critical_section&&) = delete;
    critical_section& operator=(critical_section&&) = delete;

    /// @brief  Takes the spinlock, spinning until it is available.
    /// @param  lock: the spinlock that protects the shared data
    explicit critical_section(spinlock& lock) : lock_(&lock), key_(::k_spin_lock(lock_)) {}

    /// @brief  Releases the spinlock, restoring the interrupt state it was taken with.
    ~critical_section() { ::k_spin_unlock(lock_, key_); }

  private:
    spinlock* lock_;
    ::k_spinlock_key_t key_;
};

namespace this_cpu
{
/// @brief  Determines if the current execution context is inside
///         an interrupt service routine.
/// @return true if the current execution context is ISR, false otherwise
/// @remark Thread and ISR context callable
[[nodiscard]] inline bool is_in_isr()
{
    return ::k_is_in_isr();
}

} // namespace this_cpu
} // namespace zephyr
