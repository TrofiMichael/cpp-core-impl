#pragma once

#include "../list_stackallocator/list.hpp"

#include <cmath>
#include <functional>
#include <utility>
#include <vector>

class AtInvalidArgument : public std::exception {
public:
    ~AtInvalidArgument() override = default;
};

namespace Detail {

template <typename T, typename Alloc>
class AllocForList : public Alloc {
public:
    using value_type = T;
    template <typename U>
    struct rebind {
        using other =
            AllocForList<U, typename std::allocator_traits<Alloc>::template rebind_alloc<U>>;
    };

    AllocForList() = default;

    AllocForList(const AllocForList&) noexcept = default;

    AllocForList(AllocForList&&) noexcept = default;

    AllocForList& operator=(const AllocForList&) noexcept = default;

    AllocForList& operator=(AllocForList&&) noexcept = default;

    template <typename AllocOther>
    AllocForList(const AllocOther& other) noexcept
        : Alloc(other) {
    }

    template <typename AllocOther>
    AllocForList(AllocOther&& other) noexcept
        : Alloc(std::move(other)) {
    }

    template <typename AllocOther>
    AllocForList& operator=(const AllocOther& other) noexcept {
        static_cast<Alloc&>(*this) = other;
        return *this;
    }

    template <typename AllocOther>
    AllocForList& operator=(AllocOther&& other) noexcept {
        static_cast<Alloc&>(*this) = std::move(other);
        return *this;
    }

    using Alloc::allocate;
    using Alloc::deallocate;

    template <typename U, typename... Args>
    void construct(U* ptr, Args&&... args) {
        std::construct_at(ptr, std::forward<Args>(args)...);
    }

    template <typename U>
    void destroy(U* ptr) noexcept {
        ptr->Destroy(*this);
    }
};

}  // namespace Detail

template <typename Key, typename Value, typename Hash = std::hash<Key>,
          typename Equal = std::equal_to<Key>,
          typename Alloc = std::allocator<std::pair<const Key, Value>>>
class UnorderedMap {
public:
    using key_type = Key;
    using mapped_type = Value;
    using value_type = std::pair<const Key, Value>;
    using size_type = std::size_t;
    using difference_type = std::ptrdiff_t;
    using hasher = Hash;
    using key_equal = Equal;
    using allocator_type = Alloc;
    using reference = Value&;
    using const_reference = const Value&;
    using pointer = Value*;
    using const_pointer = const Value*;

private:
    class ElementList;

    using AllocTraits = std::allocator_traits<Alloc>;
    using AllocElementList = AllocTraits::template rebind_alloc<ElementList>;
    using ListForMap = List<ElementList, Detail::AllocForList<ElementList, AllocElementList>>;

    class ElementList {
    public:
        template <typename... Args>
        ElementList(Hash& hasher, Alloc& alloc, Args&&... args) {
            std::allocator_traits<Alloc>::construct(alloc, &value_, std::forward<Args>(args)...);
            hash_ = hasher(value_.first);
        }

        void Destroy(AllocElementList& alloc) noexcept {
            std::allocator_traits<AllocElementList>::destroy(alloc, &value_);
            this->~ElementList();
        }

        ~ElementList() {
        }

        union {
            value_type value_;
        };
        size_type hash_;
    };

    template <bool IsConst>
    class UMapIterator {
    public:
        using difference_type = std::ptrdiff_t;
        using value_type =
            std::conditional_t<IsConst, const UnorderedMap::value_type, UnorderedMap::value_type>;
        using pointer = value_type*;
        using reference = value_type&;
        using iterator_category = std::bidirectional_iterator_tag;

        UMapIterator() noexcept = default;

        UMapIterator(const UMapIterator&) noexcept = default;

        UMapIterator& operator=(const UMapIterator&) noexcept = default;

        ~UMapIterator() noexcept = default;

        operator UMapIterator<true>() const noexcept {
            return UMapIterator<true>(iter_);
        }

