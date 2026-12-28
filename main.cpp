#include "main.h"

constexpr uint32_t timer_frequency_hz{100};

extern "C" uint32_t _kernel_start;
extern "C" uint32_t _kernel_end;
extern "C" uint32_t kernel_call;

extern "C" [[noreturn]] void kernel_main()
{
    cpu::gdt::initialize();

    kernel::initialize_pit(timer_frequency_hz);
    kernel::set_timer_frequency(timer_frequency_hz);
    terminal::output::initialize();

    {
        kernel::memory::e820_memory_map map{kernel::memory::get_e820_memory_map()};
        kernel::memory::pmm_initialize(&map, reinterpret_cast<uintptr_t>(&_kernel_start), reinterpret_cast<uintptr_t>(&_kernel_end));
    }

    kernel::initialize_exceptions();
    drivers::initialize();

    // terminal::print<"Hex:\n">();
    // terminal::print<"{h}\n">(uint8_t{0});
    // terminal::print<"{h}\n">(uint8_t{255});
    // terminal::print<"{h}\n">(int8_t{-1});
    // terminal::print<"{h}\n">(uint16_t{4096});
    // terminal::print<"{h}\n\n">(int32_t{-2147483648}); // δηλαδή η ελάχιστη τιμή του int32_t

    // terminal::print<"Bin:\n">();
    // terminal::print<"{b}\n">(uint8_t{0});
    // terminal::print<"{b}\n">(uint8_t{1});
    // terminal::print<"{b}\n">(uint8_t{0x18});
    // terminal::print<"{b}\n">(int8_t{-1});
    // terminal::print<"{b}\n">(uint16_t{4096});
    // terminal::print<"{b}\n\n">(uint32_t{4294967295});

    // terminal::print<"Dec\n">();
    // terminal::print<"{}\n">(static_cast<uint32_t>(0));
    // terminal::print<"{}\n">(static_cast<uint32_t>(7));
    // terminal::print<"{}\n">(static_cast<uint8_t>(0xFF));
    // terminal::print<"{}\n">(static_cast<uint16_t>(0xFFFF));
    // terminal::print<"{}\n">(static_cast<int8_t>(-128));
    // terminal::print<"{}\n">(static_cast<int32_t>(INT32_MIN));
    // terminal::print<"{}\n">(static_cast<uint32_t>(UINT32_MAX));

    terminal::print<"{}|{}|{} {b}\n">('A', "Thanos", int32_t{-42}, uint8_t{5});


    // app::shell shell{};
    asm volatile("sti");
    // shell.run();

    for(;;)
    {
        asm volatile("hlt");
    }
}
