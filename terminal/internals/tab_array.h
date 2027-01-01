#pragma once

#include "tools/sequence.h"
#include <stddef.h>

namespace terminal::internals
{
    template<size_t N>
    struct tab_array
    {
        static_assert(N > 0, "The size given must be greater than 0");
        static_assert((N & 7) == 0, "The size given must be a multiple of 8");

        private:
            static constexpr size_t size{N};
            char entries[size];

            template<size_t S>
            static constexpr char add_space() noexcept { return ' '; }

            template<size_t... I>
            constexpr tab_array(sequence::index_list<I...> ) noexcept: entries{add_space<I>()...}
            {}

        public:
            static constexpr size_t max_tabs{size >> 3};
            static_assert(max_tabs << 3 <= size, "Size given exceeds the number of tabs that fit inside the tab_array");

            constexpr tab_array() noexcept: tab_array(sequence::make_index_list<size>{})
            {}

            [[gnu::always_inline]]
            const char* begin() const noexcept { return entries; }
    };
}
