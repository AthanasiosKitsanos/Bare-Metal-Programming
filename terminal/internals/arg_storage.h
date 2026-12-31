#pragma once

#include "tools/types.h"
#include "format_parse.h"
#include "output_conversions.h"
#include "tools/count.h"
#include "tools/builtin.h"

namespace terminal::internals
{
    struct buffer
    {
        private:
            template<typename T, format_parser::representation Rep>
            static consteval size_t get_buffer_size() noexcept
            {
                if constexpr(Rep == format_parser::representation::hex) return types::total_nibbles<T>::value + 2;
                else if constexpr(Rep == format_parser::representation::bin) return types::bit_width<T>::value + 2;
                else if constexpr(Rep == format_parser::representation::dec)
                {
                    using unsigned_type = types::convert_to_unsigned<T>;
                    unsigned_type type_value{0};
                    size_t counter{0};
                    if constexpr(types::is_signed<T>::value)
                    {
                        ++counter;
                        type_value = static_cast<unsigned_type>(static_cast<unsigned_type>(1) << (types::bit_width<T>::value - 1));
                    }
                    else type_value = static_cast<unsigned_type>(~static_cast<unsigned_type>(0));

                    for(; type_value != 0; type_value /= 10) ++counter;

                    if constexpr(!types::is_signed<T>::value)
                    {
                        counter = static_cast<size_t>((counter + 1) & static_cast<size_t>(~static_cast<size_t>(1)));
                    }
                    return counter;
                }
                else static_assert(false, "Numbers can not have the lexical flag '{l}'");
            }

        public:
            template<typename T, format_parser::representation Rep>
            struct size
            {
                static constexpr size_t value{get_buffer_size<T, Rep>()};
            };
    };

    template<size_t K, typename T, format_parser::representation Rep>
    struct arg_storage
    {
        private:
            static constexpr size_t size{buffer::size<T, Rep>::value};
            static_assert(size <= UINT8_MAX, "Size must not exceed 255");
            char text[size];

        public:
            const uint8_t length;

        private:
            [[gnu::always_inline]]
            uint8_t pick_convertion(const T value) noexcept
            {
                const char* ptr_start{};
                char* end{text + size};
                if constexpr(Rep == format_parser::representation::dec) ptr_start = internals::convert_to_dec(value, end);
                else if constexpr(Rep == format_parser::representation::hex) ptr_start = internals::convert_to_hex(value, end);
                else ptr_start = internals::convert_to_bin(value, end);
                return static_cast<uint8_t>(end - ptr_start);
            }

        public:
            [[gnu::always_inline]]
            explicit arg_storage(const T value) noexcept: length{pick_convertion(value)}
            {}

            [[gnu::always_inline]] [[nodiscard]]
            const char* begin() const noexcept { return text + size - length;}

    };

    template<size_t K, format_parser::representation Rep>
    struct arg_storage<K, const char*, Rep>
    {
        static_assert(Rep == format_parser::representation::dec, "Argument of type 'const char*' must have a dec representation, use {} without letters inside");
        size_t length;

        [[gnu::always_inline]]
        constexpr explicit arg_storage(const char* ptr) noexcept: length{static_cast<size_t>(count::str_len(ptr))}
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
        static_assert(Rep == format_parser::representation::dec, "Argument of type 'bool' must have a dec or a lexical representation, use {} or {l}");

        [[gnu::always_inline]]
        constexpr explicit arg_storage(bool) noexcept {}
    };

    // The buffer below will be only used for the lexical boolean
    inline constexpr char lexical_buffer[]{"truefalse"};

    template<size_t K>
    struct arg_storage<K, bool, format_parser::representation::lex>
    {
        private:
            static constexpr size_t true_length{count::str_len("true")};

        public:
            [[gnu::always_inline]]
            constexpr explicit arg_storage(const bool) noexcept {}

            [[gnu::always_inline]]
            static constexpr const char* begin(bool value) noexcept
            {
                const bool is_false{!value};
                return lexical_buffer + (is_false << builtin::trailing_zeros(true_length));
            }

