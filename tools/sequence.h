#pragma once

#include <stddef.h>
#include "types.h"

namespace sequence
{
    template<size_t... I>
    struct index_list{};
    
    #if defined(__clang__)
        template<typename T, T... I>
        struct typed_list{};

        template<typename T>
        struct to_index_list;

        template<size_t... I>
        struct to_index_list<typed_list<size_t, I...>>
        {
            using type = index_list<I...>;
        };

        template<size_t N>
        using make_index_list = typename to_index_list<__make_integer_seq<typed_list, size_t, N>>::type;
        
    #else
        template<size_t N>
        using make_index_list = index_list<__integer_pack(N)...>;
    #endif

    static_assert(types::cmp::equal<make_index_list<3>, index_list<0, 1, 2>>::value, "make_index_list<3> must be index_list<0, 1, 2>");
    static_assert(types::cmp::equal<make_index_list<0>, index_list<>>::value, "make_index_list<0> must be an empty index_list");
}
