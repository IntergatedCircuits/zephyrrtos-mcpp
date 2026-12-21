// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <array>
#include <bit>
#include <chrono>
#include <cstddef>
#include <optional>
#include <span>
#include <tuple>
#include "zephyr/tick_timer.hpp"
#include <type_traits>

namespace zephyr
{
/// @brief  A thread/ISR-safe queue of messages: it stores bytewise copies of the pushed
///         elements, which therefore must be trivially copyable.
///         This is the interface, used for references and parameters,
///         @ref message_queue_instance provides the storage.
/// @tparam T: the type of the messages
template <typename T>
class message_queue : public ::k_msgq
{
  public:
    using value_type = T;
    using size_type = std::size_t;

    static_assert(std::is_trivially_copyable_v<value_type>,
                  "the queue copies elements bytewise, so they must be trivially copyable");

    // kernel objects are neither copyable nor movable
    message_queue(const message_queue&) = delete;
    message_queue& operator=(const message_queue&) = delete;
    message_queue(message_queue&&) = delete;
    message_queue& operator=(message_queue&&) = delete;

    /// @brief  Waits indefinitely until the queue has space, then copies the message to its back.
    /// @param  msg: the message to copy
    /// @note   The message is dropped if the queue is cleared while waiting.
    /// @remark Thread context callable
    void push(const value_type& msg)
    {
        // a wait without timeout only fails if the queue is cleared meanwhile
        [[maybe_unused]] const int ret = ::k_msgq_put(this, &msg, K_FOREVER);
        __ASSERT_NO_MSG(ret == 0);
    }

    /// @brief  Copies the message to the back of the queue, if the queue has space.
    /// @param  msg: the message to copy
    /// @return true if successful, false if the queue is full
    /// @remark Thread and ISR context callable
    [[nodiscard]] bool try_push(const value_type& msg)
    {
        return ::k_msgq_put(this, &msg, K_NO_WAIT) == 0;
    }

    /// @brief  Copies the message to the back of the queue, waiting for space at most
    ///         the given time duration.
    /// @param  msg: the message to copy
    /// @param  rel_time: duration to wait for the queue to have space
    /// @return true if successful, false if the queue is full (or it is cleared while waiting)
    /// @remark Thread context callable
    template <class Rep, class Period>
    [[nodiscard]] bool try_push_for(const value_type& msg,
                                    const std::chrono::duration<Rep, Period>& rel_time)
    {
        return ::k_msgq_put(this, &msg, to_timeout(rel_time)) == 0;
    }

    /// @brief  Copies the message to the back of the queue, waiting for space at most
    ///         until the given deadline.
    /// @param  msg: the message to copy
    /// @param  abs_time: deadline to wait until the queue has space
    /// @return true if successful, false if the queue is full (or it is cleared while waiting)
    /// @remark Thread context callable
    template <class Clock, class Duration>
    [[nodiscard]] bool try_push_until(const value_type& msg,
                                      const std::chrono::time_point<Clock, Duration>& abs_time)
    {
        return try_push_for(msg, duration_until(abs_time));
    }

    /// @brief  Waits indefinitely until the queue has a message, then removes it from the front.
    /// @return The received message
    /// @remark Thread context callable
    value_type pop()
    {
        message_storage storage{};
        [[maybe_unused]] const int ret = ::k_msgq_get(this, storage.data(), K_FOREVER);
        __ASSERT_NO_MSG(ret == 0);
        return std::bit_cast<value_type>(storage);
    }

    /// @brief  Removes the message from the front of the queue, if there is one.
    /// @param  msg: the destination of the received message, unchanged if the queue is empty
    /// @return true if a message was received, false if the queue is empty
    /// @remark Thread and ISR context callable
    [[nodiscard]] bool try_pop(value_type& msg) { return receive(msg, K_NO_WAIT); }

    /// @brief  Removes the message from the front of the queue, waiting for one at most
    ///         the given time duration.
    /// @param  msg: the destination of the received message, unchanged if none was received
    /// @param  rel_time: duration to wait for a message
    /// @return true if a message was received, false if the queue stayed empty
    /// @remark Thread context callable
    template <class Rep, class Period>
    [[nodiscard]] bool try_pop_for(value_type& msg,
                                   const std::chrono::duration<Rep, Period>& rel_time)
    {
        return receive(msg, to_timeout(rel_time));
    }

    /// @brief  Removes the message from the front of the queue, waiting for one at most
    ///         until the given deadline.
    /// @param  msg: the destination of the received message, unchanged if none was received
    /// @param  abs_time: deadline to wait until there is a message
    /// @return true if a message was received, false if the queue stayed empty
    /// @remark Thread context callable
    template <class Clock, class Duration>
    [[nodiscard]] bool try_pop_until(value_type& msg,
                                     const std::chrono::time_point<Clock, Duration>& abs_time)
    {
        return try_pop_for(msg, duration_until(abs_time));
    }

    /// @brief  Removes the message from the front of the queue, if there is one.
    /// @return The received message, or empty if the queue is empty
    /// @remark Thread and ISR context callable
    [[nodiscard]] std::optional<value_type> try_pop() { return receive(K_NO_WAIT); }

    /// @brief  Removes the message from the front of the queue, waiting for one at most
    ///         the given time duration.
    /// @param  rel_time: duration to wait for a message
    /// @return The received message, or empty if the queue stayed empty
    /// @remark Thread context callable
    template <class Rep, class Period>
    [[nodiscard]] std::optional<value_type>
    try_pop_for(const std::chrono::duration<Rep, Period>& rel_time)
    {
        return receive(to_timeout(rel_time));
    }

