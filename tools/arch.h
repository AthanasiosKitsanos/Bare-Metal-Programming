#pragma once

#ifdef __x86_64__
    #define REGPARM(n)
#else
    #define REGPARM(n) gnu::regparm(n)
#endif

#include <stddef.h>
#include <stdint.h>

namespace arch
{
    template<size_t N>
    struct nothing{};
    
    template<bool B, typename T, typename U>
    struct pick
    {
        using type = T;
    };
    
    template<typename T, typename U>
    struct pick<false, T, U>
    {
        using type = U;
    };
    
    constexpr bool is_x64{sizeof(uintptr_t) == 8};
}