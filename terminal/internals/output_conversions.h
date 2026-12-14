#pragma once

#include "tools/types.h"
#include "tools/builtin.h"

namespace terminal::internals
{
    constexpr uint8_t nibble{4};
    constexpr uint32_t number{0x1A3};
    constexpr uint8_t number_bits{types::bit_width<uint32_t>::value};
    constexpr uint8_t first_bit_pos{number_bits - builtin::leading_zeros(number) - 1};
    constexpr uint8_t total_nibbles_needed{(first_bit_pos  + nibble) >> (nibble - 1)};
}