        reference operator*() const noexcept {
            return iter_->value_;
        }

        pointer operator->() const noexcept {
            return &operator*();
        }

        UMapIterator& operator++() noexcept {
            ++iter_;
            return *this;
        }

        UMapIterator operator++(int) noexcept {
            UMapIterator tmp = *this;
            ++*this;
            return tmp;
        }

        UMapIterator& operator--() noexcept {
            --iter_;
            return *this;
        }

        UMapIterator operator--(int) noexcept {
            UMapIterator tmp = *this;
            --*this;
            return tmp;
        }

        friend bool operator==(const UMapIterator&, const UMapIterator&) noexcept = default;

    private:
        using ListIterator = std::conditional_t<IsConst, typename ListForMap::const_iterator,
                                                typename ListForMap::iterator>;

        UMapIterator(ListIterator iter) noexcept
            : iter_(iter) {
        }

        UMapIterator<false> ConstCast() const noexcept {
            return iter_.ConstCast();
        }

        template <bool>
        friend class UMapIterator;

        template <typename, typename, typename, typename, typename>
        friend class UnorderedMap;

        ListIterator iter_{};
    };

public:
    using iterator = UMapIterator<false>;
    using const_iterator = UMapIterator<true>;

    UnorderedMap() = default;

    explicit UnorderedMap(size_type bucket_count, const hasher& hash = hasher(),
                          const key_equal& equal = key_equal(),
                          const allocator_type& alloc = allocator_type())
        : list_(alloc),
          bucket_count_(bucket_count),
          hash_(hash),
          equal_(equal) {
    }

    UnorderedMap(size_type bucket_count, const allocator_type& alloc)
        : UnorderedMap(bucket_count, hasher(), key_equal(), alloc) {
    }

    UnorderedMap(size_type bucket_count, const hasher& hash, const allocator_type& alloc)
        : UnorderedMap(bucket_count, hash, key_equal(), alloc) {
    }

    UnorderedMap(const UnorderedMap& other)
        : UnorderedMap(other.bucket_count_, other.hash_, other.equal_,
                       AllocTraits::select_on_container_copy_construction(other.get_allocator())) {
        for (auto it = other.begin(); it != other.end(); ++it) {
            emplace(it->first, it->second);
        }
    }

    UnorderedMap(const UnorderedMap& other, const allocator_type& alloc)
        : UnorderedMap(other.bucket_count_, other.hash_, other.equal_, alloc) {
        for (auto it = other.begin(); it != other.end(); ++it) {
            emplace(it->first, it->second);
        }
    }

    UnorderedMap(UnorderedMap&& other) noexcept
        : list_(std::move(other.list_)),
          bucket_count_(std::exchange(other.bucket_count_, 0)),
          max_load_factor_(std::exchange(other.max_load_factor_, 1.0)),
          hash_(std::move(other.hash_)),
          equal_(std::move(other.equal_)),
          buckets_(std::move(other.buckets_)) {
    }

    UnorderedMap(UnorderedMap&& other, const allocator_type& alloc) noexcept(
        AllocTraits::is_always_equal::value && std::is_nothrow_move_assignable_v<value_type> &&
        std::is_nothrow_move_assignable_v<Hash> && std::is_nothrow_move_assignable_v<Equal>)
        : list_(alloc),
          bucket_count_(std::exchange(other.bucket_count_, 0)),
          max_load_factor_(std::exchange(other.max_load_factor_, 1.0)),
          hash_(std::move(other.hash_)),
          equal_(std::move(other.equal_)) {
        if (alloc == other.get_allocator()) {
            list_ = std::move(other.list_);
            buckets_ = std::move(other.buckets_);
        } else {
            for (auto it = other.begin(); it != other.end(); ++it) {
                emplace(it->first, std::move(it->second));
            }
        }
    }

    ~UnorderedMap() {
        clear();
    }

