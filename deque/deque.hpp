#pragma once

#include <algorithm>
#include <compare>
#include <cstdint>
#include <iterator>
#include <stdexcept>
#include <type_traits>

template <typename T>
class Deque;

namespace Details {

template <typename T>
class DequeImpl {
protected:
    struct DequeBucket final {
        static constexpr std::size_t kMaxBucketSize = 16;

        T* arr;
        uint8_t start = 0;
        uint8_t end = 0;  // [start, end)

        std::size_t size() const noexcept {
            return static_cast<std::size_t>(end - start);
        }

        void swap(DequeBucket& other) noexcept {
            std::swap(arr, other.arr);
            std::swap(start, other.start);
            std::swap(end, other.end);
        }

        DequeBucket()
            : arr(static_cast<T*>(::operator new(kMaxBucketSize * sizeof(T)))) {
        }

        void defaultConstructBack() {
            new (arr + end) T();
            ++end;
        }

        void constructBack(const T& value) {
            new (arr + end) T(value);
            ++end;
        }

        void constructFront(const T& value) {
            uint8_t cur_start = (end ? start : kMaxBucketSize) - 1;
            new (arr + cur_start) T(value);

            start = cur_start;
            if (end == 0) {
                end = kMaxBucketSize;
            }
        }

        void destroyBack() noexcept {
            --end;
            (arr + end)->~T();
        }

        void destroyFront() noexcept {
            (arr + start)->~T();
            ++start;
        }

        T* getPointer(std::size_t index) const noexcept {
            return arr + start + index;
        }

        ~DequeBucket() {
            while (start != end) {
                destroyBack();
            }
            ::operator delete(arr);
        }
    };

    template <bool isConst>
    class IteratorImpl final {
    private:
        using Self = IteratorImpl<isConst>;
        using Bucket = Details::DequeImpl<T>::DequeBucket;

        friend Deque<T>;
        friend IteratorImpl<!isConst>;

        Bucket* bucket_ = nullptr;
        std::size_t index_ = 0;

        IteratorImpl<false> constCast_() const noexcept {
            IteratorImpl<false> res;
            res.bucket_ = bucket_;
            res.index_ = index_;
            return res;
        }

        IteratorImpl(Bucket* bucket, std::size_t index) noexcept
            : bucket_(bucket),
              index_(bucket_->start + index) {
        }

    public:
        using value_type = std::conditional_t<isConst, const T, T>;
        using pointer = value_type*;
        using reference = value_type&;
        using difference_type = std::ptrdiff_t;
        using iterator_category = std::random_access_iterator_tag;

        IteratorImpl() noexcept = default;

        IteratorImpl(const Self& other) = default;

        operator IteratorImpl<true>() const noexcept {
            IteratorImpl<true> res;
            res.bucket_ = bucket_;
            res.index_ = index_;
            return res;
        }

        Self& operator=(const Self& other) noexcept = default;

        reference operator*() const noexcept {
            return *operator->();
        }

        pointer operator->() const noexcept {
            return bucket_->arr + index_;
        }

        Self& operator++() noexcept {
            *this += 1;
            return *this;
        }

        Self operator++(int) noexcept {
            Self res = *this;
            ++*this;
            return res;
        }

        Self& operator--() noexcept {
            *this -= 1;
            return *this;
        }

        Self operator--(int) noexcept {
            Self res = *this;
            --*this;
            return res;
        }

        Self& operator+=(difference_type diff) noexcept {
            difference_type new_index = static_cast<difference_type>(index_) + diff;

            bucket_ += new_index / static_cast<difference_type>(kMaxBucketSize);
            new_index %= static_cast<difference_type>(kMaxBucketSize);
            if (new_index < 0) {
                --bucket_;
                new_index += static_cast<difference_type>(kMaxBucketSize);
            }
            index_ = static_cast<std::size_t>(new_index);

            return *this;
        }

        Self& operator-=(difference_type diff) noexcept {
            return *this += -diff;
        }

        reference operator[](difference_type diff) const noexcept {
            return *(*this + diff);
        }

        bool operator==(const Self&) const = default;

        std::strong_ordering operator<=>(const Self&) const = default;

        Self operator+(difference_type diff) const noexcept {
            Self result = *this;
            result += diff;
            return result;
        }

