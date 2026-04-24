#pragma once

#include <memory>
#include <type_traits>
#include <utility>

template <typename... Args>
class Tuple;

namespace Detail {

template <typename T>
concept IsImplicitDefaultConstructible = requires(void (&f)(T)) { f({}); };

template <typename>
struct IsTuple : std::false_type {};

template <typename... Args>
struct IsTuple<Tuple<Args...>> : std::true_type {};

template <size_t Index, typename Tpl>
decltype(auto) Get(Tpl&& tuple) noexcept {
    if constexpr (Index == 0) {
        return std::forward_like<Tpl>(tuple.head_);
    } else {
        return Get<Index - 1>(std::forward_like<Tpl>(tuple.tail_));
    }
}

template <typename T>
struct UnwrapRefwrapper {
    using type = T;
};

template <typename T>
struct UnwrapRefwrapper<std::reference_wrapper<T>> {
    using type = T&;
};

template <typename T>
using UnwrapDecayT = UnwrapRefwrapper<std::decay_t<T>>::type;

template <size_t, typename>
struct TupleElementImpl {};

template <typename Head, typename... Tail>
struct TupleElementImpl<0, Tuple<Head, Tail...>> {
    using type = Head;
};

template <size_t Index, typename Head, typename... Tail>
struct TupleElementImpl<Index, Tuple<Head, Tail...>> : TupleElementImpl<Index - 1, Tuple<Tail...>> {
};

template <typename, typename...>
struct CheckContains {
    static constexpr bool kValue = false;
};

template <typename T, typename Head, typename... Tail>
struct CheckContains<T, Head, Tail...> {
    static constexpr bool kValue = std::is_same_v<T, Head> || CheckContains<T, Tail...>::kValue;
};

template <typename, typename...>
struct CheckContainsOnlyOne {
    static constexpr bool kValue = false;
};

template <typename T, typename Head, typename... Tail>
    requires(std::is_same_v<T, Head>)
struct CheckContainsOnlyOne<T, Head, Tail...> {
    static constexpr bool kValue = !CheckContains<T, Tail...>::kValue;
};

template <typename T, typename Head, typename... Tail>
    requires(!std::is_same_v<T, Head>)
struct CheckContainsOnlyOne<T, Head, Tail...> {
    static constexpr bool kValue = CheckContainsOnlyOne<T, Tail...>::kValue;
};

template <typename, typename...>
struct FindIndexOfT {};

template <typename T, typename Head, typename... Tail>
    requires(std::is_same_v<T, Head>)
struct FindIndexOfT<T, Head, Tail...> : std::integral_constant<std::size_t, 0> {};

template <typename T, typename Head, typename... Tail>
    requires(!std::is_same_v<T, Head>)
struct FindIndexOfT<T, Head, Tail...>
    : std::integral_constant<std::size_t, 1 + FindIndexOfT<T, Tail...>::value> {};

template <typename... Tuples>
struct ReturnConcatType;

template <typename, typename>
struct ReturnConcatTwo;

template <typename... Args1, typename... Args2>
struct ReturnConcatTwo<Tuple<Args1...>, Tuple<Args2...>> {
    using type = Tuple<Args1..., Args2...>;
};

template <typename HeadTuple, typename... TailTuples>
struct ReturnConcatType<HeadTuple, TailTuples...> {
    using type = ReturnConcatTwo<HeadTuple, typename ReturnConcatType<TailTuples...>::type>::type;
};

template <typename Tuple1, typename Tuple2>
struct ReturnConcatType<Tuple1, Tuple2> {
    using type = ReturnConcatTwo<Tuple1, Tuple2>::type;
};

}  // namespace Detail

template <typename T>
    requires(Detail::IsTuple<T>::value)
struct TupleSize {};

template <typename... Args>
struct TupleSize<Tuple<Args...>> : std::integral_constant<std::size_t, sizeof...(Args)> {};

template <size_t Index, typename T>
    requires(Detail::IsTuple<T>::value && Index < TupleSize<T>::value)
struct TupleElement : Detail::TupleElementImpl<Index, T> {};

template <size_t Index, typename T>
    requires(Detail::IsTuple<T>::value && Index < TupleSize<T>::value)
