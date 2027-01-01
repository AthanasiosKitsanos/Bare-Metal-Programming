#include "output.h"
#include "cpu/interrupt_guard.h"

namespace
{
    constexpr char table[] =  {'0', '1', '2', '3', '4', '5', '6', '7', '8', '9', 'A', 'B', 'C', 'D', 'E', 'F'};

    [[gnu::always_inline]]
    inline char hex_digit(uint8_t nibble) noexcept { return *(table + nibble); }
}

namespace terminal
{
    void output::initialize() noexcept
    {
        cpu::interrupt_guard guard{};

        io::vga_text_buffer::clear();
        io::hardware_cursor::enable();

        // Since clear resets the whole vga state except the color, base_row(0), row(0), column(0) and if compiled in 64-bit we get index(0),
        // we just call the cursor position to 0 directly
        io::hardware_cursor::set_position(0);
    }
}
