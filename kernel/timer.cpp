#include <stdint.h>
#include "timer.h"
#include "logger.h"
#include "internal/interrupt_frame.h"
#include "cpu/interrupt_guard.h"

namespace
{
    constexpr uint32_t milliseconds_per_second{1000};

    volatile uint32_t g_timer_ticks{0};
    uint32_t g_timer_frequency{0};
}

namespace kernel
{
    [[gnu::regparm(1)]]
    void handle_timer_interrupt(interrupt_frame* frame) noexcept
    {
        // Interrupt Gate of type 0xE makes IF(Interrupt Flag) zero
        // meaning no other interrupt comes between read and write
        static_cast<void>(frame);
        const uint32_t ticks_snapshot{g_timer_ticks + 1};
        g_timer_ticks = ticks_snapshot;
    }

    void set_timer_frequency(uint32_t frequency) noexcept { g_timer_frequency = frequency; }

    uint32_t timer_ticks() noexcept { return g_timer_ticks; }
    uint32_t timer_frequency() noexcept { return g_timer_frequency; }
    uint32_t uptime_seconds() noexcept
    {
        const uint32_t frequency{g_timer_frequency};
        if(frequency == 0) return 0;
        return g_timer_ticks / frequency;
    }

    void sleep_ticks(uint32_t ticks) noexcept
    {
        constexpr uint32_t interrupt_flag{1u << 9};
        const uint32_t start{g_timer_ticks};
        bool was_enabled{static_cast<bool>(cpu::read_eflags() & interrupt_flag)};
        while((g_timer_ticks - start) < ticks) asm volatile("sti; hlt");
        if(!was_enabled) asm volatile("cli");
    }

    void sleep_ms(uint32_t ms) noexcept
    {
        const uint32_t frequency{g_timer_frequency};
        if(frequency == 0 || ms == 0) return;

        const uint32_t whole_seconds{ms / milliseconds_per_second};
        const uint32_t remaining_milliseconds{ms - (whole_seconds * milliseconds_per_second)};

        if(whole_seconds > UINT32_MAX / frequency)
        {
            sleep_ticks(UINT32_MAX);
            return;
        }

        const uint32_t whole_second_ticks{whole_seconds * frequency};
        const uint32_t remaining_ticks{(remaining_milliseconds * frequency + milliseconds_per_second - 1) / milliseconds_per_second};

        if(whole_second_ticks > UINT32_MAX - remaining_ticks)
        {
            sleep_ticks(UINT32_MAX);
            return;
        }

        sleep_ticks(whole_second_ticks + remaining_ticks);
    }
}
