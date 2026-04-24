#pragma once

#include <memory>
#include <type_traits>
#include <utility>

template <typename>
class SharedPtr;

template <typename>
class WeakPtr;

template <typename>
class EnableSharedFromThis;

namespace Detail {

struct BaseControlBlock {
    size_t shared_count = 1;
    size_t weak_count = 1;  // weak_count + (shared_count != 0)

    virtual void DeleteSelf() noexcept = 0;

    virtual void DestroyObject() noexcept = 0;

    virtual ~BaseControlBlock() = default;
};

template <typename Y, typename Deleter = std::default_delete<Y>, typename Alloc = std::allocator<Y>>
struct ControlBlockFull final : BaseControlBlock {
    using AllocForControlBlockFull =
        std::allocator_traits<Alloc>::template rebind_alloc<ControlBlockFull>;
    using AllocTraitsForControlBlockFull = std::allocator_traits<AllocForControlBlockFull>;

    Y* ptr;
    [[no_unique_address]] Deleter deleter;
    [[no_unique_address]] AllocForControlBlockFull alloc;

    ControlBlockFull(Y* ptr, const Deleter& deleter = Deleter(),
                     const Alloc& alloc = Alloc()) noexcept
        : ptr(ptr),
          deleter(deleter),
          alloc(alloc) {
    }

    void DeleteSelf() noexcept override {
        auto cur_alloc(alloc);
        this->~ControlBlockFull();
        std::allocator_traits<AllocForControlBlockFull>::deallocate(cur_alloc, this, 1);
    }

    void DestroyObject() noexcept override {
        deleter(ptr);
    }

    ~ControlBlockFull() override = default;
};

template <typename Y, typename Alloc>
struct ControlBlockShared final : BaseControlBlock {
    using AllocForControlBlockShared =
        std::allocator_traits<Alloc>::template rebind_alloc<ControlBlockShared>;
    using AllocTraitsForControlBlockShared = std::allocator_traits<AllocForControlBlockShared>;

    [[no_unique_address]] Alloc alloc;
    union {
        Y object;
    };

    template <typename... Args>
    ControlBlockShared(const Alloc& allocator, Args&&... args) noexcept
        : alloc(allocator) {
        try {
            std::allocator_traits<Alloc>::construct(alloc, &object, std::forward<Args>(args)...);
        } catch (...) {
            DeleteSelf();
        }
    }

    void DeleteSelf() noexcept override {
        AllocForControlBlockShared cur_alloc(alloc);
        this->~ControlBlockShared();
        AllocTraitsForControlBlockShared::deallocate(cur_alloc, this, 1);
    }

    void DestroyObject() noexcept override {
        std::allocator_traits<Alloc>::destroy(alloc, &object);
    }

    ~ControlBlockShared() override {
    }
};

struct WeakCounter;

struct SharedCounter {
    SharedCounter() noexcept = default;

    SharedCounter(BaseControlBlock* ptr) noexcept
        : block_ptr_(ptr) {
    }

    SharedCounter(const SharedCounter& other) noexcept
        : block_ptr_(other.block_ptr_) {
        TryIncrement();
    }

    void swap(SharedCounter& other) noexcept {
        std::swap(block_ptr_, other.block_ptr_);
    }

    SharedCounter(SharedCounter&& other) noexcept
        : block_ptr_(std::exchange(other.block_ptr_, nullptr)) {
    }

    ~SharedCounter() noexcept {
        if (block_ptr_ == nullptr) {
            return;
        }
        --block_ptr_->shared_count;
        if (block_ptr_->shared_count == 0) {
            block_ptr_->DestroyObject();
            --block_ptr_->weak_count;
        }
        if (block_ptr_->weak_count == 0) {
            block_ptr_->DeleteSelf();
        }
    }

    SharedCounter(const WeakCounter& other);

    void TryIncrement() const noexcept {
        if (block_ptr_) {
            ++block_ptr_->shared_count;
        }
    }

    BaseControlBlock* block_ptr_ = nullptr;
};

struct WeakCounter {
    WeakCounter() noexcept = default;

    WeakCounter(BaseControlBlock* ptr) noexcept
        : block_ptr_(ptr) {
    }