struct TupleElement<Index, const T> {
    using type = const Detail::TupleElementImpl<Index, T>::type;
};

template <size_t Index, typename... Args>
    requires(Index < sizeof...(Args))
TupleElement<Index, Tuple<Args...>>::type& get(Tuple<Args...>& tuple) noexcept {
    return Detail::Get<Index>(tuple);
}

template <size_t Index, typename... Args>
    requires(Index < sizeof...(Args))
TupleElement<Index, Tuple<Args...>>::type&& get(Tuple<Args...>&& tuple) noexcept {
    return Detail::Get<Index>(std::move(tuple));
}

template <size_t Index, typename... Args>
    requires(Index < sizeof...(Args))
TupleElement<Index, Tuple<Args...>>::type& get(const Tuple<Args...>& tuple) noexcept {
    return Detail::Get<Index>(tuple);
}

template <size_t Index, typename... Args>
    requires(Index < sizeof...(Args))
TupleElement<Index, Tuple<Args...>>::type&& get(const Tuple<Args...>&& tuple) noexcept {
    return Detail::Get<Index>(std::move(tuple));
}

template <typename T, typename... Args>
    requires(Detail::CheckContainsOnlyOne<T, Args...>::kValue)
T& get(Tuple<Args...>& tuple) noexcept {
    return get<Detail::FindIndexOfT<T, Args...>::value>(tuple);
}

template <typename T, typename... Args>
    requires(Detail::CheckContainsOnlyOne<T, Args...>::kValue)
const T& get(const Tuple<Args...>& tuple) noexcept {
    return get<Detail::FindIndexOfT<T, Args...>::value>(tuple);
}

template <typename T, typename... Args>
    requires(Detail::CheckContainsOnlyOne<T, Args...>::kValue)
T&& get(Tuple<Args...>&& tuple) noexcept {
    return get<Detail::FindIndexOfT<T, Args...>::value>(tuple);
}

template <typename T, typename... Args>
    requires(Detail::CheckContainsOnlyOne<T, Args...>::kValue)
const T&& get(const Tuple<Args...>&& tuple) noexcept {
    return get<Detail::FindIndexOfT<T, Args...>::value>(tuple);
}

template <typename... Args>
Tuple<Detail::UnwrapDecayT<Args>...> makeTuple(Args&&... args) {
    return Tuple<Detail::UnwrapDecayT<Args>...>(std::forward<Args>(args)...);
}

template <>
class Tuple<> {};

template <typename Head, typename... Tail>
class Tuple<Head, Tail...> {
private:
    template <typename Head2, typename... Tail2>
    static consteval bool IsConvertible() noexcept {
        return std::is_convertible_v<Head2, Head> && (std::is_convertible_v<Tail2, Tail> && ...);
    }

public:
    explicit(!(Detail::IsImplicitDefaultConstructible<Head> &&
               (Detail::IsImplicitDefaultConstructible<Tail> && ...)))
        Tuple() noexcept(std::is_nothrow_default_constructible_v<Head> &&
                         (std::is_nothrow_default_constructible_v<Tail> && ...))
        requires(std::is_default_constructible_v<Head> &&
                 (std::is_default_constructible_v<Tail> && ...))
    = default;

    explicit(!IsConvertible<const Head&, const Tail&...>())
        Tuple(const Head& head,
              const Tail&... tail) noexcept(std::is_nothrow_copy_constructible_v<Head> &&
                                            (std::is_nothrow_copy_constructible_v<Tail> && ...))
        requires(std::is_copy_constructible_v<Head> && (std::is_copy_constructible_v<Tail> && ...))
        : head_(head),
          tail_(tail...) {
    }

    explicit(!IsConvertible<const Head&, const Tail&...>())
        Tuple(const Tuple&) noexcept(std::is_nothrow_copy_constructible_v<Head> &&
                                     (std::is_nothrow_copy_constructible_v<Tail> && ...))
        requires(std::is_copy_constructible_v<Head> && (std::is_copy_constructible_v<Tail> && ...))
    = default;

    explicit(!IsConvertible<Head&&, Tail&&...>())
        Tuple(Tuple&&) noexcept(std::is_nothrow_move_constructible_v<Head> &&
                                (std::is_nothrow_move_constructible_v<Tail> && ...))
        requires(std::is_move_constructible_v<Head> && (std::is_move_constructible_v<Tail> && ...))
    = default;

