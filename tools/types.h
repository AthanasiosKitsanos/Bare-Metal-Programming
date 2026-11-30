#pragma once

#include <stdint.h>
#include <stddef.h>

namespace types
{
    namespace cmp
    {
        template<typename T, T v>
        struct integral_constant { static constexpr T value = v; };

        using false_type = integral_constant<bool, false>;
        using true_type = integral_constant<bool, true>;

        template<typename T, typename U>
        struct equal: false_type{};

        template<typename T>
        struct equal<T, T>: true_type{};
    }

    namespace recursive_peel
    {
        template<size_t Count, typename First, typename... Rest>
        [[gnu::always_inline]] [[nodiscard]]
        constexpr auto pick_argument(First first, Rest... rest) noexcept
        {
            constexpr size_t first_arg{1};
            static_assert(Count < (first_arg + sizeof...(Rest)), "Template counter must be less or equal to the number of total arguments");
            if constexpr(Count == 0) return first;
            else return f<Count - 1>(rest...);
        }
    }
}