    WeakCounter(const WeakCounter& other) noexcept
        : block_ptr_(other.block_ptr_) {
        TryIncrement();
    }

    void swap(WeakCounter& other) noexcept {
        std::swap(block_ptr_, other.block_ptr_);
    }

    WeakCounter(WeakCounter&& other) noexcept
        : block_ptr_(other.block_ptr_) {
        other.block_ptr_ = nullptr;
    }

    ~WeakCounter() noexcept {
        if (block_ptr_ == nullptr) {
            return;
        }
        --block_ptr_->weak_count;
        if (block_ptr_->weak_count == 0) {
            block_ptr_->DeleteSelf();
        }
    }

    WeakCounter(const SharedCounter& other) noexcept
        : block_ptr_(other.block_ptr_) {
        TryIncrement();
    }

    void TryIncrement() const noexcept {
        if (block_ptr_) {
            ++block_ptr_->weak_count;
        }
    }

    BaseControlBlock* block_ptr_ = nullptr;
};

SharedCounter::SharedCounter(const WeakCounter& other)
    : block_ptr_(other.block_ptr_) {
    if (block_ptr_ == nullptr || block_ptr_->shared_count == 0) {
        throw std::bad_weak_ptr();
    }
    TryIncrement();
}

}  // namespace Detail

template <typename T>
class SharedPtr {
public:
    using element_type = std::remove_extent_t<T>;
    using weak_type = WeakPtr<T>;

    SharedPtr() noexcept = default;

    SharedPtr(std::nullptr_t) noexcept
        : SharedPtr() {
    }

    SharedPtr(const SharedPtr& other) noexcept = default;

    SharedPtr(SharedPtr&& other) noexcept
        : object_ptr_(other.object_ptr_),
          counter_(std::move(other.counter_)) {
        other.object_ptr_ = nullptr;
    }

    template <typename Y>
        requires(std::is_base_of_v<T, Y> || std::is_same_v<T, Y>)
    SharedPtr(const SharedPtr<Y>& other) noexcept
        : object_ptr_(other.object_ptr_),
          counter_(other.counter_) {
    }

    template <typename Y>
        requires(std::is_base_of_v<T, Y> || std::is_same_v<T, Y>)
    SharedPtr(SharedPtr<Y>&& other) noexcept
        : object_ptr_(other.object_ptr_),
          counter_(std::move(other.counter_)) {
        other.object_ptr_ = nullptr;
    }

    template <typename Y>
        requires(std::is_base_of_v<T, Y> || std::is_same_v<T, Y>)
    explicit SharedPtr(Y* ptr)
        : SharedPtr(ptr, std::default_delete<Y>(), std::allocator<Y>()) {
    }

    template <typename Y, typename Deleter>
        requires(std::is_base_of_v<T, Y> || std::is_same_v<T, Y>)
    explicit SharedPtr(Y* ptr, Deleter deleter)
        : SharedPtr(ptr, std::move(deleter), std::allocator<Y>()) {
    }

    template <typename Y, typename Deleter, typename Alloc>
        requires(std::is_base_of_v<T, Y> || std::is_same_v<T, Y>)
    explicit SharedPtr(Y* ptr, Deleter deleter, Alloc alloc)
        : object_ptr_(ptr) {
        using ControlBlockFull = Detail::ControlBlockFull<Y, Deleter, Alloc>;
        typename ControlBlockFull::AllocForControlBlockFull cur_alloc(alloc);
        auto* block_ptr = ControlBlockFull::AllocTraitsForControlBlockFull::allocate(cur_alloc, 1);
        alloc = cur_alloc;
        new (block_ptr) Detail::ControlBlockFull<Y, Deleter, Alloc>(ptr, deleter, alloc);
        counter_.block_ptr_ = block_ptr;
        CheckEnableSharedFromThis();
    }

    template <typename Y>
    SharedPtr(const SharedPtr<Y>& other, element_type* ptr) noexcept
        : object_ptr_(ptr),
          counter_(other.counter_) {
    }

