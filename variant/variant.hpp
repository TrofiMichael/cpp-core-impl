#pragma once

#include <algorithm>
#include <functional>
#include <type_traits>
#include <utility>

template <typename... Types>
    requires(sizeof...(Types) > 0 && (std::is_object_v<Types> && ...))
class Variant;

namespace Detail {

template <size_t, typename...>
struct NthTypeOf {
    using Type = void;
};

template <size_t N, typename Head, typename... Tail>
struct NthTypeOf<N, Head, Tail...> {
    using Type = std::conditional_t<N == 0, Head, typename NthTypeOf<N - 1, Tail...>::Type>;
};

template <size_t N, typename... Types>
using NthTypeOfT =  NthTypeOf<N, Types...>::Type;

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

template <typename T, typename Head, typename... Tail>
constexpr size_t kFindIndexOfT = std::is_same_v<T, Head> ? 0 : kFindIndexOfT<T, Tail...> + 1;

template <typename T, typename Head>
constexpr size_t kFindIndexOfT<T, Head> = 0;

template <typename... Types>
constexpr size_t kMaxSizeof = 0;

template <typename Head, typename... Tail>
constexpr size_t kMaxSizeof<Head, Tail...> = std::max(sizeof(Head), kMaxSizeof<Tail...>);

template <typename... Types>
constexpr size_t kMaxAlignof = 0;

template <typename Head, typename... Tail>
constexpr size_t kMaxAlignof<Head, Tail...> = std::max(alignof(Head), kMaxAlignof<Tail...>);

template <size_t Index, typename Var>
decltype(auto) GetImpl(Var&& variant) {
    return std::forward<Var>(variant).template DoGet<Index>();
}

template <size_t Head, typename IndexSequence>
struct AddIndexTop;

template <size_t Head, size_t... Tail>
struct AddIndexTop<Head, std::index_sequence<Tail...>> {
    using Type = std::index_sequence<Head, Tail...>;
};

template <size_t IndexesHead, size_t... IndexesTail, size_t SizesHead, size_t... SizesTail>
constexpr auto NextSequence(std::index_sequence<IndexesHead, IndexesTail...>,
                            std::index_sequence<SizesHead, SizesTail...>) {
    if constexpr (IndexesHead + 1 != SizesHead) {
        return std::index_sequence<IndexesHead + 1, IndexesTail...>{};
    } else if constexpr (sizeof...(IndexesTail) == 0) {
        return std::index_sequence<0>{};
    } else {
        using NextSeqType = decltype(NextSequence(std::index_sequence<IndexesTail...>{},
                                                  std::index_sequence<SizesTail...>{}));
        using ResultType =  AddIndexTop<0, std::remove_cvref_t<NextSeqType>>::Type;
        return ResultType{};
    }
}

template <size_t... Indexes>
constexpr bool IsZeroSequence(std::index_sequence<Indexes...>) {
    return ((Indexes == 0) && ...);
}

template <typename ReturnType, size_t... Indexes, size_t... Sizes, typename Visitor,
          typename... Variants>
ReturnType VisitImpl(std::index_sequence<Indexes...>, std::index_sequence<Sizes...> sizes,
                     Visitor&& visitor, Variants&&... variants) {
    constexpr auto kNextSequence =
        NextSequence(std::index_sequence<Indexes...>{}, std::index_sequence<Sizes...>{});
    if constexpr (IsZeroSequence(kNextSequence)) {  // to avoid a cycle during compilation
        return std::invoke(std::forward<Visitor>(visitor),
                           GetImpl<Indexes>(std::forward<Variants>(variants))...);
    } else {
        if (((Indexes == variants.index()) && ...)) {
            return std::invoke(std::forward<Visitor>(visitor),
                               GetImpl<Indexes>(std::forward<Variants>(variants))...);
        }
        return VisitImpl<ReturnType>(kNextSequence, sizes, std::forward<Visitor>(visitor),
                                     std::forward<Variants>(variants)...);
    }
}

template <typename T, typename... Types>
class OneType {
private:
    static constexpr size_t kIndex = kFindIndexOfT<T, Types...>;

public:
    static constexpr std::integral_constant<size_t, kIndex> OverloadResolution(const T&) noexcept;

