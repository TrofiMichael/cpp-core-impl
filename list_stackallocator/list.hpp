#pragma once

#include <algorithm>
#include <cstddef>
#include <iterator>
#include <memory>
#include <type_traits>

template <typename Tp, typename Alloc = std::allocator<Tp>>
class List {
private:
    struct BaseNode {
        BaseNode* next = this;
        BaseNode* prev = this;
    };

    struct Node final : BaseNode {
        Tp data_;

        template <typename... Args>
        Node(Args&&... args)
            : data_(std::forward<Args>(args)...) {
        }
    };

    template <bool IsConst>
    class ListIterator final {
    private:
        using BaseNodePointer = std::conditional_t<IsConst, const BaseNode, BaseNode>*;
        using NodePointer = std::conditional_t<IsConst, const Node, Node>*;

    public:
        using value_type = std::conditional_t<IsConst, const Tp, Tp>;
        using pointer = value_type*;
        using reference = value_type&;
        using difference_type = std::ptrdiff_t;
        using iterator_category = std::bidirectional_iterator_tag;

        ListIterator() noexcept = default;

        ListIterator(const ListIterator&) noexcept = default;

        ListIterator& operator=(const ListIterator&) noexcept = default;

        operator ListIterator<true>() const noexcept {
            return ListIterator<true>(node_);
        }

        ListIterator& operator++() noexcept {
            node_ = node_->next;
            return *this;
        }

        ListIterator operator++(int) noexcept {
            ListIterator result = *this;
            node_ = node_->next;
            return result;
        }

        ListIterator& operator--() noexcept {
            node_ = node_->prev;
            return *this;
        }

        ListIterator operator--(int) noexcept {
            ListIterator result = *this;
            node_ = node_->prev;
            return result;
        }

        reference operator*() const noexcept {
            return static_cast<NodePointer>(node_)->data_;
        }

        pointer operator->() const noexcept {
            return &operator*();
        }

        friend bool operator==(const ListIterator& lhs, const ListIterator& rhs) noexcept = default;

    private:
        ListIterator(BaseNodePointer node) noexcept
            : node_(node) {
        }

        ListIterator<false> ConstCast() const noexcept {
            return ListIterator<false>(const_cast<BaseNode*>(node_));
        }

        BaseNodePointer node_ = nullptr;

        friend class List;
    };

    using AllocNode = std::allocator_traits<Alloc>::template rebind_alloc<Node>;
    using AllocTraits = std::allocator_traits<AllocNode>;

public:
    using value_type = Tp;
    using reference = value_type&;
    using const_reference = const value_type&;
    using iterator = ListIterator<false>;
    using const_iterator = ListIterator<true>;
    using reverse_iterator = std::reverse_iterator<iterator>;
    using const_reverse_iterator = std::reverse_iterator<const_iterator>;
    using allocator_type = Alloc;
    using difference_type = ptrdiff_t;
    using size_type = size_t;

    allocator_type get_allocator() const noexcept {
        return allocator_type(alloc_);
    }

    List() noexcept = default;

    explicit List(const allocator_type& alloc) noexcept
        : alloc_(alloc) {
    }

    explicit List(size_type n, const allocator_type& alloc = allocator_type())
        requires std::is_default_constructible_v<Tp>
        : List(alloc) {
        while (size_ != n) {
            emplace_back();
        }
    }

    List(size_type n, const Tp& value, const allocator_type& alloc = allocator_type())
        requires std::is_copy_constructible_v<Tp>
        : List(alloc) {
        while (size_ != n) {
            emplace_back(value);
        }
    }

    List(const List& other)
        requires std::is_copy_constructible_v<Tp>
        : List(AllocTraits::select_on_container_copy_construction(other.alloc_)) {
        for (auto it = other.begin(); it != other.end(); ++it) {
            emplace_back(*it);
        }
    }

    List(const List& other, const allocator_type& alloc)
        requires std::is_copy_constructible_v<Tp>
        : List(alloc) {
        for (auto it = other.begin(); it != other.end(); ++it) {
            emplace_back(*it);
        }
    }

    List& operator=(const List& other)
        requires std::is_copy_constructible_v<Tp>
    {
        if (this == &other) {
            return *this;
        }

        auto prop_copy_value = AllocTraits::propagate_on_container_copy_assignment::value;
        List copy(other, prop_copy_value ? other.alloc_ : alloc_);
        SwapWithoutAlloc(copy);
        if (prop_copy_value) {
            std::swap(alloc_, copy.alloc_);
        }
        return *this;
    }

    void swap(List& other) noexcept {
        SwapWithoutAlloc(other);
        if (AllocTraits::propagate_on_container_swap::value) {
            std::swap(alloc_, other.alloc_);
        }
    }

    ~List() {
        clear();
    }