    allocator_type get_allocator() const noexcept {
        return list_.get_allocator();
    }

    void swap(UnorderedMap& other) noexcept(AllocTraits::is_always_equal::value &&
                                            std::is_nothrow_swappable_v<Hash> &&
                                            std::is_nothrow_swappable_v<key_equal>) {
        list_.swap(other.list_);
        std::swap(bucket_count_, other.bucket_count_);
        std::swap(max_load_factor_, other.max_load_factor_);
        std::swap(hash_, other.hash_);
        std::swap(equal_, other.equal_);
        buckets_.swap(other.buckets_);
    }

    void clear() noexcept {
        erase(cbegin(), cend());
    }

    UnorderedMap& operator=(const UnorderedMap& other) {
        if (this == &other) {
            return *this;
        }

        constexpr bool kPropCopyValue = AllocTraits::propagate_on_container_copy_assignment::value;
        UnorderedMap copy(other, kPropCopyValue ? other.get_allocator() : get_allocator());
        swap(copy);
        return *this;
    }

    UnorderedMap& operator=(UnorderedMap&& other) noexcept(
        AllocTraits::is_always_equal::value && std::is_nothrow_move_assignable_v<Hash> &&
        std::is_nothrow_move_assignable_v<Equal>) {
        if (this == &other) {
            return *this;
        }

        constexpr bool kPropMoveValue = AllocTraits::propagate_on_container_move_assignment::value;
        if constexpr (kPropMoveValue || AllocTraits::is_always_equal::value) {
            swap(other);
            other.clear();
        } else {
            UnorderedMap copy(std::move(other), get_allocator());
            swap(copy);
        }
        return *this;
    }

    reference operator[](const key_type& key) {
        return emplace(key, Value()).first->second;
    }

    reference operator[](key_type&& key) {
        return emplace(std::move(key), Value()).first->second;
    }

    reference at(const key_type& key) {
        auto it = find(key);
        if (it == end()) {
            throw AtInvalidArgument();
        }
        return it->second;
    }

    const_reference at(const key_type& key) const {
        auto it = find(key);
        if (it == end()) {
            throw AtInvalidArgument();
        }
        return it->second;
    }

    size_type size() const noexcept {
        return list_.size();
    }

    bool empty() const noexcept {
        return size() == 0;
    }

    iterator begin() noexcept {
        return list_.begin();
    }

    const_iterator begin() const noexcept {
        return list_.begin();
    }

    iterator end() noexcept {
        return list_.end();
    }

    const_iterator end() const noexcept {
        return list_.end();
    }

    const_iterator cbegin() const noexcept {
        return begin();
    }

    const_iterator cend() const noexcept {
        return end();
    }

    std::pair<iterator, bool> insert(const value_type& value) {
        return emplace(value);
    }

    std::pair<iterator, bool> insert(value_type&& value) {
        return emplace(value.first, std::move(value.second));
    }

    template <typename Pair>
        requires std::is_constructible_v<value_type, Pair&&>
    std::pair<iterator, bool> insert(Pair&& pair) {
        return emplace(std::forward<Pair>(pair));
    }

    template <std::input_iterator InputIt>
        requires std::is_constructible_v<value_type, decltype(*std::declval<InputIt>())>
    void insert(InputIt first, InputIt last) {
        for (; first != last; ++first) {
            emplace(*first);
        }
    }

    template <typename... Args>
    std::pair<iterator, bool> emplace(Args&&... args) {
        Alloc alloc = get_allocator();
        list_.emplace_front(hash_, alloc, std::forward<Args>(args)...);
        if (auto iter = find(begin()->first); iter != end()) {
            erase(cbegin());
            return {iter, false};
        }

        if (load_factor() > max_load_factor()) {
            auto iter = begin();
            rehash(bucket_count_ * 2 + 1);
            return {iter, true};
        }

        size_type index = GetHashModulo(cbegin());
        if (buckets_[index] == iterator()) {
            buckets_[index] = begin();
        } else {
            list_.splice(buckets_[index].iter_, list_, begin().iter_);
            --buckets_[index];
        }
        return {buckets_[index], true};
    }

