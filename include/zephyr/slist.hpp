// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <cstddef>
#include <zephyr/sys/slist.h>

namespace zephyr
{
/// @brief  Intrusive singly linked list of @ref ::sys_snode_t nodes, a thin wrapper of
///         @ref ::sys_slist_t. The list doesn't own its nodes, each node may be linked into
///         one list at a time.
/// @note   The list isn't thread-safe, protect it with a @ref critical_section when it is
///         shared with ISRs or other threads.
class slist final : public ::sys_slist_t
{
  public:
    using node = ::sys_snode_t;

    /// @brief  Constructs an empty list, constant-initialized when the list is static.
    constexpr slist() : ::sys_slist_t{} {}
    // a copy would share the nodes, so the list is neither copyable nor movable
    slist(const slist&) = delete;
    slist& operator=(const slist&) = delete;
    slist(slist&&) = delete;
    slist& operator=(slist&&) = delete;
    ~slist() = default;

    /// @brief  Determines if the list is empty.
    /// @return true if the list has no nodes, false otherwise
    [[nodiscard]] bool empty() const { return ::sys_slist_is_empty(const_cast<slist*>(this)); }

    /// @brief  The first node of the list.
    /// @return the first node, or nullptr if the list is empty
    [[nodiscard]] node* front() const { return ::sys_slist_peek_head(const_cast<slist*>(this)); }

    /// @brief  The last node of the list.
    /// @return the last node, or nullptr if the list is empty
    [[nodiscard]] node* back() const { return ::sys_slist_peek_tail(const_cast<slist*>(this)); }

    /// @brief  Links the node to the end of the list.
    /// @param  n: the node to link, which isn't linked into any list
    void push_back(node& n) { ::sys_slist_append(this, &n); }

    /// @brief  Links the node to the beginning of the list.
    /// @param  n: the node to link, which isn't linked into any list
    void push_front(node& n) { ::sys_slist_prepend(this, &n); }

    /// @brief  Unlinks the first node of the list.
    /// @return the unlinked node, or nullptr if the list is empty
    node* pop_front() { return ::sys_slist_get(this); }

    /// @brief  Checks whether the node is linked into this list. Walks the list.
    /// @param  n: the node to look for
    /// @return true if the node is in this list
    [[nodiscard]] bool contains(const node& n) const { return ::sys_slist_find(this, &n, nullptr); }

    /// @brief  Unlinks the node from the list. Walks the list.
    /// @param  n: the node to unlink
    /// @return true if the node was found and unlinked
    bool remove(node& n) { return ::sys_slist_find_and_remove(this, &n); }

    /// @brief  Moves the nodes for which the predicate is true to the end of the
    ///         destination list, keeping their order. Walks the list once.
    /// @param  dest: the list to append the matching nodes to, must not be this list
    /// @param  pred: callable taking a @ref node reference, returning true to move the node
    /// @return the number of moved nodes
    template <typename Pred>
    std::size_t splice_if(slist& dest, Pred pred)
    {
        std::size_t count = 0;
        node* prev = nullptr;
        node* curr = front();
        while (curr != nullptr)
        {
            node* next = ::sys_slist_peek_next_no_check(curr);
            if (pred(*curr))
            {
                ::sys_slist_remove(this, prev, curr);
                dest.push_back(*curr);
                count++;
            }
            else
            {
                prev = curr;
            }
            curr = next;
        }
        return count;
    }

    /// @brief  Unlinks every node from the list, without modifying the nodes.
    void clear() { ::sys_slist_init(this); }
};

} // namespace zephyr