    static constexpr std::integral_constant<size_t, kIndex> OverloadResolution(T&&) noexcept;
};

}  // namespace Detail

struct BadVariantAccess : std::exception {
    const char* what() const noexcept override {
        return "bad access";
    }

    ~BadVariantAccess() override = default;
};

constexpr std::size_t kVariantNpos = -1;  // variant.index() equal to this if variant is empty

template <typename T>
constexpr size_t kVariantSize = -1;

template <typename... Types>
constexpr size_t kVariantSize<Variant<Types...>> = sizeof...(Types);

template <size_t Index, typename Var>
struct VariantAlternative;

template <size_t Index, typename... Types>
    requires(Index < sizeof...(Types))
struct VariantAlternative<Index, Variant<Types...>> {
    using Type = Detail::NthTypeOfT<Index, Types...>;
};

template <size_t Index, typename T>
struct VariantAlternative<Index, const T> {
    using Type = const VariantAlternative<Index, T>::Type;
};

template <size_t Index, typename Var>
using VariantAlternativeT = VariantAlternative<Index, Var>::Type;

template <typename Visitor, typename... Variants>
decltype(auto) visit(Visitor&&, Variants&&...);

template <typename... Types>
    requires(sizeof...(Types) > 0 && (std::is_object_v<Types> && ...))
class Variant : Detail::OneType<Types, Types...>... {
public:
    Variant() noexcept(std::is_nothrow_default_constructible_v<Detail::NthTypeOfT<0, Types...>>)
        requires(std::is_default_constructible_v<Detail::NthTypeOfT<0, Types...>>)
    {
        emplace<0>();
    }

    Variant(const Variant& other) noexcept((std::is_nothrow_copy_constructible_v<Types> && ...))
        requires(std::is_copy_constructible_v<Types> && ...)
    {
        if (other.valueless_by_exception()) {
            return;
        }
        visit(
            [this]<typename T>(T&& object) {
                this->template emplace<std::remove_cvref_t<T>>(std::forward<T>(object));
            },
            other);
    }

    Variant(Variant&& other) noexcept((std::is_nothrow_move_constructible_v<Types> && ...))
        requires(std::is_move_constructible_v<Types> && ...)
    {
        if (other.valueless_by_exception()) {
            return;
        }
        visit(
            [this]<typename T>(T&& object) {
                this->template emplace<std::remove_cvref_t<T>>(std::forward<T>(object));
            },
            std::move(other));
    }

    template <typename T>
        requires(Variant::template GetIndexByT<T &&>() != kVariantNpos)
    Variant(T&& object) {
        constexpr size_t kIndex = GetIndexByT<T&&>();
        emplace<kIndex>(std::forward<T>(object));
    }

    ~Variant() {
        DestroyCurrent();
    }

    Variant& operator=(const Variant& other) {
        if (this == &other) {
            return *this;
        }
        if (other.valueless_by_exception()) {
            DestroyCurrent();
        } else {
            visit(
                [this]<typename T>(T&& object) {
                    this->template emplace<std::remove_cvref_t<T>>(std::forward<T>(object));
                },
                other);
        }
        return *this;
    }

    Variant& operator=(Variant&& other) noexcept(((std::is_nothrow_move_constructible_v<Types> &&
                                                   std::is_nothrow_move_assignable_v<Types>) &&
                                                  ...)) {
        if (this == &other) {
            return *this;
        }
        if (other.valueless_by_exception()) {
            DestroyCurrent();
        } else {
            visit(
                [this]<typename T>(T&& object) {
                    this->template emplace<std::remove_cvref_t<T>>(std::forward<T>(object));
                },
                std::move(other));
        }
        return *this;
    }

    template <typename T>
        requires(Variant::template GetIndexByT<T &&>() != kVariantNpos)
    Variant& operator=(T&& object) {
        constexpr size_t kIndex = GetIndexByT<T&&>();
        emplace<kIndex>(std::forward<T>(object));
        return *this;
    }

