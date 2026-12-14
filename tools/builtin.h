#pragma once

#include <stddef.h>
#include <stdint.h>
#include "arch.h"
#include "types.h"

namespace builtin
{
    namespace detail
    {
        template<typename T>
        constexpr bool is_supported_width() noexcept
        {
            constexpr uint8_t size{sizeof(T)};
            constexpr bool is_power_of_2{(size & (size - 1)) == 0};
            constexpr bool in_limit{size <= 8};
            return is_power_of_2 && in_limit;
        }
    }

    // Returns the leading zeros of a value.
    // Precondition is needed, else you you get undefined behavior
    template<typename T>
    [[gnu::always_inline]]
    inline constexpr uint8_t leading_zeros(const T value) noexcept
    {
        constexpr bool is_supported{detail::is_supported_width<T>()};
        static_assert(is_supported, "Type size must be at least 1 byte to 8 bytes and a power of 2\n");

        if constexpr(sizeof(T) == sizeof(uint64_t))
        {
            constexpr uint8_t shift{types::bit_width<uint64_t>::value - types::bit_width<T>::value};
            return static_cast<uint8_t>(__builtin_clzll(static_cast<unsigned long long>(value) << shift));
        }
        else
        {
            constexpr uint8_t shift{types::bit_width<uint32_t>::value - types::bit_width<T>::value};
            return static_cast<uint8_t>(__builtin_clz(static_cast<unsigned int>(value) << shift));
        }
    }

    // Returns the leading zeros of a value.
    template<typename T>
    [[gnu::always_inline]]
    inline constexpr uint8_t bit_guard_lz(const T value) noexcept
    {
        constexpr bool is_supported{detail::is_supported_width<T>()};
        static_assert(is_supported, "Type size must be at least 1 byte to 8 bytes and a power of 2\n");

        if constexpr(sizeof(T) == sizeof(uint64_t))
        {
            return static_cast<uint8_t>((value != 0) ? __builtin_clzll(static_cast<unsigned long long>(value)) : types::bit_width<uint64_t>::value);
        }
        else if constexpr(sizeof(T) == sizeof(uint32_t))
        {
            if constexpr(arch::is_x64)
            {
                constexpr uint8_t shift{types::bit_width<uint64_t>::value - types::bit_width<T>::value};
                constexpr unsigned long long mask{(static_cast<unsigned long long>(1) << shift) - 1};
                return static_cast<uint8_t>(__builtin_clzll((static_cast<unsigned long long>(value) << shift) | mask));
            }
            else return static_cast<uint8_t>((value != 0) ? __builtin_clz(static_cast<unsigned int>(value)) : types::bit_width<uint32_t>::value);
        }
        else
        {
            constexpr uint8_t shift{types::bit_width<uint32_t>::value - types::bit_width<T>::value};
            constexpr unsigned int mask{(1u << shift) - 1};
            return static_cast<uint8_t>(__builtin_clz((static_cast<unsigned int>(value) << shift) | mask));
        }
    }

    // Returns the trailing zeros of a value.
    // Precondition is needed, else you you get undefined behavior
    template<typename T>
    [[gnu::always_inline]]
    inline constexpr uint8_t trailing_zeros(const T value) noexcept
    {
        constexpr bool is_supported{detail::is_supported_width<T>()};
        static_assert(is_supported, "Type size must be at least 1 byte to 8 bytes and a power of 2\n");

        if constexpr(sizeof(T) == sizeof(uint64_t))
        {
            return static_cast<uint8_t>(__builtin_ctzll(static_cast<unsigned long long>(value)));
        }
        else return static_cast<uint8_t>(__builtin_ctz(static_cast<unsigned int>(value)));
    }

    // Returns the trailing zeros of a value.
    template<typename T>
    [[gnu::always_inline]]
    inline constexpr uint8_t bit_guard_tz(const T value) noexcept
    {
        constexpr bool is_supported{detail::is_supported_width<T>()};
        static_assert(is_supported, "Type size must be at least 1 byte to 8 bytes and a power of 2\n");

        if constexpr(sizeof(T) == sizeof(uint64_t))
        {
            return static_cast<uint8_t>((value != 0) ? __builtin_ctzll(static_cast<unsigned long long>(value)) : types::bit_width<uint64_t>::value);
        }
        else if constexpr(sizeof(T) == sizeof(uint32_t))
        {
            if constexpr(arch::is_x64)
            {
                constexpr unsigned long long mask{static_cast<unsigned long long>(0x01) << types::bit_width<uint32_t>::value};
                return static_cast<uint8_t>(__builtin_ctzll(mask | static_cast<unsigned long long>(value)));
            }
            else return static_cast<uint8_t>((value != 0) ? __builtin_ctz(static_cast<unsigned int>(value)) : types::bit_width<uint32_t>::value);
        }
        else
        {
            constexpr unsigned int mask{0x01 << types::bit_width<T>::value};
            return static_cast<uint8_t>(__builtin_ctz(mask | static_cast<unsigned int>(value)));
        }
    }

    template<typename T, typename U>
    [[gnu::always_inline]]
    constexpr T convert_type(U value) noexcept
    {
        static_assert(__has_unique_object_representations(U), "convert_to: Source type has padding bytes, whose values are indeterminate and would leak into the result. Reorder its members or fill the gap explicitly.");
        return __builtin_bit_cast(T, value);
    }
}
