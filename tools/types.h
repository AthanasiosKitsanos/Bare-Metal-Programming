#pragma once

#include <stdint.h>
#include <stddef.h>

namespace types
{
    template<size_t N>
    struct nothing{};

    template<bool B, typename T, typename U>
    struct pick_type
    {
        using type = T;
    };

    template<typename T, typename U>
    struct pick_type<false, T, U>
    {
        using type = U;
    };

    template<bool B, typename T, typename U>
    using pick = typename pick_type<B, T, U>::type;

    struct unsupported_integer_type;

    template<typename T>
    struct unsigned_conversion
    {
        static constexpr size_t T_size{sizeof(T)};
        using type = pick<T_size == sizeof(uint8_t), uint8_t, pick<T_size == sizeof(uint16_t), uint16_t, pick<T_size == sizeof(uint32_t), uint32_t, pick<T_size == sizeof(uint64_t), uint64_t, unsupported_integer_type>>>>;
    };

    template<typename T>
    using convert_to_unsigned = typename unsigned_conversion<T>::type;

    template<typename T>
    struct is_signed
    {
        static constexpr bool value{static_cast<T>(-1) < static_cast<T>(0)};
    };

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

        template<typename T, typename U>
        struct greater
        {
            static constexpr bool value{sizeof(T) > sizeof(U)};
        };

        template<typename T, typename U>
        struct less
        {
            static constexpr bool value{sizeof(T) < sizeof(U)};
        };

        template<typename T>
        struct equal<T, T>: true_type{};
    };

    template<size_t K, typename... Types>
    struct get_type;

    template<typename First, typename... Rest>
    struct get_type<0, First, Rest...>
    {
        using type = First;

        [[gnu::always_inline]] [[nodiscard]]
        static constexpr type value(type v, Rest...) noexcept { return v; }
    };

    template<size_t K, typename First, typename... Rest>
    struct get_type<K, First, Rest...>
    {
        private:
        static constexpr size_t first_arg{1};
        static_assert(first_arg + sizeof...(Rest) > K, "argument out of bounds (works like an array index i.e. biggest_index = size - 1)");

        public:
        using type = typename get_type<K - 1, Rest...>::type;

        [[gnu::always_inline]] [[nodiscard]]
        static constexpr type value(First, Rest... v) noexcept { return get_type<K - 1, Rest...>::value(v...); }
    };

    template<typename T>
    struct bit_width
    {
        static constexpr uint8_t value{sizeof(T) << 3};
    };

    template<typename T>
    struct total_nibbles
    {
        static constexpr uint8_t value{sizeof(T) << 1};
    };

    namespace testing
    {
        static_assert(get_type<0, int, char, bool>::value(10, 'a', true) == 10);
        static_assert(cmp::equal<get_type<0, int, char, bool>::type, int>::value);
        static_assert(get_type<1, int, char, bool>::value(10, 'a', true) == 'a');
        static_assert(cmp::equal<get_type<1, int, char, bool>::type, char>::value);
        static_assert(get_type<2, int, char, bool>::value(10, 'a', true) == true);
    }
}