    template <typename Y>
    SharedPtr(SharedPtr<Y>&& other, element_type* ptr) noexcept
        : object_ptr_(ptr),
          counter_(std::move(other.counter_)) {
    }

    template <typename Y>
        requires(std::is_base_of_v<T, Y> || std::is_same_v<T, Y>)
    explicit SharedPtr(const WeakPtr<Y>& other)
        : object_ptr_(other.object_ptr_),
          counter_(other.counter_) {
    }

    ~SharedPtr() = default;

    SharedPtr& operator=(const SharedPtr& other) noexcept {
        if (this == &other) {
            return *this;
        }
        SharedPtr copy(other);
        swap(copy);
        return *this;
    }

    SharedPtr& operator=(SharedPtr&& other) noexcept {
        if (this == &other) {
            return *this;
        }
        SharedPtr copy(std::move(other));
        swap(copy);
        return *this;
    }

    template <typename Y>
        requires(std::is_base_of_v<T, Y> || std::is_same_v<T, Y>)
    SharedPtr& operator=(const SharedPtr<Y>& other) noexcept {
        SharedPtr copy(other);
        swap(copy);
        return *this;
    }

    template <typename Y>
        requires(std::is_base_of_v<T, Y> || std::is_same_v<T, Y>)
    SharedPtr& operator=(SharedPtr<Y>&& other) noexcept {
        SharedPtr copy(std::move(other));
        swap(copy);
        return *this;
    }

    template <typename Y>
        requires(std::is_base_of_v<T, Y> || std::is_same_v<T, Y>)
    SharedPtr& operator=(const WeakPtr<Y>& other) {
        SharedPtr copy(other);
        swap(copy);
        return *this;
    }

    size_t use_count() const noexcept {
        return counter_.block_ptr_ == nullptr ? 0 : counter_.block_ptr_->shared_count;
    }

    void reset() noexcept {
        SharedPtr copy;
        swap(copy);
    }

    template <typename Y>
    void reset(Y* ptr) {
        reset(ptr, std::default_delete<Y>(), std::allocator<Y>());
    }

    template <typename Y, typename Deleter>
    void reset(Y* ptr, Deleter deleter) {
        reset(ptr, std::move(deleter), std::allocator<Y>());
    }

    template <typename Y, typename Deleter, typename Alloc>
    void reset(Y* ptr, Deleter deleter, Alloc alloc) {
        SharedPtr copy(ptr, deleter, alloc);
        swap(copy);
    }

    element_type* get() const noexcept {
        return object_ptr_;
    }

    element_type* operator->() const noexcept {
        return object_ptr_;
    }

    element_type& operator*() const noexcept {
        return *object_ptr_;
    }

    void swap(SharedPtr& other) noexcept {
        std::swap(object_ptr_, other.object_ptr_);
        counter_.swap(other.counter_);
    }

private:
    template <typename>
    friend class SharedPtr;

    template <typename>
    friend class WeakPtr;

    template <typename U, typename Alloc, typename... Args>
    friend SharedPtr<U> allocateShared(const Alloc&, Args&&...);

    SharedPtr(element_type* ptr, Detail::BaseControlBlock* block_ptr) noexcept
        : object_ptr_(ptr) {
        counter_.block_ptr_ = block_ptr;
        CheckEnableSharedFromThis();
    }

    void CheckEnableSharedFromThis() noexcept {
        if constexpr (std::is_base_of_v<EnableSharedFromThis<T>, T>) {
            object_ptr_->weak_this_ = *this;
        }
    }

    element_type* object_ptr_ = nullptr;
    Detail::SharedCounter counter_{};
};

template <typename T, typename Alloc, typename... Args>
SharedPtr<T> allocateShared(const Alloc& alloc, Args&&... args) {
    using AllocForControlBlockShared =
        std::allocator_traits<Alloc>::template rebind_alloc<Detail::ControlBlockShared<T, Alloc>>;
    AllocForControlBlockShared cur_alloc(alloc);
    auto* block_ptr = std::allocator_traits<AllocForControlBlockShared>::allocate(cur_alloc, 1);
    new (block_ptr) Detail::ControlBlockShared<T, Alloc>(alloc, std::forward<Args>(args)...);
    return SharedPtr<T>(&block_ptr->object, static_cast<Detail::BaseControlBlock*>(block_ptr));
}

