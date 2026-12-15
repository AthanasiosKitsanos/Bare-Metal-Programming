#pragma once

#include "tools/types.h"
#include "tools/builtin.h"
#include "tools/arch.h"

namespace terminal::internals
{
    constexpr uint8_t nibble{4};

    static constexpr char hex_symbols[] =
    {
        '0',
        '1',
        '2',
        '3',
        '4',
        '5',
        '6',
        '7',
        '8',
        '9',
        'A',
        'B',
        'C',
        'D',
        'E',
        'F'
    };
    
    template<typename T>
    [[REGPARM(2)]]
    constexpr const char* convert_to_hex(T value, char* ptr) noexcept
    {   
        do
        {
            const uint8_t isolated{static_cast<uint8_t>(value & 0xF)};
            --ptr;
            *ptr = static_cast<char>('0' + isolated + (isolated > 9) * 7);
            value >>= nibble;
        }while(value != 0);
        
        // This means that the prefix is the characters 'x' and '0', and since the x86 arch uses little endian, in the memory it will pass as '0' and 'x'
        constexpr uint16_t prefix{0x7830};
        ptr -= 2;
        uint16_t* ptr_16{reinterpret_cast<uint16_t*>(ptr)};
        *ptr_16 = prefix;
        __builtin_memcpy(ptr, &prefix, sizeof(prefix));
        // ptr -= 2;
        // *(reinterpret_cast<uint16_t*>(ptr)) = prefix;
        return ptr;
    }
}