    iterator erase(const_iterator pos) noexcept {
        if (pos == cend()) {
            return end();
        }

        iterator it_node = pos.ConstCast();
        iterator it_next = std::next(it_node);

        size_type index = GetHashModulo(it_node);
        if (buckets_[index] == it_node) {
            if (it_next != end() && GetHashModulo(it_next) == index) {
                buckets_[index] = it_next;
            } else {
                buckets_[index] = iterator();
            }
        }

        list_.erase(pos.iter_);
        return it_next;
    }

    iterator erase(const_iterator first, const_iterator last) noexcept {
        while (first != last) {
            auto next = std::next(first);
            erase(first);
            first = next;
        }
        return last.ConstCast();
    }

    iterator find(const key_type& key) {
        return FindNode(key);
    }

    const_iterator find(const key_type& key) const {
        return FindNode(key);
    }

    void reserve(size_type count) {
        rehash(std::ceil(count / max_load_factor()));
    }

    void rehash(size_type count) {
        count = std::max(count, MinPossibleCount());
        if (count == bucket_count_) {
            return;
        }

        buckets_.assign(count, iterator());
        bucket_count_ = count;

        iterator it_node = begin();
        while (it_node != end()) {
            iterator it_next = std::next(it_node);
            size_type index = GetHashModulo(it_node);

            if (buckets_[index] == iterator()) {
                list_.splice(begin().iter_, list_, it_node.iter_);
            } else {
                list_.splice(buckets_[index].iter_, list_, it_node.iter_);
            }

            buckets_[index] = it_node;
            it_node = it_next;
        }
    }

    float load_factor() const noexcept {
        return static_cast<float>(size()) / static_cast<float>(bucket_count_);
    }

    float max_load_factor() const noexcept {
        return max_load_factor_;
    }

    void max_load_factor(float ml) {
        max_load_factor_ = ml;
        if (load_factor() > max_load_factor()) {
            rehash(MinPossibleCount());
        }
    }

private:
    decltype(auto) FindNode(this auto&& self,
                            const key_type& key) {  // for correct return type
        if (self.bucket_count_ == 0) {
            return self.end();
        }
        using Iterator =
            std::conditional_t<std::is_const_v<std::remove_reference_t<decltype(self)>>,
                               const_iterator, iterator>;
        size_type target_index = self.hash_(key) % self.bucket_count_;
        Iterator base_node = self.buckets_[target_index];
        if (base_node == Iterator()) {
            return self.end();
        }

        for (; base_node != self.end(); ++base_node) {
            if (self.GetHashModulo(base_node) != target_index) {
                return self.end();
            }
            if (self.equal_(base_node->first, key)) {
                return base_node;
            }
        }
        return self.end();
    }

    size_type MinPossibleCount() const noexcept {
        return static_cast<size_type>(std::ceil(static_cast<float>(size()) / max_load_factor_));
    }

    size_type GetHashModulo(const_iterator iter) const noexcept {
        return iter.iter_->hash_ % bucket_count_;
    }

    ListForMap list_{};
    size_type bucket_count_ = 0;
    float max_load_factor_ = 1.0f;
    [[no_unique_address]] Hash hash_{};
    [[no_unique_address]] Equal equal_{};
    std::vector<iterator, typename std::allocator_traits<Alloc>::template rebind_alloc<iterator>>
        buckets_{bucket_count_, list_.get_allocator()};
};

namespace std {

template <typename Key, typename Value, typename Hash, typename Equal, typename Alloc>
void swap(UnorderedMap<Key, Value, Hash, Equal, Alloc>& lhs,
          UnorderedMap<Key, Value, Hash, Equal, Alloc>& rhs) noexcept {
    lhs.swap(rhs);
}

}  // namespace std
