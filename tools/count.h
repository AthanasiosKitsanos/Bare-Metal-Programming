#pragma once

#include <stddef.h>
#include "tools/arch.h"

namespace count
{
    [[gnu::noinline]] [[REGPARM(1)]]
    constexpr uint8_t str_len(const char* ptr) noexcept
    {
        uint8_t count{0};
        for(; *ptr != '\0'; ++ptr) ++count;
        return count;
    }
}