        friend Self operator+(difference_type diff, const Self& iter) noexcept {
            return iter + diff;
        }

        Self operator-(difference_type diff) const noexcept {
            Self result = *this;
            result -= diff;
            return result;
        }

        difference_type operator-(const Self& rhs) const noexcept {
            if (bucket_ == rhs.bucket_) {
                return static_cast<difference_type>(index_ - rhs.index_);
            }
            difference_type res =
                (bucket_ - rhs.bucket_ - 1) * static_cast<difference_type>(kMaxBucketSize);
            res += static_cast<difference_type>(index_);
            res += static_cast<difference_type>(kMaxBucketSize - rhs.index_);
            return res;
        }
    };

    explicit DequeImpl(std::size_t sz)
        : count_buckets_((sz + kMaxBucketSize - 1) / kMaxBucketSize),
          start_bucket_(count_buckets_ / 2),
          end_bucket_(start_bucket_),
          buckets_(new DequeBucket[count_buckets_]) {
    }

    ~DequeImpl() {
        delete[] buckets_;
    }

    void swapBase_(DequeImpl& other) noexcept {
        std::swap(count_buckets_, other.count_buckets_);
        std::swap(start_bucket_, other.start_bucket_);
        std::swap(end_bucket_, other.end_bucket_);
        std::swap(buckets_, other.buckets_);
    }

    template <bool IsPushBack>
    void reserveAndPush(std::size_t n, const T& value) {
        DequeImpl new_base(n);
        new_base.end_bucket_ = new_base.start_bucket_ + end_bucket_ - start_bucket_;

        if constexpr (IsPushBack) {
            new_base.buckets_[new_base.end_bucket_].constructBack(value);
        } else {
            new_base.buckets_[new_base.start_bucket_ - 1].constructFront(value);
        }

        for (std::size_t i = 0;
             start_bucket_ + i < count_buckets_ && buckets_[start_bucket_ + i].size() != 0; ++i) {
            new_base.buckets_[new_base.start_bucket_ + i].swap(buckets_[start_bucket_ + i]);
        }

        swapBase_(new_base);
    }

    static constexpr size_t kMaxBucketSize = DequeBucket::kMaxBucketSize;
    std::size_t count_buckets_ = 0;
    std::size_t start_bucket_ = 0;
    std::size_t end_bucket_ = 0;
    DequeBucket* buckets_ = nullptr;
};

}  // namespace Details

template <typename T>
class Deque final : private Details::DequeImpl<T> {
private:
    static_assert(std::is_same_v<std::remove_cv_t<T>, T>,
                  "Deque must have a non-const, non-volatile value_type");

    using Base = Details::DequeImpl<T>;
    using Bucket = Base::DequeBucket;

public:
    using value_type = T;
    using reference = value_type&;
    using const_reference = const value_type&;
    using iterator = Base::template IteratorImpl<false>;
    using const_iterator = Base::template IteratorImpl<true>;
    using reverse_iterator = std::reverse_iterator<iterator>;
    using const_reverse_iterator = std::reverse_iterator<const_iterator>;
    using difference_type = std::ptrdiff_t;
    using size_type = std::size_t;

    void swap(Deque<T>& other) noexcept {
        Base::swapBase_(other);
        std::swap(size_, other.size_);
    }

    Deque()
        : Base(1ul) {
    }

    Deque(const Deque<T>& other)
        requires std::is_copy_constructible_v<T>
        : Base(std::max(other.size() * 2, 1ul)) {
        while (size_ != other.size_) {
            push_back(other[size_]);
        }
    }

    Deque& operator=(const Deque<T>& other)
        requires std::is_copy_constructible_v<T>
    {
        if (this == &other) {
            return *this;
        }
        Deque copy(other);
        swap(copy);
        return *this;
    }

    explicit Deque(size_type n)
        requires std::is_default_constructible_v<T>
        : Base(std::max(n * 2, 1ul)) {
        while (size_ != n) {
            buckets_[start_bucket_ + size_ / kMaxBucketSize].defaultConstructBack();
            ++size_;
        }
        end_bucket_ = start_bucket_ + size_ / kMaxBucketSize;
    }