    /// @brief  Removes the message from the front of the queue, waiting for one at most
    ///         until the given deadline.
    /// @param  abs_time: deadline to wait until there is a message
    /// @return The received message, or empty if the queue stayed empty
    /// @remark Thread context callable
    template <class Clock, class Duration>
    [[nodiscard]] std::optional<value_type>
    try_pop_until(const std::chrono::time_point<Clock, Duration>& abs_time)
    {
        return try_pop_for(duration_until(abs_time));
    }

    /// @brief  Copies the message at the front of the queue, without removing it.
    /// @param  msg: the destination of the copied message, unchanged if the queue is empty
    /// @return true if a message was copied, false if the queue is empty
    /// @remark Thread and ISR context callable
    [[nodiscard]] bool try_peek(value_type& msg) const
    {
        message_storage storage{};
        if (::k_msgq_peek(mutable_this(), storage.data()) != 0)
        {
            return false;
        }
        msg = std::bit_cast<value_type>(storage);
        return true;
    }

    /// @brief  Copies the message at the front of the queue, without removing it.
    /// @return The message at the front, or empty if the queue is empty
    /// @remark Thread and ISR context callable
    [[nodiscard]] std::optional<value_type> try_peek() const
    {
        message_storage storage{};
        if (::k_msgq_peek(mutable_this(), storage.data()) != 0)
        {
            return std::nullopt;
        }
        return std::bit_cast<value_type>(storage);
    }

    /// @brief  Discards all messages of the queue. The threads waiting to push
    ///         are released, their messages are dropped.
    /// @remark Thread and ISR context callable
    void clear() { ::k_msgq_purge(this); }

    /// @brief  The current occupied size of the queue.
    /// @return The number of messages in the queue
    /// @remark Thread and ISR context callable
    [[nodiscard]] size_type size() const { return ::k_msgq_num_used_get(mutable_this()); }

    /// @brief  The current free size of the queue.
    /// @return The number of messages that can be pushed without waiting
    /// @remark Thread and ISR context callable
    [[nodiscard]] size_type free_space() const { return ::k_msgq_num_free_get(mutable_this()); }

    /// @brief  The capacity of the queue.
    /// @return The maximum number of messages in the queue
    /// @remark Thread and ISR context callable
    [[nodiscard]] size_type max_size() const
    {
        ::k_msgq_attrs attrs{};
        ::k_msgq_get_attrs(mutable_this(), &attrs);
        return attrs.max_msgs;
    }

    /// @brief  Determines if the queue is currently empty.
    /// @return true if the queue is empty, false otherwise
    /// @remark Thread and ISR context callable
    [[nodiscard]] bool empty() const { return size() == 0; }

    /// @brief  Determines if the queue is currently full.
    /// @return true if the queue is full, false otherwise
    /// @remark Thread and ISR context callable
    [[nodiscard]] bool full() const { return free_space() == 0; }

  protected:
    /// @brief  Initializes the queue on the derived class's storage.
    /// @param  buffer: the storage of the messages, a multiple of the message size
    explicit message_queue(std::span<char> buffer)
    {
        ::k_msgq_init(this, buffer.data(), sizeof(value_type), buffer.size() / sizeof(value_type));
    }
    ~message_queue() = default;

  private:
    // received messages are copied into raw storage, so T doesn't need to be default constructible
    using message_storage = std::array<char, sizeof(value_type)>;

    // the C API takes non-const pointers even for queries
    [[nodiscard]] message_queue* mutable_this() const { return const_cast<message_queue*>(this); }

    bool receive(value_type& msg, ::k_timeout_t timeout)
    {
        message_storage storage{};
        if (::k_msgq_get(this, storage.data(), timeout) != 0)
        {
            return false;
        }
        msg = std::bit_cast<value_type>(storage);
        return true;
    }

    std::optional<value_type> receive(::k_timeout_t timeout)
    {
        message_storage storage{};
        if (::k_msgq_get(this, storage.data(), timeout) != 0)
        {
            return std::nullopt;
        }
        return std::bit_cast<value_type>(storage);
    }
};

/// @brief  A @ref message_queue with its storage.
/// @tparam T: the type of the messages
/// @tparam MAX_SIZE: the maximum number of messages in the queue
template <typename T, std::size_t MAX_SIZE>
class message_queue_instance final : public message_queue<T>
{
    static_assert(MAX_SIZE > 0, "the queue must be able to hold at least one message");

  public:
    /// @brief  The capacity of the queue.
    /// @return The maximum number of messages in the queue
    [[nodiscard]] static constexpr std::size_t max_size() { return MAX_SIZE; }

    /// @brief  Constructs an empty message queue.
    message_queue_instance() : message_queue<T>(msgq_buffer_) {}
    ~message_queue_instance() = default;

    // kernel objects are neither copyable nor movable
    message_queue_instance(const message_queue_instance&) = delete;
    message_queue_instance& operator=(const message_queue_instance&) = delete;
    message_queue_instance(message_queue_instance&&) = delete;
    message_queue_instance& operator=(message_queue_instance&&) = delete;

  private:
    alignas(T) std::array<char, MAX_SIZE * sizeof(T)> msgq_buffer_;
};

} // namespace zephyr
