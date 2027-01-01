_interrupt_preamble_size = 52;
_kernel_stack_size = _kernel_raw_stack + _interrupt_preamble_size;
_interrupt_stack_size = _interrupt_raw_stack + (_interrupt_raw_stack + _interrupt_preamble_size) * 17;
_kernel_size = _bss_start - _kernel_start;

ENTRY(kernel_entry)

SECTIONS
{
    . = 0x100000;
    _kernel_start = .;

    .text :
    {
        *kernel_entry.o(.text*)
        *(
            .text.unlikely.*
            .text.unlikely
        )
        *(.text*)
    }

    .rodata :
    {
        *(.rodata*)
    }

    .data :
    {
        *(.data*)
    }

    .bss :
    {
        . = ALIGN(32);
        _bss_start = .;
        *(COMMON)
        *(.bss*)
        _bss_end = .;
    }

    _kernel_stack_bottom = .;
    . += _kernel_stack_size;
    _kernel_stack_top = .;

    _interrupt_stack_bottom = .;
    . += _interrupt_stack_size;
    _interrupt_stack_top = .;

    _kernel_end = .;
}
