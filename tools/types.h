#pragma once

#include <stdint.h>
#include <stddef.h>

#define _is_signed(T) types::is_signed<T>::value
#define _nibbles(T) types::total_nibbles<T>::value
#define _bit_width(T) types::bit_width<T>::value
#define _unsigned(T) typename types::unsigned_conversion<T>::type
#define _typeof(V) decltype(V)
#define _common_type(T) typename types::common_type<T>::type
#define pick_if(B, T, Z) typename types::pick_type<B, T, Z>::type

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

    struct unsupported_integer_type;

    template<typename T>
    struct unsigned_conversion
    {
        private:
            static constexpr size_t size{sizeof(T)};
            static_assert(size <= 8 && ((size & (size - 1)) == 0), "Size of type must be 1, 2, 4 or 8");

        public:
            using type = pick_if((size == sizeof(uint8_t)), uint8_t, pick_if((size == sizeof(uint16_t)), uint16_t, pick_if((size == sizeof(uint32_t)), uint32_t, uint64_t)));
    };

    template<typename T>
    struct is_signed
    {
        static constexpr bool value{static_cast<T>(-1) < static_cast<T>(0)};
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

    template<typename T>
    struct common_type
    {
        private:
            static constexpr size_t size{sizeof(T)};
            static_assert(size <= 8 && ((size & (size - 1)) == 0), "Size of type must be 1, 2, 4 or 8");

            using signed_type = pick_if((size == sizeof(int8_t)), int8_t, pick_if((size == sizeof(int16_t)), int16_t, pick_if((size == sizeof(int32_t)), int32_t, int64_t)));
            using unsigned_type = pick_if((size == sizeof(uint8_t)), uint8_t, pick_if((size == sizeof(uint16_t)), uint16_t, pick_if((size == sizeof(uint32_t)), uint32_t, uint64_t)));

        public:
            using type = pick_if(_is_signed(T), signed_type, unsigned_type);
    };
        
    namespace testing
    {
        using t = get_type<0, int, char, bool>::type;
        static_assert(__is_same(t, int));
        static_assert(get_type<0, int, char, bool>::value(10, 'a', true) == 10);

        using t_2 = get_type<1, int, char, bool>::type;
        static_assert(get_type<1, int, char, bool>::value(10, 'a', true) == 'a');
        static_assert(__is_same(t_2, char));
        static_assert(get_type<2, int, char, bool>::value(10, 'a', true) == true);
        static_assert(__is_same(_common_type(unsigned long), _common_type(unsigned int)));

        // Combines: Same size and same sign
        static_assert(__is_same(_common_type(unsigned int), _common_type(unsigned long)), "unsigned int and unsigned long must share one type");
        static_assert(__is_same(_common_type(int), _common_type(long)), "int and long must share one type");

        // Seperates: different sign and size
        static_assert(!__is_same(_common_type(int), _common_type(unsigned int)), "Different sign must give different types");
        static_assert(!__is_same(_common_type(short), _common_type(int)), "Different size must give different types");
        static_assert(_nibbles(uint32_t) == 8);
    }
}
