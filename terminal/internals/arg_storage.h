#pragma once

#include "tools/types.h"
#include "format_parse.h"
#include "output_conversions.h"
#include "tools/count.h"

namespace terminal::internals
{   
    template<typename T, format_parser::representation Rep>
    consteval size_t get_buffer_size() noexcept
    {
        if constexpr(Rep == format_parser::representation::hex) return types::total_nibbles<T>::value + 2;
        else if constexpr(Rep == format_parser::representation::bin) return types::bit_width<T>::value + 2;
        else if constexpr(Rep == format_parser::representation::dec)
        {
            using unsigned_type = types::convert_to_unsigned<T>;
            unsigned_type type_value{0};
            size_t counter{0};
            const bool is_signed{types::is_signed<T>::value};
            if constexpr(is_signed)
            {
                ++counter;
                type_value = static_cast<unsigned_type>(static_cast<unsigned_type>(1) << (types::bit_width<T>::value - 1));
            }
            else type_value = static_cast<unsigned_type>(~static_cast<unsigned_type>(0));
    
            for(; type_value != 0; type_value /= 10) ++counter;
    
            if constexpr(!is_signed)
            {
                counter = static_cast<size_t>((counter + 1) & static_cast<size_t>(~static_cast<size_t>(1)));
            }
            return counter;
        }
        else static_assert(false, "Numbers can not have the lexical flag '{l}'");
    }

    template<typename T, format_parser::representation Rep>
    struct create_buffer
    {
        static constexpr size_t value{get_buffer_size<T, Rep>()};
    };
    
    template<size_t K, typename T, format_parser::representation Rep>
    struct arg_storage;

    template<size_t K, format_parser::representation Rep>
    struct arg_storage<K, const char*, Rep>
    {
        static_assert(Rep == format_parser::representation::dec, "Argument of type 'const char*' must have a dec representation, use {} without letters inside");
        const size_t length;

        [[gnu::always_inline]]
        constexpr explicit arg_storage(const char* ptr) noexcept: length{count::str_len(ptr)}
        {}
    };

    template<size_t K, format_parser::representation Rep>
    struct arg_storage<K, char, Rep>
    {
        static_assert(Rep == format_parser::representation::dec, "Argument of type 'char' must have a dec representation, use {} without letters inside");

        [[gnu::always_inline]]
        constexpr explicit arg_storage(char) noexcept {}
    };

    template<size_t K, format_parser::representation Rep>
    struct arg_storage<K, bool, Rep>
    {
        static_assert(Rep == format_parser::representation::dec || Rep == format_parser::representation::lex, "Argument of type 'bool' must have a dec or a lexical representation, use {} or {l}");

        [[gnu::always_inline]]
        constexpr explicit arg_storage(bool) noexcept {}
    };

    namespace testing
    {
        static_assert(dec_output_size<int8_t>::value == 4);
        static_assert(dec_output_size<uint8_t>::value == 4);
        static_assert(dec_output_size<int16_t>::value == 6);
        static_assert(dec_output_size<uint16_t>::value == 6);
        static_assert(dec_output_size<int32_t>::value == 11);
        static_assert(dec_output_size<uint32_t>::value == 10);
        static_assert(dec_output_size<int64_t>::value == 20);
        static_assert(dec_output_size<uint64_t>::value == 20);

        constexpr size_t size_unsigned_8_hex{buffer_size<uint8_t, format_parser::representation::hex>()};
        constexpr size_t size_unsigend_16_bin{buffer_size<uint16_t, format_parser::representation::bin>()};
        constexpr size_t size_signed_8_dec{buffer_size<int8_t, format_parser::representation::dec>()};
        
        using arg_stor_const_char = arg_storage<0, const char*, format_parser::representation::dec>;
        static_assert(arg_stor_const_char{""}.length == 0);
        static_assert(arg_stor_const_char{"Thanos"}.length == 6);
        static_assert(arg_stor_const_char{"AB\0CD"}.length == 2);
        static_assert(sizeof(arg_stor_const_char) == sizeof(size_t));

        using arg_stor_char = arg_storage<0, char, format_parser::representation::dec>;
        static_assert(sizeof(arg_stor_char) == 1);

        using arg_stor_bool_0 = arg_storage<0, bool, format_parser::representation::dec>;
        using arg_stor_bool_1 = arg_storage<0, bool, format_parser::representation::lex>;
        static_assert(sizeof(arg_stor_bool_0) == 1);
        static_assert(sizeof(arg_stor_bool_1) == 1);
    }
}