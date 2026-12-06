#pragma once

#include <stdint.h>
#include <stddef.h>

namespace types
{
    struct cmp
    {
        private:
        template<typename T, T v>
        struct integral_constant { static constexpr T value = v; };

        using false_type = integral_constant<bool, false>;
        using true_type = integral_constant<bool, true>;

        public:
        template<typename T, typename U>
        struct equal: false_type{};

        template<typename T>
        struct equal<T, T>: true_type{};
    };

    template<size_t K, typename First, typename... Rest>
    struct get_type;

    template<typename First, typename... Rest>
    struct get_type<0, First, Rest...>
    {
        using type = First;

        [[gnu::always_inline]] [[nodiscard]]
        static constexpr type value(type v, Rest...) noexcept { return v; }
    };

    template<size_t K, typename First, typename... Rest>
    struct get_type
    {
        private:
        static constexpr size_t first_arg{1};
        static_assert(first_arg + sizeof...(Rest) > K, "argument out of bounds (works like an array index i.e. biggest_index = size - 1)");

        public:
        using type = typename get_type<K - 1, Rest...>::type;

        [[gnu::always_inline]] [[nodiscard]]
        static constexpr type value(First, Rest... v) noexcept { return get_type<K - 1, Rest...>::value(v...); }

        private:
        using arg = get_type<0, int, char, bool>;
        static_assert(arg::value(10, 'a', true) == 10);
        static_assert(cmp::equal<arg::type, int>::value);
    };

    template<typename T>
    struct bit_width
    {
        static constexpr T value{sizeof(T) << 3};
    };
}