    Deque(size_type n, const T& value)
        requires std::is_copy_constructible_v<T>
        : Base(std::max(n * 2, 1ul)) {
        while (size_ != n) {
            push_back(value);
        }
    }

    size_type size() const noexcept {
        return size_;
    }

    T& operator[](size_type i) noexcept {
        return begin()[static_cast<difference_type>(i)];
    }

    const T& operator[](size_type i) const noexcept {
        return begin()[static_cast<difference_type>(i)];
    }

    T& at(size_type i) {
        if (i >= size_) {
            throw std::out_of_range("Deque::at");
        }
        return operator[](i);
    }

    const T& at(size_type i) const {
        if (i >= size_) {
            throw std::out_of_range("Deque::at");
        }
        return operator[](i);
    }

    T& front() noexcept {
        return operator[](0);
    }

    const T& front() const noexcept {
        return operator[](0);
    }

    T& back() noexcept {
        return operator[](size_ - 1);
    }

    const T& back() const noexcept {
        return operator[](size_ - 1);
    }

    void push_back(const T& value)
        requires std::is_copy_constructible_v<T>
    {
        if (end_bucket_ == count_buckets_) {
            Base::template reserveAndPush<true>(std::max(count_buckets_ * kMaxBucketSize * 3, 1ul),
                                                value);
        } else {
            buckets_[end_bucket_].constructBack(value);
        }

        ++size_;
        if (buckets_[end_bucket_].end == kMaxBucketSize) {
            ++end_bucket_;
        }
    }

    void pop_back() noexcept {
        if (end_bucket_ == count_buckets_ || buckets_[end_bucket_].size() == 0) {
            --end_bucket_;
        }
        buckets_[end_bucket_].destroyBack();
        --size_;
    }

    void push_front(const T& value)
        requires std::is_copy_constructible_v<T>
    {
        size_type is_need_moved = static_cast<size_type>(buckets_[start_bucket_].start == 0);
        if (start_bucket_ == 0 && buckets_[start_bucket_].start == 0) {
            Base::template reserveAndPush<false>(std::max(count_buckets_ * kMaxBucketSize * 3, 1ul),
                                                 value);
            is_need_moved = 1ul;
        } else {
            buckets_[start_bucket_ - is_need_moved].constructFront(value);
        }

        ++size_;
        start_bucket_ -= is_need_moved;
    }

    void pop_front() noexcept {
        buckets_[start_bucket_].destroyFront();
        if (buckets_[start_bucket_].size() == 0) {
            ++start_bucket_;
        }
        --size_;
    }

    iterator begin() noexcept {
        return iterator(buckets_ + start_bucket_, 0);
    }

    const_iterator begin() const noexcept {
        return const_iterator(buckets_ + start_bucket_, 0);
    }

    iterator end() noexcept {
        return begin() + static_cast<difference_type>(size());
    }

    const_iterator end() const noexcept {
        return begin() + static_cast<difference_type>(size());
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

    iterator insert(const_iterator iter, const T& value)
        requires std::is_copy_assignable_v<T>
    {
        if (iter == cend()) {
            push_back(value);
            return std::prev(end());
        }
        if (iter == cbegin()) {
            push_front(value);
            return begin();
        }

        if (end_bucket_ != count_buckets_) {  // back insert
            push_back(back());

            iterator index_iter = std::prev(end());
            while (index_iter != iter) {
                *index_iter = *std::prev(index_iter);
                --index_iter;
            }
            *index_iter = value;

            return index_iter;
        } else {  // front insert
            push_front(front());

            iterator index_iter = begin();
            while (index_iter != iter) {
                *index_iter = *std::next(index_iter);
                ++index_iter;
            }
            *index_iter = value;

            return index_iter;
        }
    }

    iterator erase(const_iterator iter)
        requires std::is_copy_assignable_v<T>
    {
        iterator index_iter = iter.constCast_();
        while (index_iter != begin()) {
            *index_iter = *std::prev(index_iter);
            --index_iter;
        }
        pop_front();
        return index_iter;
    }

private:
    using Base::buckets_;
    using Base::count_buckets_;
    using Base::end_bucket_;
    using Base::kMaxBucketSize;
    using Base::start_bucket_;
    size_type size_ = 0;
};
