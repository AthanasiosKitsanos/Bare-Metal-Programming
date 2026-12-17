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
    constexpr bool is_x64{sizeof(uintptr_t) == 8};
}