    template <typename Head2, typename... Tail2>
        requires(sizeof...(Tail) == sizeof...(Tail2) && std::is_constructible_v<Head, Head2 &&> &&
                 (std::is_constructible_v<Tail, Tail2 &&> && ...))
    explicit(!IsConvertible<Head2&&, Tail2&&...>())
        Tuple(Head2&& head,
              Tail2&&... tail) noexcept(std::is_nothrow_constructible_v<Head, Head2&&> &&
                                        (std::is_nothrow_constructible_v<Tail, Tail2&&> && ...))
        : head_(std::forward<Head2>(head)),
          tail_(std::forward<Tail2>(tail)...) {
    }

    template <typename Head2, typename... Tail2>
        requires(sizeof...(Tail) == sizeof...(Tail2) &&
                 std::is_constructible_v<Head, const Head2&> &&
                 (std::is_constructible_v<Tail, const Tail2&> && ...))
    explicit(!IsConvertible<const Head2&, const Tail2&...>())
        Tuple(const Tuple<Head2, Tail2...>& other) noexcept(
            std::is_nothrow_constructible_v<Head, Head2> &&
            (std::is_nothrow_constructible_v<Tail, Tail2> && ...))
        : head_(other.head_),
          tail_(other.tail_) {
    }

    template <typename Head2, typename... Tail2>
        requires(sizeof...(Tail) == sizeof...(Tail2) && std::is_constructible_v<Head, Head2 &&> &&
                 (std::is_constructible_v<Tail, Tail2 &&> && ...))
    explicit(!IsConvertible<Head2&&, Tail2&&...>()) Tuple(Tuple<Head2, Tail2...>&& other) noexcept(
        std::is_nothrow_constructible_v<Head, Head2&&> &&
        (std::is_nothrow_constructible_v<Tail, Tail2&&> && ...))
        : head_(std::forward<Head2>(other.head_)),
          tail_(std::move(other.tail_)) {
    }

    template <typename T1, typename T2>
        requires(sizeof...(Tail) == 1 && std::is_constructible_v<Head, const T1&> &&
                 std::is_constructible_v<Tail..., const T2&>)
    explicit(!IsConvertible<const T1&, const T2&>()) Tuple(const std::pair<T1, T2>& pair) noexcept(
        std::is_nothrow_constructible_v<Head, const T1&> &&
        std::is_nothrow_constructible_v<Tail..., const T2&>)
        : head_(pair.first),
          tail_(pair.second) {
    }

    template <typename T1, typename T2>
        requires(sizeof...(Tail) == 1 && std::is_constructible_v<Head, T1&> &&
                 std::is_constructible_v<Tail..., T2&>)
    explicit(!IsConvertible<T1&, T2&>())
        Tuple(std::pair<T1, T2>& pair) noexcept(std::is_nothrow_constructible_v<Head, T1&> &&
                                                std::is_nothrow_constructible_v<Tail..., T2&>)
        : head_(pair.first),
          tail_(pair.second) {
    }

    template <typename T1, typename T2>
        requires(sizeof...(Tail) == 1 && std::is_constructible_v<Head, T1 &&> &&
                 std::is_constructible_v<Tail..., T2 &&>)
    explicit(!IsConvertible<T1&&, T2&&>())
        Tuple(std::pair<T1, T2>&& pair) noexcept(std::is_nothrow_constructible_v<Head, T1&&> &&
                                                 std::is_nothrow_constructible_v<Tail..., T2&&>)
        : head_(std::move(pair.first)),
          tail_(std::move(pair.second)) {
    }

    Tuple& operator=(const Tuple& other) noexcept(std::is_nothrow_copy_assignable_v<Head> &&
                                                  (std::is_nothrow_copy_assignable_v<Tail> && ...))
        requires(std::is_copy_assignable_v<Head> && (std::is_copy_assignable_v<Tail> && ...))
    {
        head_ = other.head_;
        tail_ = other.tail_;
        return *this;
    }

