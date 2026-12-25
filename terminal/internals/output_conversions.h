#pragma once

#include "tools/types.h"
#include "tools/builtin.h"
#include "tools/arch.h"

namespace terminal::internals
{
    constexpr uint8_t nibble{4};

    template<typename T>
    consteval size_t get_output_size() noexcept
    {
        using unsigned_type = types::convert_to_unsigned<T>;
        unsigned_type max_type_value{0};
        size_t counter{0};
        if constexpr(types::is_signed<T>::value)
        {
            ++counter;
            max_type_value = static_cast<unsigned_type>(static_cast<unsigned_type>(1) << (types::bit_width<T>::value - 1));
        }
        else max_type_value = static_cast<unsigned_type>(~static_cast<unsigned_type>(0));

        for(; max_type_value != 0; max_type_value /= 10) ++counter;

        if constexpr(!types::is_signed<T>::value)
        {
            counter = static_cast<size_t>((counter + 1) & static_cast<size_t>(~static_cast<size_t>(1)));
        }
        return counter;
    }
    
    template<typename T>
    struct dec_output_size
    {
        static constexpr size_t value{get_output_size<T>()};
    };

    static_assert(dec_output_size<int8_t>::value == 4);
    static_assert(dec_output_size<uint8_t>::value == 4);
    static_assert(dec_output_size<int16_t>::value == 6);
    static_assert(dec_output_size<uint16_t>::value == 6);
    static_assert(dec_output_size<int32_t>::value == 11);
    static_assert(dec_output_size<uint32_t>::value == 10);
    static_assert(dec_output_size<int64_t>::value == 20);
    static_assert(dec_output_size<uint64_t>::value == 20);

    template<typename T>
    [[REGPARM(2)]]
    const char* convert_to_dec(T value, char* ptr) noexcept
    {
        using unsigned_type = types::convert_to_unsigned<T>;
        bool is_less_than_zero{false};
        unsigned_type val{static_cast<unsigned_type>(value)};
        if constexpr(types::is_signed<T>::value)
        {
            is_less_than_zero = (value < 0);
            val = is_less_than_zero ? static_cast<unsigned_type>(static_cast<unsigned_type>(0) - val) : val;
        }
        
        unsigned_type tens{0};
        do
        {
                const unsigned_type quotient{static_cast<unsigned_type>(val / 100)};
                const unsigned_type remainder{static_cast<unsigned_type>(val - q * 100)};
                tens = static_cast<unsigned_type>((remainder * 103) >> 10);
                const unsigned_type ones{static_cast<unsigned_type>(remainder - tens * 10)};
                const uint16_t vessel{static_cast<uint16_t>((ones << 8) + tens + 0x3030)};
                ptr -= sizeof(uint16_t);
                using uint16_al [[gnu::may_alias]] = uint16_t;
                *(reinterpret_cast<uint16_al*>(ptr)) = vessel;
            val = q;
        }while(val != 0);

        ptr += (tens == 0);
        if constexpr(types::is_signed<T>::value)
        {
            *(ptr - 1) = '-';
            ptr -= is_less_than_zero;
        }
        return ptr;
    }
    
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
        *(reinterpret_cast<uint16_al*>(ptr)) = prefix;
        return ptr;
    }

	template<typename T>
	[[REGPARM(2)]]
	const char* convert_to_bin(T value, char* ptr) noexcept
	{
		constexpr uint32_t mask{0x08080808ul};
		constexpr uint32_t char_0{0x30303030ul};
		constexpr uint32_t magic_num{0x08040201ul};
		
		using uint32_al [[gnu::may_alias]] = uint32_t;
		using unsigned_type = types::convert_to_unsigned<T>;
		unsigned_type val{static_cast<unsigned_type>(value)};

		do
		{
			const uint8_t isolated{static_cast<uint8_t>(val & 0x0F)};
			const uint32_al result{static_cast<uint32_t>((((isolated * magic_num) & mask) >> 3) + char_0)};
			ptr -= sizeof(uint32_t);
			*(reinterpret_cast<uint32_al*>(ptr)) = result;
			val >>= nibble;
		}while(val != 0);

		using uint16_al [[gnu::may_alias]] = uint16_t;
		constexpr uint8_t nibble_mask{nibble - 1};
		// We pass as a parameter the value | 1, since it does not change the required result of the round up
		const uint8_t length_of_bits_needed{static_cast<uint8_t>(types::bit_width<unsigned_type>::value - builtin::leading_zeros(static_cast<unsigned_type>(value | 1)))};
		const uint8_t step_right{static_cast<uint8_t>(((length_of_bits_needed + nibble_mask) & ~nibble_mask) - length_of_bits_needed)};
		ptr += step_right;
		ptr -= sizeof(uint16_t);

		constexpr uint16_t prefix{0x6230};
		*(reinterpret_cast<uint16_al*>(ptr)) = prefix;
		return ptr;
	}
}