    size_t index() const noexcept {
        return index_;
    }

    bool valueless_by_exception() const noexcept {
        return index() == kVariantNpos;
    }

    template <typename T, typename... Args>
        requires(std::is_constructible_v<T, Args && ...> &&
                 Detail::CheckContainsOnlyOne<T, Types...>::kValue)
    T& emplace(Args&&... args) noexcept(std::is_nothrow_constructible_v<T, Args&&...>) {
        return emplace<Detail::kFindIndexOfT<T, Types...>>(std::forward<Args>(args)...);
    }

    template <typename T, typename U, typename... Args>
        requires(std::is_constructible_v<T, std::initializer_list<U>, Args && ...> &&
                 Detail::CheckContainsOnlyOne<T, Types...>::kValue)
    T& emplace(std::initializer_list<U> init_list, Args&&... args) noexcept(
        std::is_nothrow_constructible_v<T, std::initializer_list<U>&, Args&&...>) {
        return emplace<Detail::kFindIndexOfT<T, Types...>>(init_list, std::forward<Args>(args)...);
    }

    template <size_t Index, typename... Args>
        requires(Index < sizeof...(Types) &&
                 std::is_constructible_v<Detail::NthTypeOfT<Index, Types...>, Args && ...>)
    VariantAlternativeT<Index, Variant>& emplace(Args&&... args) noexcept(
        std::is_nothrow_constructible_v<Detail::NthTypeOfT<Index, Types...>, Args&&...>) {
        return EmplaceImpl<Index>(std::forward<Args>(args)...);
    }

    template <std::size_t Index, typename U, typename... Args>
        requires(Index < sizeof...(Types) &&
                 std::is_constructible_v<Detail::NthTypeOfT<Index, Types...>,
                                         std::initializer_list<U>, Args && ...>)
    VariantAlternativeT<Index, Variant>&
    emplace(std::initializer_list<U> init_list, Args&&... args) noexcept(
        std::is_nothrow_constructible_v<Detail::NthTypeOfT<Index, Types...>,
                                        std::initializer_list<U>&, Args&&...>) {
        return EmplaceImpl<Index>(init_list, std::forward<Args>(args)...);
    }

    void swap(Variant& other) noexcept(((std::is_nothrow_move_constructible_v<Types> &&
                                         std::is_nothrow_swappable_v<Types>) &&
                                        ...)) {
        if (valueless_by_exception() && other.valueless_by_exception()) {
            return;
        }
        if (index() == other.index()) {
            visit([](auto& my_object, auto& other_object) { std::swap(my_object, other_object); },
                  *this, other);
            return;
        }
        std::swap(*this, other);
    }

private:
    void DestroyCurrent() noexcept {
        if (valueless_by_exception()) {
            return;
        }
        visit([](auto& my_object) { std::destroy_at(&my_object); }, *this);
        index_ = kVariantNpos;
    }

    template <size_t Index, typename... Args>
    VariantAlternativeT<Index, Variant>& EmplaceImpl(Args&&... args) {
        DestroyCurrent();
        using TargetType = std::remove_cvref_t<Detail::NthTypeOfT<Index, Types...>>;
        auto ptr_object = reinterpret_cast<TargetType*>(data_);
        std::construct_at(ptr_object, std::forward<Args>(args)...);
        index_ = Index;
        return *ptr_object;
    }

    template <size_t Index>
    decltype(auto) DoGet(this auto&& self) {
        if (self.index_ != Index) {
            throw BadVariantAccess();
        }
        using NthType = Detail::NthTypeOfT<Index, Types...>;
        using TargetType =
            std::conditional_t<std::is_const_v<std::remove_reference_t<decltype(self)>>,
                               const NthType, NthType>;
        return std::forward_like<decltype(self)>(*reinterpret_cast<TargetType*>(self.data_));
    }

    using Detail::OneType<Types, Types...>::OverloadResolution...;

    template <typename T>
    static constexpr size_t GetIndexByT() noexcept {
        if constexpr (requires { decltype(OverloadResolution(std::declval<T>()))::value; }) {
            return decltype(OverloadResolution(std::declval<T>()))::value;
        } else {
            return kVariantNpos;
        }
    }

