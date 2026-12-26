#pragma once

#include <stddef.h>

namespace count
{
    [[gnu::always_inline]]
    constexpr size_t str_len(const char* ptr) noexcept
    {
        const char* end{ptr};
        while(*end != '\0') ++end;
        return static_cast<size_t>(end - ptr);
    }
}