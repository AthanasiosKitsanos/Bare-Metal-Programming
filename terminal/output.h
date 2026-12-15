#pragma once

#include "io/hardware_cursor.h"
#include "io/vga_text_buffer.h"
#include "tools/builtin.h"
#include "tools/arch.h"
#include "tools/fixed_string.h"
#include "internals/tab_array.h"
#include "internals/output_conversions.h"

namespace terminal
{
    class output
    {
        template<tools::fixed_string Fmt, typename... Args>
        friend void print(Args... values) noexcept [[REGPARM(3)]];

        using spaces_t = internals::tab_array<io::vga_text_buffer::vga_width>;
        inline static constexpr spaces_t array_of_spaces{};

        [[gnu::always_inline]]
        inline static vga_state_packed read_vga_state() noexcept
        {
            return builtin::convert_type<vga_state_packed>(io::vga_text_buffer::state);
        }

        [[gnu::always_inline]]
        inline static void write_vga_state(const vga_state_packed state_snapshot) noexcept
        {
            io::vga_text_buffer::state = builtin::convert_type<io::types_t::state_t>(state_snapshot);
        }

        [[gnu::always_inline]]
        static inline void sync_cursor(const vga_state_packed state_snapshot) noexcept
        {
            const uint16_t pos{io::vga_text_buffer::get_position(state_snapshot)};
            io::hardware_cursor::set_position(pos);
        }

        // Function does not support special characters, i.e. '\n'
        [[gnu::always_inline]] [[nodiscard]]
        static vga_state_packed write_text(vga_state_packed state_snapshot, const char* ptr, const size_t length) noexcept
        {
            return io::vga_text_buffer::write_on_screen(state_snapshot, ptr, length);
        }

        // Used if the string is only one character, do not use for special characters, i.e. '\n'
        [[gnu::always_inline]] [[nodiscard]]
        static vga_state_packed write_single_character(vga_state_packed state_snapshot, const char c) noexcept
        {
            return io::vga_text_buffer::put(state_snapshot, c);
        }

        // Used only for detecting the '\n' character
        [[gnu::always_inline]] [[nodiscard]]
        static vga_state_packed go_to_next_line(vga_state_packed state_snapshot) noexcept
        {
            return io::vga_text_buffer::new_line(state_snapshot);
        }

        [[gnu::always_inline]] [[nodiscard]]
        static vga_state_packed go_to_line_start(vga_state_packed state_snapshot) noexcept
        {
            return io::vga_text_buffer::line_start(state_snapshot);
        }

        [[gnu::always_inline]] [[nodiscard]]
        static vga_state_packed horizontal_tab(vga_state_packed state_snapshot, const size_t length) noexcept
        {
            const uint8_t column{static_cast<uint8_t>(state_snapshot >> layout::isolate_column)};
            const size_t total_length{(length << 3) - (column & 7)};
            state_snapshot = io::vga_text_buffer::write_on_screen(state_snapshot, array_of_spaces.begin(), total_length);
            return state_snapshot;
        }

        template<typename T>
        [[gnu::always_inline]]
        static const char* make_hex(T value, char* ptr) noexcept
        {
            return internals::convert_to_hex(value, ptr);
        }

        public:
            output() noexcept = delete;

            // Public methods
            static void initialize() noexcept;
    };
}