            [[gnu::always_inline]]
            static constexpr size_t length(const bool value) noexcept
            {
                const bool is_false{!value};
                return true_length + is_false;
            }
    };

    template<typename Tokens, typename List, typename... Args>
    struct arg_storage_collection;

    template<typename Tokens, size_t... I, typename... Args>
    struct arg_storage_collection<Tokens, sequence::index_list<I...>, Args...>
        : arg_storage<I, Args, Tokens{}.get_argument(I).rep>...
    {
        [[gnu::always_inline]]
        explicit arg_storage_collection(Args... values) noexcept: arg_storage<I, Args, Tokens{}.get_argument(I).rep>{values}...
        {} 
    };

    namespace testing
    {
        static_assert(buffer::size<int8_t, format_parser::representation::hex>::value == 4);
        static_assert(buffer::size<uint8_t, format_parser::representation::hex>::value == 4);
        static_assert(buffer::size<int16_t, format_parser::representation::hex>::value == 6);
        static_assert(buffer::size<uint16_t, format_parser::representation::hex>::value == 6);
        static_assert(buffer::size<int32_t, format_parser::representation::hex>::value == 10);
        static_assert(buffer::size<uint32_t, format_parser::representation::hex>::value == 10);
        static_assert(buffer::size<int64_t, format_parser::representation::hex>::value == 18);
        static_assert(buffer::size<uint64_t, format_parser::representation::hex>::value == 18);

        static_assert(buffer::size<int8_t, format_parser::representation::dec>::value == 4);
        static_assert(buffer::size<uint8_t, format_parser::representation::dec>::value == 4);
        static_assert(buffer::size<int16_t, format_parser::representation::dec>::value == 6);
        static_assert(buffer::size<uint16_t, format_parser::representation::dec>::value == 6);
        static_assert(buffer::size<int32_t, format_parser::representation::dec>::value == 11);
        static_assert(buffer::size<uint32_t, format_parser::representation::dec>::value == 10);
        static_assert(buffer::size<int64_t, format_parser::representation::dec>::value == 20);
        static_assert(buffer::size<uint64_t, format_parser::representation::dec>::value == 20);

        static_assert(buffer::size<int8_t, format_parser::representation::bin>::value == 10);
        static_assert(buffer::size<uint8_t, format_parser::representation::bin>::value == 10);
        static_assert(buffer::size<int16_t, format_parser::representation::bin>::value == 18);
        static_assert(buffer::size<uint16_t, format_parser::representation::bin>::value == 18);
        static_assert(buffer::size<int32_t, format_parser::representation::bin>::value == 34);
        static_assert(buffer::size<uint32_t, format_parser::representation::bin>::value == 34);
        static_assert(buffer::size<int64_t, format_parser::representation::bin>::value == 66);
        static_assert(buffer::size<uint64_t, format_parser::representation::bin>::value == 66);

        using arg_stor_const_char = arg_storage<0, const char*, format_parser::representation::dec>;
        static_assert(arg_stor_const_char{""}.length == 0);
        static_assert(arg_stor_const_char{"Thanos"}.length == 6);
        static_assert(arg_stor_const_char{"AB\0CD"}.length == 2);
        static_assert(sizeof(arg_stor_const_char) == sizeof(size_t));

        using arg_stor_char = arg_storage<0, char, format_parser::representation::dec>;
        static_assert(sizeof(arg_stor_char) == 1);

        using arg_stor_bool_0 = arg_storage<0, bool, format_parser::representation::lex>;
        static_assert(sizeof(arg_stor_bool_0) == 1);
        static_assert(arg_stor_bool_0::length(true) == 4);
        static_assert(arg_stor_bool_0::length(false) == 5);
        
        constexpr tools::fixed_string str{"{h} {l} {}"};
        using t_collection = format_parser::valid_token_collection<str>;
        using list = sequence::make_index_list<3>;
        static_assert(sizeof(arg_storage_collection<t_collection, list, int16_t, bool, const char*>) == 12);
        
    }
}
