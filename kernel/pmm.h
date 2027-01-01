#pragma once

#include <stdint.h>
#include <stddef.h>

namespace kernel::memory
{
    struct e820_memory_map;

    enum class pmm_result: uint8_t
    {
        success = 0x00,
        failed = 0x01,
        reserved = 0x02,
        out_of_range = 0x03,
        zero_frames = 0x04
    };

    [[gnu::regparm(3)]]
    void pmm_initialize(const e820_memory_map *map, const uintptr_t kernel_start, const uintptr_t kernel_end) noexcept;

    void NewFunction(size_t i);

    void* pmm_allocate_frame() noexcept;

    [[gnu::regparm(1)]]
    void* pmm_allocate_contiguous_frames(const size_t frames) noexcept;

    [[gnu::regparm(2)]]
    pmm_result pmm_free_contiguous_frames(const void* address, const size_t frames) noexcept;

    [[gnu::regparm(1)]]
    pmm_result pmm_free_frame(const void*) noexcept;

    size_t pmm_total_frames() noexcept;
    size_t pmm_used_frames() noexcept;
    size_t pmm_free_frames() noexcept;

    namespace test
    {
        void allocate_8_frames() noexcept;
    }
}
