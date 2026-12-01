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

    namespace recursive_peel
    {
        template<size_t K, typename First, typename... Rest>
        struct args_type_container;

        template<typename First, typename... Rest>
        struct args_type_container<0, First, Rest...>
        {
            using type = First;

            [[gnu::always_inline]] [[nodiscard]]
            static constexpr type get_value(type v, Rest...) noexcept { return v; }
        };

        template<size_t K, typename First, typename... Rest>
        struct args_type_container
        {
            private:
            static constexpr size_t first_arg{1};
            static_assert(first_arg + sizeof...(Rest) > K, "argument out of bounds (works like an array index i.e. biggest_index = size - 1)");

            public:
            using type = typename args_type_container<K - 1, Rest...>::type;

            [[gnu::always_inline]] [[nodiscard]]
            static constexpr type get_value(First, Rest... v) noexcept { return args_type_container<K - 1, Rest...>::get(v...); }
        };

        using container = args_type_container<0, int, char, bool>;
        static_assert(container::get_value(10, 'a', true) == 10);
        static_assert(cmp::equal<container::type, int>::value);
    }
}
