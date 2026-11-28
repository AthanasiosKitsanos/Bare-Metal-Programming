#pragma once

#include "io/vga_text_buffer.h"
#include "io/hardware_cursor.h"
#include "tools/builtin.h"
#include "tools/arch.h"
#include "tools/fixed_string.h"

namespace terminal
{
    class output
    {
        template<tools::fixed_string Fmt, typename... Args>
        friend void print(Args... values) noexcept [[REGPARM(3)]];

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
        [[gnu::always_inline]]
        static vga_state_packed write_text(vga_state_packed state_snapshot, const char* ptr, const size_t length) noexcept
        {
            return io::vga_text_buffer::write_on_screen(state_snapshot, ptr, length);
        }

        // Used if the string is only one character, do not use for special characters, i.e. '\n'
        [[gnu::always_inline]]
        static vga_state_packed write_single_character(vga_state_packed state_snapshot, const char c) noexcept
        {
            return io::vga_text_buffer::put(state_snapshot, c);
        }

        // Used only for detecting the '\n' character
        [[gnu::always_inline]]
        static vga_state_packed n_line(vga_state_packed state_snapshot) noexcept
        {
            return io::vga_text_buffer::new_line(state_snapshot);
        }

        public:
            output() noexcept = delete;

            // Public methods
            static void initialize() noexcept;
    };
}
