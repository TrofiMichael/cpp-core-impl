#pragma once

#include <functional>
#include <type_traits>
#include <utility>

namespace Detail {

template <typename Func, typename ReturnType, typename... Args>
concept Callable = requires(Func func, Args... args) {
    { std::invoke(func, std::forward<Args>(args)...) } -> std::convertible_to<ReturnType>;
};

template <typename, typename>
struct Signature;

template <typename Func, typename ReturnType, typename... Args>
struct Signature<Func, ReturnType (Func::*)(Args...)> {
    using Type = ReturnType(Args...);
};

template <typename Func, typename ReturnType, typename... Args>
struct Signature<Func, ReturnType (Func::*)(Args...) const> {
    using Type = ReturnType(Args...);
};

template <typename Func, typename ReturnType, typename... Args>
struct Signature<Func, ReturnType (Func::*)(Args...) noexcept> {
    using Type = ReturnType(Args...);
};

template <typename Func, typename ReturnType, typename... Args>
struct Signature<Func, ReturnType (Func::*)(Args...) const noexcept> {
    using Type = ReturnType(Args...);
};

static constexpr size_t kSmallSize = 16;
enum class MethodForFunction { Destroy, Copy, TypeInfo };

template <typename Func>
static constexpr bool kIsSmallFunc =
    (sizeof(Func) <= kSmallSize) && std::is_trivially_copyable_v<Func>;

template <typename ReturnType, typename Func, typename... Args>
class FuncMethods {
public:
    static ReturnType Invoke(void* data, Args... args) {
        return std::invoke(*static_cast<Func*>(data), std::forward<Args>(args)...);
    }

    template <typename F>
    static void CreateFunc(void* data, F&& func) {
        std::construct_at(static_cast<Func*>(data), std::forward<F>(func));
    }

    static const std::type_info& DoSomeMethod(void* data, void* other_data,
                                              MethodForFunction method) {
        if (method == MethodForFunction::Destroy) {
            DestroyFunc(static_cast<Func*>(data));
        } else if (method == MethodForFunction::Copy) {
            if constexpr (std::is_copy_constructible_v<Func>) {
                data = operator new(sizeof(Func));
                CreateFunc(data, *static_cast<const Func*>(other_data));
            }
        }
        return typeid(Func);
    }

private:
    static void DestroyFunc(Func* data) {
        if constexpr (kIsSmallFunc<Func>) {
            std::destroy_at(data);
        } else {
            delete data;
        }
    }
};

template <typename ReturnType, typename... Args>
class Invoker {
private:
    using InvokePtrT = ReturnType (*)(void*, Args...);
    using MethodPtrT = const std::type_info& (*)(void*, void*, MethodForFunction);

public:
    Invoker() noexcept = default;

    Invoker(const Invoker& other)
        : invoke_ptr_(other.invoke_ptr_),
          method_ptr_(other.method_ptr_),
          func_data_(other.func_data_),
          is_small_object_(other.is_small_object_) {
        if (!is_small_object_) {
            method_ptr_(GetData(), other.GetData(), MethodForFunction::Copy);
        }
    }

    Invoker(Invoker&& other) noexcept
        : invoke_ptr_(std::exchange(other.invoke_ptr_, nullptr)),
          method_ptr_(std::exchange(other.method_ptr_, nullptr)),
          func_data_(other.func_data_),
          is_small_object_(other.is_small_object_) {
    }

    template <typename Func, typename FuncType = std::decay_t<Func>,
              typename Methods = FuncMethods<ReturnType, FuncType, Args...>>
    Invoker(Func&& func)
        : invoke_ptr_(&Methods::Invoke),
          method_ptr_(&Methods::DoSomeMethod),
          is_small_object_(kIsSmallFunc<FuncType>) {
        if (!is_small_object_) {
            func_data_.func_ = operator new(sizeof(FuncType));
        }
        Methods::CreateFunc(GetData(), std::forward<Func>(func));
    }

    ~Invoker() noexcept {
        if (!IsEmpty()) {
            method_ptr_(GetData(), nullptr, MethodForFunction::Destroy);
        }
    }

    void swap(Invoker& other) noexcept {
        std::swap(invoke_ptr_, other.invoke_ptr_);
        std::swap(method_ptr_, other.method_ptr_);
        std::swap(func_data_, other.func_data_);
    }

    Invoker& operator=(const Invoker& other) noexcept {
        if (this != &other) {
            Invoker copy(other);
            swap(copy);
        }
        return *this;
    }

    Invoker& operator=(Invoker&& other) noexcept {
        if (this != &other) {
            Invoker copy(std::move(other));
            swap(copy);
        }
        return *this;
    }

    ReturnType Call(Args... args) const {
        if (IsEmpty()) {
            throw std::bad_function_call();
        }
        return invoke_ptr_(GetData(), std::forward<Args>(args)...);
    }

    const std::type_info& TargetType() const noexcept {
        return method_ptr_(GetData(), nullptr, MethodForFunction::TypeInfo);
    }