    template <size_t Index, typename Var>
    friend decltype(auto) Detail::GetImpl(Var&& variant);

    alignas(Detail::kMaxAlignof<Types...>) std::byte data_[Detail::kMaxSizeof<Types...>];
    size_t index_ = kVariantNpos;
};

template <size_t Index, typename... Types>
    requires(Index < sizeof...(Types))
VariantAlternativeT<Index, Variant<Types...>>& get(Variant<Types...>& variant) {
    return Detail::GetImpl<Index>(variant);
}

template <size_t Index, typename... Types>
    requires(Index < sizeof...(Types))
const VariantAlternativeT<Index, Variant<Types...>>& get(const Variant<Types...>& variant) {
    return Detail::GetImpl<Index>(variant);
}

template <size_t Index, typename... Types>
    requires(Index < sizeof...(Types))
VariantAlternativeT<Index, Variant<Types...>>&& get(Variant<Types...>&& variant) {
    return Detail::GetImpl<Index>(std::move(variant));
}

template <size_t Index, typename... Types>
    requires(Index < sizeof...(Types))
const VariantAlternativeT<Index, Variant<Types...>>&& get(const Variant<Types...>&& variant) {
    return Detail::GetImpl<Index>(std::move(variant));
}

template <typename T, typename... Types>
    requires(Detail::CheckContainsOnlyOne<T, Types...>::kValue)
T& get(Variant<Types...>& variant) {
    return get<Detail::kFindIndexOfT<T, Types...>>(variant);
}

template <typename T, typename... Types>
    requires(Detail::CheckContainsOnlyOne<T, Types...>::kValue)
const T& get(const Variant<Types...>& variant) {
    return get<Detail::kFindIndexOfT<T, Types...>>(variant);
}

template <typename T, typename... Types>
    requires(Detail::CheckContainsOnlyOne<T, Types...>::kValue)
T&& get(Variant<Types...>&& variant) {
    return get<Detail::kFindIndexOfT<T, Types...>>(std::move(variant));
}

template <typename T, typename... Types>
    requires(Detail::CheckContainsOnlyOne<T, Types...>::kValue)
const T&& get(const Variant<Types...>&& variant) {
    return get<Detail::kFindIndexOfT<T, Types...>>(std::move(variant));
}

template <typename Visitor, typename... Variants>
decltype(auto) visit(Visitor&& visitor, Variants&&... variants) {
    if (((variants.index() == kVariantNpos) || ...)) {
        throw BadVariantAccess();
    }

    using ReturnType =
        std::invoke_result_t<Visitor&&, decltype(get<0>(std::forward<Variants>(variants)))...>;
    constexpr std::index_sequence<(kVariantSize<std::remove_cvref_t<Variants>> * 0)...> kIndexes;
    constexpr std::index_sequence<kVariantSize<std::remove_cvref_t<Variants>>...> kSizes;
    return Detail::VisitImpl<ReturnType>(kIndexes, kSizes, std::forward<Visitor>(visitor),
                                         std::forward<Variants>(variants)...);
}

template <typename ReturnType, typename Visitor, typename... Variants>
ReturnType visit(Visitor&& visitor, Variants&&... variants) {
    if (((variants.index() == kVariantNpos) || ...)) {
        throw BadVariantAccess();
    }

    constexpr std::index_sequence<(kVariantSize<std::remove_cvref_t<Variants>> * 0)...> kIndexes;
    constexpr std::index_sequence<kVariantSize<std::remove_cvref_t<Variants>>...> kSizes;
    return Detail::VisitImpl<ReturnType>(kIndexes, kSizes, std::forward<Visitor>(visitor),
                                         std::forward<Variants>(variants)...);
}

template <typename T, typename... Types>
    requires(Detail::CheckContainsOnlyOne<T, Types...>::kValue)
bool holds_alternative(const Variant<Types...>& variant) noexcept {
    return Detail::kFindIndexOfT<T, Types...> == variant.index();
}
