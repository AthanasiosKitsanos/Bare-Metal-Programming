#pragma once

#include "tools/types.h"
#include "tools/builtin.h"
#include "tools/arch.h"

namespace terminal::internals
{
    constexpr uint8_t nibble{4};

    template<typename T>
    [[REGPARM(2)]]
    const char* convert_to_hex(T value, char* ptr) noexcept
    {   
        using unsigned_type = types::convert_to_unsigned<T>;
        unsigned_type val{static_cast<unsigned_type>(value)};
        do
        {
            const uint8_t isolated{static_cast<uint8_t>(val & 0xF)};
            --ptr;
            *ptr = static_cast<char>('0' + isolated + (isolated > 9) * 7);
            val >>= nibble;
        }while(val != 0);

        using uint16_al [[gnu::may_alias]] = uint16_t; 
        // This means that the prefix is the characters 'x' and '0', and since the x86 arch uses little endian, in the memory it will pass as '0' and 'x'
        constexpr uint16_t prefix{0x7830};
        ptr -= 2;
        *(reinterpret_cast<uint16_al*>(ptr)) = prefix;
        // __builtin_memcpy(ptr, &prefix, sizeof(prefix));
        return ptr;
    }
}