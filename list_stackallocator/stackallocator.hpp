#pragma once

#include <algorithm>
#include <cstddef>
#include <memory>

template <size_t Sz>
class StackStorage {
public:
    StackStorage() = default;

    StackStorage(const StackStorage&) = delete;

    void* GetPointerBySize(size_t n, size_t align) {
        void* result = static_cast<void*>(data_ + Sz - free_);

        if (std::align(align, n, result, free_) == nullptr) {
            throw std::bad_alloc();
        }

        free_ -= n;
        return result;
    }

private:
    size_t free_ = Sz;
    alignas(std::max_align_t) std::byte data_[Sz];
};

template <typename Tp, size_t Sz>
class StackAllocator {
public:
    using value_type = Tp;
    using pointer = Tp*;
    using const_pointer = const Tp*;
    using void_pointer = void*;
    using const_void_pointer = const void*;
    using size_type = size_t;
    using difference_type = ptrdiff_t;
    template <typename Tp2>
    struct rebind {
        using other = StackAllocator<Tp2, Sz>;
    };

    StackAllocator() = delete;

    explicit StackAllocator(StackStorage<Sz>& storage) noexcept
        : storage_(&storage) {
    }

    template <typename Tp2>
    StackAllocator(const StackAllocator<Tp2, Sz>& other) noexcept
        : storage_(other.storage_) {
    }

    template <typename Tp2>
    StackAllocator& operator=(const StackAllocator<Tp2, Sz>& other) noexcept {
        storage_ = other.storage_;
        return *this;
    }

    pointer allocate(size_type n) {
        return static_cast<pointer>(storage_->GetPointerBySize(n * sizeof(Tp), alignof(Tp)));
    }

    void deallocate(void_pointer, size_type) noexcept {
    }

    template <typename Tp2, size_t Sz2>
    bool operator==(const StackAllocator<Tp2, Sz2>& other) const noexcept {
        if constexpr (Sz == Sz2) {
            return storage_ == other.storage_;
        }
        return false;
    }

private:
    StackStorage<Sz>* storage_ = nullptr;

    template <typename, size_t>
    friend class StackAllocator;
};