    size_type size() const noexcept {
        return size_;
    }

    bool empty() const noexcept {
        return size_ == 0;
    }

    void clear() noexcept {
        while (size_ != 0) {
            pop_back();
        }
    }

    void push_back(const Tp& value)
        requires std::is_copy_constructible_v<Tp>
    {
        emplace_back(value);
    }

    void push_front(const Tp& value)
        requires std::is_copy_constructible_v<Tp>
    {
        emplace_front(value);
    }

    void pop_back() noexcept {
        erase(std::prev(cend()));
    }

    void pop_front() noexcept {
        erase(cbegin());
    }

    template <typename... Args>
    void emplace_back(Args&&... args)
        requires std::is_constructible_v<Tp, Args&&...>
    {
        emplace(cend(), std::forward<Args>(args)...);
    }

    template <typename... Args>
    void emplace_front(Args&&... args)
        requires std::is_constructible_v<Tp, Args&&...>
    {
        emplace(cbegin(), std::forward<Args>(args)...);
    }

    reference front() noexcept {
        return *begin();
    }

    const_reference front() const noexcept {
        return *begin();
    }

    reference back() noexcept {
        return *(--end());
    }

    const_reference back() const noexcept {
        return *(--end());
    }

    iterator begin() noexcept {
        return iterator(fake_.next);
    }

    const_iterator begin() const noexcept {
        return const_iterator(fake_.next);
    }

    iterator end() noexcept {
        return iterator(&fake_);
    }

    const_iterator end() const noexcept {
        return const_iterator(&fake_);
    }

    const_iterator cbegin() const noexcept {
        return begin();
    }

    const_iterator cend() const noexcept {
        return end();
    }

    reverse_iterator rbegin() noexcept {
        return reverse_iterator(end());
    }

    const_reverse_iterator rbegin() const noexcept {
        return const_reverse_iterator(end());
    }

    reverse_iterator rend() noexcept {
        return reverse_iterator(begin());
    }

    const_reverse_iterator rend() const noexcept {
        return const_reverse_iterator(begin());
    }

    const_reverse_iterator crbegin() const noexcept {
        return rbegin();
    }

    const_reverse_iterator crend() const noexcept {
        return rend();
    }

    template <typename... Args>
    iterator emplace(const_iterator iter, Args&&... args)
        requires std::is_constructible_v<Tp, Args&&...>
    {
        BaseNode* new_node = BuildNode(std::forward<Args>(args)...);
        BaseNode* node = iter.ConstCast().node_;

        new_node->next = node;
        new_node->prev = node->prev;
        node->prev->next = new_node;
        node->prev = new_node;
        ++size_;
        return iterator(new_node);
    }

    iterator insert(const_iterator iter, const Tp& value)
        requires std::is_copy_constructible_v<Tp>
    {
        return emplace(iter, value);
    }

    iterator erase(const_iterator iter) noexcept {
        BaseNode* node = iter.ConstCast().node_;
        node->prev->next = node->next;
        node->next->prev = node->prev;

        iterator result = node->next;
        DestroyNode(static_cast<Node*>(node));
        --size_;
        return result;
    }

    template <typename Alloc2>
    bool operator==(const List<Tp, Alloc2>& other) const noexcept {
        return size() == other.size() && std::equal(begin(), end(), other.begin());
    }

private:
    template <typename... Args>
    Node* BuildNode(Args&&... args) {
        Node* node = AllocTraits::allocate(alloc_, 1);
        try {
            AllocTraits::construct(alloc_, node, std::forward<Args>(args)...);
        } catch (...) {
            AllocTraits::deallocate(alloc_, node, 1);
            throw;
        }
        return node;
    }

    void DestroyNode(Node* node) noexcept {
        AllocTraits::destroy(alloc_, node);
        AllocTraits::deallocate(alloc_, node, 1);
    }

    void SwapWithoutAlloc(List& other) noexcept {
        std::swap(fake_.prev, other.fake_.prev);
        std::swap(fake_.next, other.fake_.next);
        if (fake_.next == &other.fake_) {
            fake_.prev = fake_.next = &fake_;
        }
        if (other.fake_.next == &fake_) {
            other.fake_.prev = other.fake_.next = &other.fake_;
        }

        fake_.next->prev = &fake_;
        fake_.prev->next = &fake_;
        other.fake_.next->prev = &other.fake_;
        other.fake_.prev->next = &other.fake_;

        std::swap(size_, other.size_);
    }

    BaseNode fake_{};
    size_type size_ = 0;
    [[no_unique_address]] AllocNode alloc_{};
};

namespace std {

template <typename Tp, typename Alloc>
void swap(List<Tp, Alloc>& lhs, List<Tp, Alloc>& rhs) noexcept {
    lhs.swap(rhs);
}

}  // namespace std