    Tuple& operator=(Tuple&& other) noexcept(std::is_nothrow_move_assignable_v<Head> &&
                                             (std::is_nothrow_move_assignable_v<Tail> && ...))
        requires(std::is_move_assignable_v<Head> && (std::is_move_assignable_v<Tail> && ...))
    {
        head_ = std::move(other.head_);
        tail_ = std::move(other.tail_);
        return *this;
    }

    template <typename Head2, typename... Tail2>
        requires(sizeof...(Tail) == sizeof...(Tail2) && std::is_assignable_v<Head&, const Head2&> &&
                 (std::is_assignable_v<Tail&, const Tail2&> && ...))
    Tuple& operator=(const Tuple<Head2, Tail2...>& other) noexcept(
        std::is_nothrow_constructible_v<Head, Head2> &&
        (std::is_nothrow_constructible_v<Tail, Tail2> && ...)) {
        head_ = other.head_;
        tail_ = other.tail_;
        return *this;
    }

    template <typename Head2, typename... Tail2>
        requires(sizeof...(Tail) == sizeof...(Tail2) && std::is_assignable_v<Head&, Head2> &&
                 (std::is_assignable_v<Tail&, Tail2> && ...))
    Tuple& operator=(Tuple<Head2, Tail2...>&& other) noexcept(
        std::is_nothrow_assignable_v<Head&, Head2> &&
        (std::is_nothrow_assignable_v<Tail&, Tail2> && ...)) {
        head_ = std::forward<Head2>(other.head_);
        tail_ = std::move(other.tail_);
        return *this;
    }

    void swap(Tuple& other) noexcept(std::is_nothrow_swappable_v<Head> &&
                                     (std::is_nothrow_swappable_v<Tail> && ...))
        requires(std::is_swappable_v<Head> && (std::is_swappable_v<Tail> && ...))
    {
        std::swap(head_, other.head_);
        if constexpr (sizeof...(Tail) != 0) {
            tail_.swap(other.tail_);
        }
    }

private:
    template <size_t, typename Tpl>
    friend decltype(auto) Detail::Get(Tpl&&) noexcept;

    template <typename... Args>
    friend class Tuple;

    template <typename... Tuples>
    friend auto tupleCat(Tuples&&...);

    template <typename HeadTuple, typename... TailTuple>
        requires(TupleSize<std::remove_cvref_t<HeadTuple>>::value == 1 && sizeof...(TailTuple) != 0)
    Tuple(HeadTuple&& head_tuple, TailTuple&&... tail_tuple)
        : head_(get<0>(std::forward<HeadTuple>(head_tuple))),
          tail_(std::forward<TailTuple>(tail_tuple)...) {
    }

    template <typename HeadTuple, typename... TailTuple>
        requires(TupleSize<std::remove_cvref_t<HeadTuple>>::value != 1 && sizeof...(TailTuple) != 0)
    Tuple(HeadTuple&& head_tuple, TailTuple&&... tail_tuple)
        : head_(get<0>(std::forward<HeadTuple>(head_tuple))),
          tail_(std::forward_like<HeadTuple>(head_tuple.tail_),
                std::forward<TailTuple>(tail_tuple)...) {
    }

    Head head_{};
    [[no_unique_address]] Tuple<Tail...> tail_{};
};

template <typename... Tuples>
auto tupleCat(Tuples&&... tuples) {
    using ReturnType = Detail::ReturnConcatType<std::remove_cvref_t<Tuples>...>::type;
    return ReturnType(std::forward<Tuples>(tuples)...);
}

template <typename... Args>
Tuple<Args&&...> forwardAsTuple(Args&&... args) noexcept {
    return Tuple<Args&&...>(std::forward<Args>(args)...);
}

template <typename T1, typename T2>
Tuple(const std::pair<T1, T2>&) -> Tuple<T1, T2>;

template <typename T1, typename T2>
Tuple(std::pair<T1, T2>&) -> Tuple<T1, T2>;

template <typename T1, typename T2>
Tuple(std::pair<T1, T2>&&) -> Tuple<T1, T2>;

template <typename Head2, typename... Tail2>
Tuple(const Tuple<Head2, Tail2...>&) -> Tuple<Head2, Tail2...>;

template <typename Head2, typename... Tail2>
Tuple(Tuple<Head2, Tail2...>&&) -> Tuple<Head2, Tail2...>;