template <typename T, typename... Args>
SharedPtr<T> makeShared(Args&&... args) {
    return allocateShared<T>(std::allocator<T>(), std::forward<Args>(args)...);
}

template <typename T>
class WeakPtr {
public:
    using element_type = std::remove_extent_t<T>;

    WeakPtr() noexcept = default;

    WeakPtr(const WeakPtr& other) noexcept = default;

    WeakPtr(WeakPtr&& other) noexcept
        : object_ptr_(other.object_ptr_),
          counter_(std::move(other.counter_)) {
        other.object_ptr_ = nullptr;
    }

    template <typename Y>
        requires(std::is_base_of_v<T, Y> || std::is_same_v<T, Y>)
    WeakPtr(const WeakPtr<Y>& other) noexcept
        : object_ptr_(other.object_ptr_),
          counter_(other.counter_) {
    }

    template <typename Y>
        requires(std::is_base_of_v<T, Y> || std::is_same_v<T, Y>)
    WeakPtr(WeakPtr<Y>&& other) noexcept
        : object_ptr_(other.object_ptr_),
          counter_(std::move(other.counter_)) {
        other.object_ptr_ = nullptr;
    }

    template <typename Y>
        requires(std::is_base_of_v<T, Y> || std::is_same_v<T, Y>)
    WeakPtr(const SharedPtr<Y>& other) noexcept
        : object_ptr_(other.object_ptr_),
          counter_(other.counter_) {
    }

    ~WeakPtr() = default;

    WeakPtr& operator=(const WeakPtr& other) noexcept {
        if (this == &other) {
            return *this;
        }
        WeakPtr copy(other);
        swap(copy);
        return *this;
    }

    WeakPtr& operator=(WeakPtr&& other) noexcept {
        if (this == &other) {
            return *this;
        }
        WeakPtr copy(std::move(other));
        swap(copy);
        return *this;
    }

    template <typename Y>
        requires(std::is_base_of_v<T, Y> || std::is_same_v<T, Y>)
    WeakPtr& operator=(const WeakPtr<Y>& other) noexcept {
        WeakPtr copy(other);
        swap(copy);
        return *this;
    }

    template <typename Y>
        requires(std::is_base_of_v<T, Y> || std::is_same_v<T, Y>)
    WeakPtr& operator=(WeakPtr<Y>&& other) noexcept {
        WeakPtr copy(std::move(other));
        swap(copy);
        return *this;
    }

    template <typename Y>
        requires(std::is_base_of_v<T, Y> || std::is_same_v<T, Y>)
    WeakPtr& operator=(const SharedPtr<Y>& other) noexcept {
        WeakPtr copy(other);
        swap(copy);
        return *this;
    }

    void swap(WeakPtr& other) noexcept {
        std::swap(object_ptr_, other.object_ptr_);
        counter_.swap(other.counter_);
    }

    size_t use_count() const noexcept {
        return counter_.block_ptr_ == nullptr ? 0 : counter_.block_ptr_->shared_count;
    }

    bool expired() const noexcept {
        return use_count() == 0;
    }

    SharedPtr<T> lock() const noexcept {
        return expired() ? SharedPtr<T>() : SharedPtr<T>(*this);
    }

private:
    template <typename>
    friend class SharedPtr;

    template <typename>
    friend class WeakPtr;

    element_type* object_ptr_ = nullptr;
    Detail::WeakCounter counter_{};
};

template <typename T>
class EnableSharedFromThis {
public:
    SharedPtr<T> shared_from_this() {
        return SharedPtr<T>(weak_this_);
    }

    SharedPtr<const T> shared_from_this() const {
        return SharedPtr<T>(weak_this_);
    }

    WeakPtr<T> weak_from_this() noexcept {
        return WeakPtr<T>(weak_this_);
    }

    WeakPtr<const T> weak_from_this() const noexcept {
        return WeakPtr<T>(weak_this_);
    }

private:
    template <typename>
    friend class SharedPtr;

    mutable WeakPtr<T> weak_this_{};
};