    template <typename T>
    T* Target() noexcept {
        return static_cast<T*>(GetData());
    }

    template <typename T>
    const T* Target() const noexcept {
        return static_cast<const T*>(GetData());
    }

    bool IsEmpty() const noexcept {
        return invoke_ptr_ == nullptr;
    }

private:
    void* GetData() const noexcept {
        if (is_small_object_) {
            return reinterpret_cast<void*>(func_data_.bytes_);
        }
        return func_data_.func_;
    }

    InvokePtrT invoke_ptr_ = nullptr;
    MethodPtrT method_ptr_ = nullptr;
    alignas(std::max_align_t) union {
        void* func_ = nullptr;
        mutable std::byte bytes_[kSmallSize];
    } func_data_;
    bool is_small_object_ = false;
};

}  // namespace Detail

template <typename Signature>
class Function;

template <typename ReturnType, typename... Args>
class Function<ReturnType(Args...)> {
public:
    using result_type = ReturnType;

    Function() noexcept = default;

    Function(const Function& other) = default;

    Function(Function&& other) noexcept = default;

    template <Detail::Callable<ReturnType, Args...> Func>
        requires(!std::is_same_v<Function, std::remove_cvref_t<Func>>)
    Function(Func&& func)
        : invoker_(std::forward<Func>(func)) {
    }

    void swap(Function& other) noexcept {
        invoker_.swap(other.invoker_);
    }

    Function& operator=(const Function& other) = default;

    Function& operator=(Function&& other) noexcept = default;

    template <Detail::Callable<ReturnType, Args...> Func>
        requires(!std::is_same_v<Function, std::remove_cvref_t<Func>>)
    Function& operator=(Func&& func) {
        Function copy = std::forward<Func>(func);
        swap(copy);
        return *this;
    }

    operator bool() const noexcept {
        return !invoker_.IsEmpty();
    }

    result_type operator()(Args... args) const {
        return invoker_.Call(std::forward<Args>(args)...);
    }

    bool operator==(std::nullptr_t) const noexcept {
        return !operator bool();
    }

    const std::type_info& target_type() const noexcept {
        return invoker_.TargetType();
    }

    template <typename T>
    T* target() noexcept {
        return invoker_.template Target<T>();
    }

    template <typename T>
    const T* target() const noexcept {
        return invoker_.template Target<T>();
    }

private:
    Detail::Invoker<ReturnType, Args...> invoker_{};
};

template <typename Signature>
class MoveOnlyFunction;

template <typename ReturnType, typename... Args>
class MoveOnlyFunction<ReturnType(Args...)> {
public:
    using result_type = ReturnType;

    MoveOnlyFunction() noexcept = default;

    MoveOnlyFunction(const MoveOnlyFunction&) = delete;

    MoveOnlyFunction(MoveOnlyFunction&& other) noexcept = default;

    template <Detail::Callable<ReturnType, Args...> Func>
    MoveOnlyFunction(Func&& func)
        : invoker_(std::forward<Func>(func)) {
    }

    MoveOnlyFunction& operator=(const MoveOnlyFunction&) = delete;

    MoveOnlyFunction& operator=(MoveOnlyFunction&& other) noexcept = default;

    template <Detail::Callable<ReturnType, Args...> Func>
    MoveOnlyFunction& operator=(Func&& func) {
        MoveOnlyFunction copy = std::forward<Func>(func);
        swap(copy);
        return *this;
    }

    void swap(MoveOnlyFunction& other) noexcept {
        invoker_.swap(other.invoker_);
    }

    operator bool() const noexcept {
        return !invoker_.IsEmpty();
    }

    result_type operator()(Args... args) const {
        return invoker_.Call(std::forward<Args>(args)...);
    }

    bool operator==(std::nullptr_t) const noexcept {
        return invoker_.IsEmpty();
    }

    const std::type_info& target_type() const noexcept {
        return invoker_.TargetType();
    }

    template <typename T>
    T* target() noexcept {
        return invoker_.template Target<T>();
    }

    template <typename T>
    const T* target() const noexcept {
        return invoker_.template Target<T>();
    }

private:
    Detail::Invoker<ReturnType, Args...> invoker_{};
};

template <typename ReturnType, typename... Args>
Function(ReturnType (*)(Args...)) -> Function<ReturnType(Args...)>;

template <typename Func>
Function(Func&&)
    -> Function<typename Detail::Signature<std::remove_cvref_t<Func>,
                                           decltype(&std::remove_cvref_t<Func>::operator())>::Type>;

template <typename ReturnType, typename... Args>
MoveOnlyFunction(ReturnType (*)(Args...)) -> MoveOnlyFunction<ReturnType(Args...)>;

template <typename Func>
MoveOnlyFunction(Func&&) -> MoveOnlyFunction<typename Detail::Signature<
    std::remove_cvref_t<Func>, decltype(&std::remove_cvref_t<Func>::operator())>::Type>;
