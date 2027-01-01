#include "pmm.h"
#include "e820.h"
#include "cpu/features.h"
#include <immintrin.h>
#include "tools/cmp.h"
#include "tools/builtin.h"
#include "tools/math.h"
#include "internal/pmm_templates.h"
#include "terminal/output.h"

namespace
{
    struct bit_n_byte
    {
        size_t byte_index;
        uint8_t bit_index;

        [[gnu::always_inline]]
        inline bit_n_byte() noexcept = default;

        [[gnu::always_inline]]
        inline bit_n_byte(const size_t byte, const uint8_t bit) noexcept: byte_index{byte}, bit_index{bit}
        {}

        [[gnu::always_inline]]
        inline bool operator<(const bit_n_byte& other) const noexcept
        {
            return byte_index < other.byte_index || (byte_index == other.byte_index && bit_index < other.bit_index);
        }
    };

    struct bitmap
    {
        uint8_t* start{nullptr};
        const uint8_t* end{nullptr};
        const uint8_t* search_begin{nullptr};
    };

    size_t g_used_frames{0};
    size_t g_total_frames{0};
    bitmap g_bitmap{};

    // Converts physical address to a frame index
    [[gnu::always_inline]]
    inline size_t frame_index(const uintptr_t address) noexcept { return address >> frame_shift; }

    // Converts a frame index to physical address
    [[gnu::always_inline]]
    inline uintptr_t frame_address(const size_t index) noexcept { return index << frame_shift; }

    // Convert a frame index to a bitmap index
    [[gnu::always_inline]]
    inline size_t bitmap_index(const size_t frame) noexcept { return frame >> bits_per_byte_shift; }

    // Takes the bit position of a frame inside the bitmap
    [[gnu::always_inline]]
    inline uint8_t bit_position(const size_t frame) noexcept { return static_cast<uint8_t>(frame & bit_mask); }

    // Converts a frame index to bit and byte position
    [[gnu::always_inline]]
    inline bit_n_byte get_bit_n_byte(const size_t index) noexcept { return {(index >> bits_per_byte_shift), static_cast<uint8_t>(index & bit_mask)}; }

    // The 2nd parm changes and the new value returns
    [[gnu::always_inline]]
    inline uint8_t set_frame_used(uint8_t* const ptr, uint8_t value, const uint8_t left_shift) noexcept
    {
        value |= (1 << left_shift);
        *ptr = value;
        ++g_used_frames;
        return value;
    }

    [[gnu::always_inline]]
    inline void set_frame_free(uint8_t* const ptr, const uint8_t bit_index) noexcept
    {
        *ptr &= ~(1 << bit_index);
        --g_used_frames;
    }

    [[gnu::always_inline]]
    inline bool is_frame_used(const uint8_t* const ptr, const uint8_t bit_index) noexcept
    {
        return (*ptr & (1 << bit_index)) != 0;
    }

    // SIMD Methods
    constexpr uint8_t gpr_flag{0x00};
    constexpr uint8_t simd_flag{0x01};
    constexpr uint8_t avx2_flag{0x02};

    struct allocation_run
    {
        size_t start_frame{};
        size_t length{};
    };

    [[gnu::always_inline]]
    inline size_t run_found(const uint8_t* const ptr, const size_t length) noexcept
    {
        return (((ptr - g_bitmap.start) << bits_per_byte_shift) - length);
    }

    [[gnu::always_inline]]
    inline void contiguous_8_core_inline(allocation_run* const run, const size_t frames, const uint8_t* const end, const uint8_t** start) noexcept
    {
        const uint8_t* current{*start};
        size_t length{run->length};

        const array_of_shifts<uint8_t> shifts{frames};

        for(; current < end; ++current)
        {
            const uint8_t current_value{*current};

            if(current_value == 0x00)
            {
                length += byte_size;
                if(length >= frames)
                {
                    length -= byte_size;
                    run->start_frame = run_found(current, length);
                    break;
                }
            }
            else if(current_value == 0xFF) length ^= length;
            else
            {
                if((length + static_cast<size_t>(builtin::trailing_zeros(current_value))) >= frames)
                {
                    run->start_frame = run_found(current, length);
                    break;
                }

                if(frames <= 7)
                {
                    /*
                        Since we get here only if frames <= 7 (maximum amount of free frames in the middle)
                        and the inverted byte is not 0, means that the run here is completed.
                        So we don't really care if the length suddenly becomes huge (wrap around)
                        since we only care about the frames
                    */
                    uint8_t inverted_value{shifts.space(static_cast<uint8_t>(~current_value))};
                    if(inverted_value != 0)
                    {
                        length = -builtin::trailing_zeros(inverted_value);
                        run->start_frame = run_found(current, length);
                        break;
                    }

                }

                length = static_cast<size_t>(builtin::leading_zeros(current_value));
            }
        }
        run->length = (current < end) ? frames : length;
        *start = current;
    }

    // IMPORTANT keep is sync with contiguous_8_core_inline right above
    [[gnu::noinline]] [[gnu::regparm(3)]]
    void contiguous_8_core(allocation_run* const run, const size_t frames, const uint8_t* const end, const uint8_t** start) noexcept
    {
        const uint8_t* current{*start};
        size_t length{run->length};

        const array_of_shifts<uint8_t> shifts{frames};

        for(; current < end; ++current)
        {
            const uint8_t current_value{*current};

            if(current_value == 0x00)
            {
                length += byte_size;
                if(length >= frames)
                {
                    length -= byte_size;
                    run->start_frame = run_found(current, length);
                    break;
                }
            }
            else if(current_value == 0xFF) length ^= length;
            else
            {
                if((length + static_cast<size_t>(builtin::trailing_zeros(current_value))) >= frames)
                {
                    run->start_frame = run_found(current, length);
                    break;
                }

                if(frames <= 7)
                {
                    /*
                        Since we get fhere only if frames <= 7 (maximum amount of free frames in the middle)
                        and the inverted byte is not 0, means that the run here is completed.
                        So we don't really care if the length suddenly becomes huge (wrap around)
                        since we only care about the frames
                    */
                    uint8_t inverted_value{shifts.space(static_cast<uint8_t>(~current_value))};
                    if(inverted_value != 0)
                    {
                        length = -builtin::trailing_zeros(inverted_value);
                        run->start_frame = run_found(current, length);
                        break;
                    }

                }

                length = static_cast<size_t>(builtin::leading_zeros(current_value));
            }
        }
        run->length = (current < end) ? frames : length;
        *start = current;
    }

    constexpr size_t width_16{16};
    [[gnu::always_inline]] [[gnu::regparm(3)]]
    inline void contiguous_16_core_inline(allocation_run* const run, const size_t frames, const uint16_t* const end, const uint16_t** start) noexcept
    {
        const uint16_t* current{*start};
        size_t length{run->length};

        const array_of_shifts<uint16_t> shifts{frames};

        for(; current < end; ++current)
        {
            const uint16_t current_value{*current};

            if(current_value == 0x0000)
            {
                length += width_16;
                if(length >= frames)
                {
                    length -= width_16;
                    run->start_frame = run_found(reinterpret_cast<const uint8_t*>(current), length);
                    break;
                }
            }
            else if(current_value == 0xFFFF) length ^= length;
            else
            {
                if((length + static_cast<size_t>(builtin::trailing_zeros(current_value))) >= frames)
                {
                    run->start_frame = run_found(reinterpret_cast<const uint8_t*>(current), length);
                    break;
                }

                if(frames <= 15)
                {
                    /*
                        Since we get here only if frames <= 15 (maximum amount of free frames in the middle)
                        and the inverted byte is not 0, means that the run here is completed.
                        So we don't really care if the length suddenly becomes huge (wrap around)
                        since we only care about the frames
                    */
                    const uint16_t inverted_value{shifts.space(~current_value)};
                    if(inverted_value != 0)
                    {
                        length = -builtin::trailing_zeros(inverted_value);
                        run->start_frame = run_found(reinterpret_cast<const uint8_t*>(current), length);
                        break;
                    }

                }

                length = static_cast<size_t>(builtin::leading_zeros(current_value));
            }
        }
        run->length = (current < end) ? frames : length;
        *start = current;
    }

    //IMPORTANT: Keep is sync with the contiguous_16_core_inline right above
    [[gnu::noinline]] [[gnu::regparm(3)]]
    void contiguous_16_core(allocation_run* const run, const size_t frames, const uint16_t* const end, const uint16_t** start) noexcept
    {
        const uint16_t* current{*start};
        size_t length{run->length};

        const array_of_shifts<uint16_t> shifts{frames};

        for(; current < end; ++current)
        {
            const uint16_t current_value{*current};

            if(current_value == 0x0000)
            {
                length += width_16;
                if(length >= frames)
                {
                    length -= width_16;
                    run->start_frame = run_found(reinterpret_cast<const uint8_t*>(current), length);
                    break;
                }
            }
            else if(current_value == 0xFFFF) length ^= length;
            else
            {
                if((length + static_cast<size_t>(builtin::trailing_zeros(current_value))) >= frames)
                {
                    run->start_frame = run_found(reinterpret_cast<const uint8_t*>(current), length);
                    break;
                }

                if(frames <= 15)
                {
                    /*
                        Since we get here only if frames <= 15 (maximum amount of free frames in the middle)
                        and the inverted byte is not 0, means that the run here is completed.
                        So we don't really care if the length suddenly becomes huge (wrap around)
                        since we only care about the frames
                    */
                    const uint16_t inverted_value{shifts.space(~current_value)};
                    if(inverted_value != 0)
                    {
                        length = -builtin::trailing_zeros(inverted_value);
                        run->start_frame = run_found(reinterpret_cast<const uint8_t*>(current), length);
                        break;
                    }

                }

                length = static_cast<size_t>(builtin::leading_zeros(current_value));
            }
        }
        run->length = (current < end) ? frames : length;
        *start = current;
    }

    constexpr size_t width_32{32};
    [[gnu::regparm(3)]] [[gnu::always_inline]]
    inline void contiguous_32_core_inline(allocation_run* const run, const size_t frames, const uint32_t* const end, const uint32_t** start) noexcept
    {
        const uint32_t* current{*start};
        size_t length{run->length};

        const array_of_shifts<uint32_t> shifts{frames};

        for(; current < end; ++current)
        {
            const uint32_t current_value{*current};

            if(current_value == 0x00000000)
            {
                length += width_32;
                if(length >= frames)
                {
                    length -= width_32;
                    run->start_frame = run_found(reinterpret_cast<const uint8_t*>(current), length);
                    break;
                }
            }
            else if(current_value == 0xFFFFFFFF) length ^= length;
            else
            {
                if((length + static_cast<size_t>(builtin::trailing_zeros(current_value))) >= frames)
                {
                    run->start_frame = run_found(reinterpret_cast<const uint8_t*>(current), length);
                    break;
                }

                if(frames <= 31)
                {
                    /*
                        Since we get here only if frames <= 31 (maximum amount of free frames in the middle)
                        and the inverted byte is not 0, means that the run here is completed.
                        So we don't really care if the length suddenly becomes huge (wrap around)
                        since we only care about the frames
                    */
                    const uint32_t inverted_value{shifts.space(~current_value)};
                    if(inverted_value != 0)
                    {
                        length = -builtin::trailing_zeros(inverted_value);
                        run->start_frame = run_found(reinterpret_cast<const uint8_t*>(current), length);
                        break;
                    }

                }

                length = static_cast<size_t>(builtin::leading_zeros(current_value));
            }
        }
        run->length = (current < end) ? frames : length;
        *start = current;
    }

    //IMPORTANT: Keep is sync with the contiguous_32_core_inline right above
    [[gnu::regparm(3)]] [[gnu::noinline]]
    void contiguous_32_core(allocation_run* const run, const size_t frames, const uint32_t* const end, const uint32_t** start) noexcept
    {
        const uint32_t* current{*start};
        size_t length{run->length};

        const array_of_shifts<uint32_t> shifts{frames};

        for(; current < end; ++current)
        {
            const uint32_t current_value{*current};

            if(current_value == 0x00000000)
            {
                length += width_32;
                if(length >= frames)
                {
                    length -= width_32;
                    run->start_frame = run_found(reinterpret_cast<const uint8_t*>(current), length);
                    break;
                }
            }
            else if(current_value == 0xFFFFFFFF) length ^= length;
            else
            {
                if((length + static_cast<size_t>(builtin::trailing_zeros(current_value))) >= frames)
                {
                    run->start_frame = run_found(reinterpret_cast<const uint8_t*>(current), length);
                    break;
                }

                if(frames <= 31)
                {
                    /*
                        Since we get here only if frames <= 31 (maximum amount of free frames in the middle)
                        and the inverted byte is not 0, means that the run here is completed.
                        So we don't really care if the length suddenly becomes huge (wrap around)
                        since we only care about the frames
                    */
                    const uint32_t inverted_value{shifts.space(~current_value)};
                    if(inverted_value != 0)
                    {
                        length = -builtin::trailing_zeros(inverted_value);
                        run->start_frame = run_found(reinterpret_cast<const uint8_t*>(current), length);
                        break;
                    }

                }

                length = static_cast<size_t>(builtin::leading_zeros(current_value));
            }
        }
        run->length = (current < end) ? frames : length;
        *start = current;
    }

    [[gnu::always_inline]] [[gnu::regparm(2)]]
    inline const void* get_best_aligned_address(const uintptr_t addr_1, const uintptr_t addr_2) noexcept
    {
        return reinterpret_cast<void*>((addr_1 <= addr_2) ? addr_1 : addr_2);
    }

    [[gnu::always_inline]]
    inline void sweep_32(const uint8_t* begin, const uint8_t* const end, const size_t frames, allocation_run* const run) noexcept
    {
        constexpr uintptr_t mask_2_byte{0x01};
        constexpr uintptr_t mask_4_byte{0x03};
        const uintptr_t unaligned_end{reinterpret_cast<uintptr_t>(end)};

        const uintptr_t aligned_end_2_address{unaligned_end & ~mask_2_byte};
        const void* aligned_end{get_best_aligned_address(((reinterpret_cast<uintptr_t>(begin) + mask_2_byte) & ~mask_2_byte), aligned_end_2_address)};
        contiguous_8_core_inline(run, frames, reinterpret_cast<const uint8_t*>(aligned_end), &begin);
        if(run->length >= frames) return;

        const uintptr_t aligned_end_4_address{unaligned_end & ~mask_4_byte};
        aligned_end = get_best_aligned_address(((reinterpret_cast<uintptr_t>(begin) + mask_4_byte) & ~mask_4_byte), aligned_end_4_address);
        contiguous_16_core_inline(run, frames, reinterpret_cast<const uint16_t*>(aligned_end), reinterpret_cast<const uint16_t**>(&begin));
        if(run->length >= frames) return;

        contiguous_32_core_inline(run, frames, reinterpret_cast<const uint32_t*>(aligned_end_4_address), reinterpret_cast<const uint32_t**>(&begin));
        if(run->length >= frames) return;

        // Fallback
        contiguous_16_core(run, frames, reinterpret_cast<const uint16_t*>(aligned_end_2_address), reinterpret_cast<const uint16_t**>(&begin));
        if(run->length >= frames) return;

        contiguous_8_core(run, frames, end, reinterpret_cast<const uint8_t**>(&begin));
    }

    [[gnu::regparm(2)]]
    void find_contiguous_frames_32(allocation_run* const run, const size_t frames) noexcept
    {
        sweep_32(g_bitmap.search_begin, g_bitmap.end, frames, run);
        if(run->length < frames)
        {
            run->length = 0;
            sweep_32(g_bitmap.start, g_bitmap.search_begin, frames, run);
        }
    }

    constexpr size_t width_128{128};
    [[gnu::target("sse2")]] [[gnu::always_inline]]
    inline void contiguous_sse2_core_inline(allocation_run* run, const size_t frames, const __m128i* const end, const __m128i** start) noexcept
    {
        size_t length{run->length};
        const __m128i* current{*start};
        const __m128i cmp{_mm_setzero_si128()};
        const __m128i all_ones{_mm_cmpeq_epi32(cmp, cmp)};

        for(; current < end; ++current)
        {
            const __m128i current_value{_mm_load_si128(current)};
            const __m128i cmp_result{_mm_cmpeq_epi32(current_value, cmp)};
            const uint16_t packed_result{static_cast<uint16_t>(_mm_movemask_epi8(cmp_result))};

            const __m128i all_ones_cmp_result{_mm_cmpeq_epi32(current_value, all_ones)};
            const uint16_t all_ones_packed{static_cast<uint16_t>(_mm_movemask_epi8(all_ones_cmp_result))};

            if(packed_result == 0xFFFF)
            {
                length += width_128;
                if(length >= frames)
                {
                    length -= width_128;
                    run->start_frame = run_found(reinterpret_cast<const uint8_t*>(current), length);
                    break;
                }
            }
            else if(all_ones_packed == 0xFFFF) length ^= length;
            else
            {
                const uint32_t* lane_start{reinterpret_cast<const uint32_t*>(current)};
                constexpr uint8_t end_pos{sizeof(__m128i) >> 2};
                const uint32_t* const lane_end{lane_start + end_pos};
                run->length = length;
                contiguous_32_core_inline(run, frames, lane_end, &lane_start);
                length = run->length;
                if(length >= frames) break;
            }
        }
        run->length = (current < end) ? frames : length;
        *start = current;
    }

    //IMPORTANT: Keep is sync with the contiguous_sse2_core_inline right above
    [[gnu::target("sse2")]] [[gnu::regparm(3)]] [[gnu::noinline]]
    void contiguous_sse2_core(allocation_run* run, const size_t frames, const __m128i* const end, const __m128i** start) noexcept
    {
        size_t length{run->length};
        const __m128i* current{*start};
        const __m128i cmp{_mm_setzero_si128()};
        const __m128i all_ones{_mm_cmpeq_epi32(cmp, cmp)};

        for(; current < end; ++current)
        {
            const __m128i current_value{_mm_load_si128(current)};
            const __m128i cmp_result{_mm_cmpeq_epi32(current_value, cmp)};
            const uint16_t packed_result{static_cast<uint16_t>(_mm_movemask_epi8(cmp_result))};

            const __m128i all_ones_cmp_result{_mm_cmpeq_epi32(current_value, all_ones)};
            const uint16_t all_ones_packed{static_cast<uint16_t>(_mm_movemask_epi8(all_ones_cmp_result))};

            if(packed_result == 0xFFFF)
            {
                length += width_128;
                if(length >= frames)
                {
                    length -= width_128;
                    run->start_frame = run_found(reinterpret_cast<const uint8_t*>(current), length);
                    break;
                }
            }
            else if(all_ones_packed == 0xFFFF) length ^= length;
            else
            {
                const uint32_t* lane_start{reinterpret_cast<const uint32_t*>(current)};
                constexpr uint8_t end_pos{sizeof(__m128i) >> 2};
                const uint32_t* const lane_end{lane_start + end_pos};
                run->length = length;
                contiguous_32_core_inline(run, frames, lane_end, &lane_start);
                length = run->length;
                if(length >= frames) break;
            }
        }
        run->length = (current < end) ? frames : length;
        *start = current;
    }

    [[gnu::target("sse2")]] [[gnu::always_inline]]
    inline void sweep_sse_2(const uint8_t* begin, const uint8_t* const end, const size_t frames, allocation_run* const run) noexcept
    {
        constexpr uintptr_t mask_2_byte{0x01};
        constexpr uintptr_t mask_4_byte{0x03};
        constexpr uintptr_t mask_16_byte{0x0F};
        const uintptr_t unaligned_end{reinterpret_cast<uintptr_t>(end)};

        const uintptr_t aligned_end_2_address{unaligned_end & ~mask_2_byte};
        const void* aligned_end{get_best_aligned_address(((reinterpret_cast<uintptr_t>(begin) + mask_2_byte) & ~mask_2_byte), aligned_end_2_address)};
        contiguous_8_core_inline(run, frames, reinterpret_cast<const uint8_t*>(aligned_end), &begin);
        if(run->length >= frames) return;

        const uintptr_t aligned_end_4_address{unaligned_end & ~mask_4_byte};
        aligned_end = get_best_aligned_address(((reinterpret_cast<uintptr_t>(begin) + mask_4_byte) & ~mask_4_byte), aligned_end_4_address);
        contiguous_16_core_inline(run, frames, reinterpret_cast<const uint16_t*>(aligned_end), reinterpret_cast<const uint16_t**>(&begin));
        if(run->length >= frames) return;

        const uintptr_t aligned_end_16_address{unaligned_end & ~mask_16_byte};
        aligned_end = get_best_aligned_address(((reinterpret_cast<uintptr_t>(begin) + mask_16_byte) & ~mask_16_byte), aligned_end_16_address);
        contiguous_32_core_inline(run, frames, reinterpret_cast<const uint32_t*>(aligned_end), reinterpret_cast<const uint32_t**>(&begin));
        if(run->length >= frames) return;

        contiguous_sse2_core_inline(run, frames, reinterpret_cast<const __m128i*>(aligned_end_16_address), reinterpret_cast<const __m128i**>(&begin));
        if(run->length >= frames) return;

        // Fallback
        contiguous_32_core(run, frames, reinterpret_cast<const uint32_t*>(aligned_end_4_address), reinterpret_cast<const uint32_t**>(&begin));
        if(run->length >= frames) return;

        contiguous_16_core(run, frames, reinterpret_cast<const uint16_t*>(aligned_end_2_address), reinterpret_cast<const uint16_t**>(&begin));
        if(run->length >= frames) return;

        contiguous_8_core(run, frames, end, reinterpret_cast<const uint8_t**>(&begin));
    }


    [[gnu::target("sse2")]] [[gnu::regparm(2)]]
    void find_contiguous_frames_sse2(allocation_run* const run, const size_t frames) noexcept
    {
        sweep_sse_2(g_bitmap.search_begin, g_bitmap.end, frames, run);
        if(run->length < frames)
        {
            run->length = 0;
            sweep_sse_2(g_bitmap.start, g_bitmap.search_begin, frames, run);
        }
    }

    constexpr size_t width_256{256};
    [[gnu::target("avx2")]] [[gnu::always_inline]]
    inline void contiguous_avx2_core_inline(allocation_run* run, const size_t frames, const __m256i* const end, const __m256i** start) noexcept
    {
        size_t length{run->length};

        const __m256i* current{*start};
        const __m256i cmp{_mm256_setzero_si256()};
        const __m256i all_ones{_mm256_cmpeq_epi32(cmp, cmp)};

        for(; current < end; ++current)
        {
            const __m256i current_value{_mm256_load_si256(current)};
            const __m256i cmp_result{_mm256_cmpeq_epi32(current_value, cmp)};
            const uint32_t packed_result{static_cast<uint32_t>(_mm256_movemask_epi8(cmp_result))};

            const __m256i all_ones_cmp_result{_mm256_cmpeq_epi8(current_value, all_ones)};
            const uint32_t all_ones_packed{static_cast<uint32_t>(_mm256_movemask_epi8(all_ones_cmp_result))};

            if(packed_result == 0xFFFFFFFF)
            {
                length += width_256;
                if(length >= frames)
                {
                    length -= width_256;
                    run->start_frame = run_found(reinterpret_cast<const uint8_t*>(current), length);
                    break;
                }
            }
            else if(all_ones_packed == 0xFFFFFFFF) length ^= length;
            else
            {
                const __m128i* lane_start{reinterpret_cast<const __m128i*>(current)};
                constexpr uint8_t end_pos{sizeof(__m256i) >> 4};
                const __m128i* lane_end{lane_start + end_pos};
                run->length = length;
                contiguous_sse2_core_inline(run, frames, lane_end, &lane_start);
                length = run->length;
                if(length >= frames) break;
            }
        }
        run->length = (current < end) ? frames : length;
        *start = current;
    }

    [[gnu::target("avx2")]] [[gnu::always_inline]]
    inline void sweep_avx_2(const uint8_t* begin, const uint8_t* const end, const size_t frames, allocation_run* const run) noexcept
    {
        constexpr uintptr_t mask_2_byte{0x01};
        constexpr uintptr_t mask_4_byte{0x03};
        constexpr uintptr_t mask_16_byte{0x0F};
        constexpr uintptr_t mask_32_byte{0x1F};
        const uintptr_t unaligned_end{reinterpret_cast<uintptr_t>(end)};

        const uintptr_t aligned_end_2_address{unaligned_end & ~mask_2_byte};
        const void* aligned_end{get_best_aligned_address(((reinterpret_cast<uintptr_t>(begin) + mask_2_byte) & ~mask_2_byte), aligned_end_2_address)};
        contiguous_8_core_inline(run, frames, reinterpret_cast<const uint8_t*>(aligned_end), &begin);
        if(run->length >= frames) return;

        const uintptr_t aligned_end_4_address{unaligned_end & ~mask_4_byte};
        aligned_end = get_best_aligned_address(((reinterpret_cast<uintptr_t>(begin) + mask_4_byte) & ~mask_4_byte), aligned_end_4_address);
        contiguous_16_core_inline(run, frames, reinterpret_cast<const uint16_t*>(aligned_end), reinterpret_cast<const uint16_t**>(&begin));
        if(run->length >= frames) return;

        const uintptr_t aligned_end_16_address{unaligned_end & ~mask_16_byte};
        aligned_end = get_best_aligned_address(((reinterpret_cast<uintptr_t>(begin) + mask_16_byte) & ~mask_16_byte), aligned_end_16_address);
        contiguous_32_core_inline(run, frames, reinterpret_cast<const uint32_t*>(aligned_end), reinterpret_cast<const uint32_t**>(&begin));
        if(run->length >= frames) return;

        const uintptr_t aligned_end_32_address{unaligned_end & ~mask_32_byte};
        aligned_end = get_best_aligned_address(((reinterpret_cast<uintptr_t>(begin) + mask_32_byte) & ~mask_32_byte), aligned_end_32_address);
        contiguous_sse2_core_inline(run, frames, reinterpret_cast<const __m128i*>(aligned_end), reinterpret_cast<const __m128i**>(&begin));
        if(run->length >= frames) return;

        contiguous_avx2_core_inline(run, frames, reinterpret_cast<const __m256i*>(aligned_end_32_address), reinterpret_cast<const __m256i**>(&begin));
        if(run->length >= frames) return;

        // Fallback
        contiguous_sse2_core(run, frames, reinterpret_cast<const __m128i*>(aligned_end_16_address), reinterpret_cast<const __m128i**>(&begin));
        if(run->length >= frames) return;

        contiguous_32_core(run, frames, reinterpret_cast<const uint32_t*>(aligned_end_4_address), reinterpret_cast<const uint32_t**>(&begin));
        if(run->length >= frames) return;

        contiguous_16_core(run, frames, reinterpret_cast<const uint16_t*>(aligned_end_2_address), reinterpret_cast<const uint16_t**>(&begin));
        if(run->length >= frames) return;

        contiguous_8_core(run, frames, end, reinterpret_cast<const uint8_t**>(&begin));
    }

    [[gnu::target("avx2")]] [[gnu::regparm(2)]]
    void find_contiguous_frames_avx2(allocation_run* const run, const size_t frames) noexcept
    {
        sweep_avx_2(g_bitmap.search_begin, g_bitmap.end, frames, run);
        if(run->length < frames)
        {
            run->length = 0;
            sweep_avx_2(g_bitmap.start, g_bitmap.search_begin, frames, run);
        }
    }

    using simd_alloc_methods = void(*)(allocation_run* const, const size_t) noexcept [[gnu::regparm(2)]];

    constexpr uint8_t simd_methods_size{3};
    struct simd_alloc_lut
    {
        simd_alloc_methods entries[simd_methods_size];

        constexpr simd_alloc_lut() noexcept: entries{}
        {
            entries[gpr_flag] = find_contiguous_frames_32;
            entries[simd_flag] = find_contiguous_frames_sse2;
            entries[avx2_flag] = find_contiguous_frames_avx2;
        }

        simd_alloc_methods operator[](const size_t index) const noexcept
        {
            return entries[index];
        }
    };

    constexpr simd_alloc_lut simd_lut{};

// Peeling methods for bulk setting frames as used
    constexpr uint8_t mask_2_byte{0x01};
    constexpr uint8_t mask_4_byte{0x03};
    constexpr uint8_t mask_16_byte{0x0F};
    constexpr uint8_t mask_32_byte{0x1F};

    [[gnu::regparm(2)]]
    void set_frames_used_32(uint8_t* start, const uint8_t* const end) noexcept
    {
        const uintptr_t unaligbed_end{reinterpret_cast<uintptr_t>(end)};

        const uintptr_t aligned_end_2_byte_address{(reinterpret_cast<uintptr_t>(unaligbed_end) & ~mask_2_byte)};
        const void* temp_end{get_best_aligned_address(((reinterpret_cast<uintptr_t>(start) + mask_2_byte) & ~mask_2_byte), aligned_end_2_byte_address)};
        set_gpr_inline<uint8_t, set_bits::all_ones>(&start, reinterpret_cast<const uint8_t*>(temp_end));

        const uintptr_t aligned_end_4_byte_address{(unaligbed_end & ~mask_4_byte)};
        temp_end = get_best_aligned_address(((reinterpret_cast<uintptr_t>(start) + mask_4_byte) & ~mask_4_byte), aligned_end_4_byte_address);
        set_gpr_inline<uint16_t, set_bits::all_ones>(reinterpret_cast<uint16_t**>(&start), reinterpret_cast<const uint16_t*>(temp_end));

        set_gpr_inline<uint32_t, set_bits::all_ones>(reinterpret_cast<uint32_t**>(&start), reinterpret_cast<const uint32_t*>(temp_end));

        // Fallback
        set_gpr<uint16_t, set_bits::all_ones>(reinterpret_cast<uint16_t**>(&start), reinterpret_cast<const uint16_t*>(aligned_end_2_byte_address));

        set_gpr<uint8_t, set_bits::all_ones>(&start, end);
    }

    [[gnu::target("sse2")]] [[gnu::regparm(2)]]
    void set_frames_used_sse2(uint8_t* start, const uint8_t* const end) noexcept
    {
        const uintptr_t unaligbed_end{reinterpret_cast<uintptr_t>(end)};

        const uintptr_t aligned_end_2_byte_address{(unaligbed_end & ~mask_2_byte)};
        const void* temp_end{get_best_aligned_address(((reinterpret_cast<uintptr_t>(start) + mask_2_byte) & ~mask_2_byte), aligned_end_2_byte_address)};
        set_gpr_inline<uint8_t, set_bits::all_ones>(&start, reinterpret_cast<const uint8_t*>(temp_end));

        const uintptr_t aligned_end_4_byte_address{(unaligbed_end & ~mask_4_byte)};
        temp_end = get_best_aligned_address(((reinterpret_cast<uintptr_t>(start) + mask_4_byte) & ~mask_4_byte), aligned_end_4_byte_address);
        set_gpr_inline<uint16_t, set_bits::all_ones>(reinterpret_cast<uint16_t**>(&start), reinterpret_cast<const uint16_t*>(temp_end));

        const uintptr_t aligned_end_16_byte_address{(unaligbed_end & ~mask_16_byte)};
        temp_end = get_best_aligned_address(((reinterpret_cast<uintptr_t>(start) + mask_16_byte) & ~mask_16_byte), aligned_end_16_byte_address);
        set_gpr_inline<uint32_t, set_bits::all_ones>(reinterpret_cast<uint32_t**>(&start), reinterpret_cast<const uint32_t*>(temp_end));

        set_sse2_inline<set_bits::all_ones>(reinterpret_cast<__m128i**>(&start), reinterpret_cast<const __m128i*>(aligned_end_16_byte_address));

        // Fallback
        set_gpr<uint32_t, set_bits::all_ones>(reinterpret_cast<uint32_t**>(&start), reinterpret_cast<const uint32_t*>(aligned_end_4_byte_address));
        set_gpr<uint16_t, set_bits::all_ones>(reinterpret_cast<uint16_t**>(&start), reinterpret_cast<const uint16_t*>(aligned_end_2_byte_address));
        set_gpr<uint8_t, set_bits::all_ones>(&start, end);
    }

    [[gnu::target("avx2")]] [[gnu::regparm(2)]]
    void set_frames_used_avx2(uint8_t* start, const uint8_t* const end) noexcept
    {
        const uintptr_t unaligbed_end{reinterpret_cast<uintptr_t>(end)};

        const uintptr_t aligned_end_2_byte_address{(unaligbed_end & ~mask_2_byte)};
        const void* temp_end{get_best_aligned_address(((reinterpret_cast<uintptr_t>(start) + mask_2_byte) & ~mask_2_byte), aligned_end_2_byte_address)};
        set_gpr_inline<uint8_t, set_bits::all_ones>(&start, reinterpret_cast<const uint8_t*>(temp_end));

        const uintptr_t aligned_end_4_byte_address{(unaligbed_end & ~mask_4_byte)};
        temp_end = get_best_aligned_address(((reinterpret_cast<uintptr_t>(start) + mask_4_byte) & ~mask_4_byte), aligned_end_4_byte_address);
        set_gpr_inline<uint16_t, set_bits::all_ones>(reinterpret_cast<uint16_t**>(&start), reinterpret_cast<const uint16_t*>(temp_end));

        const uintptr_t aligned_end_16_byte_address{(unaligbed_end & ~mask_16_byte)};
        temp_end = get_best_aligned_address(((reinterpret_cast<uintptr_t>(start) + mask_16_byte) & ~mask_16_byte), aligned_end_16_byte_address);
        set_gpr_inline<uint32_t, set_bits::all_ones>(reinterpret_cast<uint32_t**>(&start), reinterpret_cast<const uint32_t*>(temp_end));

        const uintptr_t aligned_end_32_byte_address{(unaligbed_end & ~mask_32_byte)};
        temp_end = get_best_aligned_address(((reinterpret_cast<uintptr_t>(start) + mask_32_byte) & ~mask_32_byte), aligned_end_32_byte_address);
        set_sse2_inline<set_bits::all_ones>(reinterpret_cast<__m128i**>(&start), reinterpret_cast<const __m128i*>(temp_end));

        set_avx2_inline<set_bits::all_ones>(reinterpret_cast<__m256i**>(&start), reinterpret_cast<const __m256i*>(aligned_end_32_byte_address));

        // Fallback
        set_sse2<set_bits::all_ones>(reinterpret_cast<__m128i**>(&start), reinterpret_cast<const __m128i*>(aligned_end_16_byte_address));
        set_gpr<uint32_t, set_bits::all_ones>(reinterpret_cast<uint32_t**>(&start), reinterpret_cast<const uint32_t*>(aligned_end_4_byte_address));
        set_gpr<uint16_t, set_bits::all_ones>(reinterpret_cast<uint16_t**>(&start), reinterpret_cast<const uint16_t*>(aligned_end_2_byte_address));
        set_gpr<uint8_t, set_bits::all_ones>(&start, end);
    }

// Peeling methods for bulk setting frames as free

    [[gnu::regparm(2)]]
    void set_frames_free_32(uint8_t* start, const uint8_t* const end) noexcept
    {
        constexpr uint8_t mask_2_byte{0x01};
        constexpr uint8_t mask_4_byte{0x03};

        const uintptr_t unaligbed_end{reinterpret_cast<uintptr_t>(end)};

        const uintptr_t aligned_end_2_byte_address{(reinterpret_cast<uintptr_t>(unaligbed_end) & ~mask_2_byte)};
        const void* temp_end{get_best_aligned_address(((reinterpret_cast<uintptr_t>(start) + mask_2_byte) & ~mask_2_byte), aligned_end_2_byte_address)};
        set_gpr_inline<uint8_t, set_bits::all_zeros>(&start, reinterpret_cast<const uint8_t*>(temp_end));

        const uintptr_t aligned_end_4_byte_address{(unaligbed_end & ~mask_4_byte)};
        temp_end = get_best_aligned_address(((reinterpret_cast<uintptr_t>(start) + mask_4_byte) & ~mask_4_byte), aligned_end_4_byte_address);
        set_gpr_inline<uint16_t, set_bits::all_zeros>(reinterpret_cast<uint16_t**>(&start), reinterpret_cast<const uint16_t*>(temp_end));

        set_gpr_inline<uint32_t, set_bits::all_zeros>(reinterpret_cast<uint32_t**>(&start), reinterpret_cast<const uint32_t*>(temp_end));

        // Fallback
        set_gpr<uint16_t, set_bits::all_zeros>(reinterpret_cast<uint16_t**>(&start), reinterpret_cast<const uint16_t*>(aligned_end_2_byte_address));

        set_gpr<uint8_t, set_bits::all_zeros>(&start, end);
    }

    [[gnu::target("sse2")]] [[gnu::regparm(2)]]
    void set_frames_free_sse2(uint8_t* start, const uint8_t* const end) noexcept
    {
        constexpr uint8_t mask_2_byte{0x01};
        constexpr uint8_t mask_4_byte{0x03};
        constexpr uint8_t mask_16_byte{0x0F};

        const uintptr_t unaligbed_end{reinterpret_cast<uintptr_t>(end)};

        const uintptr_t aligned_end_2_byte_address{(unaligbed_end & ~mask_2_byte)};
        const void* temp_end{get_best_aligned_address(((reinterpret_cast<uintptr_t>(start) + mask_2_byte) & ~mask_2_byte), aligned_end_2_byte_address)};
        set_gpr_inline<uint8_t, set_bits::all_zeros>(&start, reinterpret_cast<const uint8_t*>(temp_end));

        const uintptr_t aligned_end_4_byte_address{(unaligbed_end & ~mask_4_byte)};
        temp_end = get_best_aligned_address(((reinterpret_cast<uintptr_t>(start) + mask_4_byte) & ~mask_4_byte), aligned_end_4_byte_address);
        set_gpr_inline<uint16_t, set_bits::all_zeros>(reinterpret_cast<uint16_t**>(&start), reinterpret_cast<const uint16_t*>(temp_end));

        const uintptr_t aligned_end_16_byte_address{(unaligbed_end & ~mask_16_byte)};
        temp_end = get_best_aligned_address(((reinterpret_cast<uintptr_t>(start) + mask_16_byte) & ~mask_16_byte), aligned_end_16_byte_address);
        set_gpr_inline<uint32_t, set_bits::all_zeros>(reinterpret_cast<uint32_t**>(&start), reinterpret_cast<const uint32_t*>(temp_end));

        set_sse2_inline<set_bits::all_zeros>(reinterpret_cast<__m128i**>(&start), reinterpret_cast<const __m128i*>(aligned_end_16_byte_address));

        // Fallback
        set_gpr<uint32_t, set_bits::all_zeros>(reinterpret_cast<uint32_t**>(&start), reinterpret_cast<const uint32_t*>(aligned_end_4_byte_address));
        set_gpr<uint16_t, set_bits::all_zeros>(reinterpret_cast<uint16_t**>(&start), reinterpret_cast<const uint16_t*>(aligned_end_2_byte_address));
        set_gpr<uint8_t, set_bits::all_zeros>(&start, end);
    }

    [[gnu::target("avx2")]] [[gnu::regparm(2)]]
    void set_frames_free_avx2(uint8_t* start, const uint8_t* const end) noexcept
    {
        const uintptr_t unaligbed_end{reinterpret_cast<uintptr_t>(end)};

        const uintptr_t aligned_end_2_byte_address{(unaligbed_end & ~mask_2_byte)};
        const void* temp_end{get_best_aligned_address(((reinterpret_cast<uintptr_t>(start) + mask_2_byte) & ~mask_2_byte), aligned_end_2_byte_address)};
        set_gpr_inline<uint8_t, set_bits::all_zeros>(&start, reinterpret_cast<const uint8_t*>(temp_end));

        const uintptr_t aligned_end_4_byte_address{(unaligbed_end & ~mask_4_byte)};
        temp_end = get_best_aligned_address(((reinterpret_cast<uintptr_t>(start) + mask_4_byte) & ~mask_4_byte), aligned_end_4_byte_address);
        set_gpr_inline<uint16_t, set_bits::all_zeros>(reinterpret_cast<uint16_t**>(&start), reinterpret_cast<const uint16_t*>(temp_end));

        const uintptr_t aligned_end_16_byte_address{(unaligbed_end & ~mask_16_byte)};
        temp_end = get_best_aligned_address(((reinterpret_cast<uintptr_t>(start) + mask_16_byte) & ~mask_16_byte), aligned_end_16_byte_address);
        set_gpr_inline<uint32_t, set_bits::all_zeros>(reinterpret_cast<uint32_t**>(&start), reinterpret_cast<const uint32_t*>(temp_end));

        const uintptr_t aligned_end_32_byte_address{(unaligbed_end & ~mask_32_byte)};
        temp_end = get_best_aligned_address(((reinterpret_cast<uintptr_t>(start) + mask_32_byte) & ~mask_32_byte), aligned_end_32_byte_address);
        set_sse2_inline<set_bits::all_zeros>(reinterpret_cast<__m128i**>(&start), reinterpret_cast<const __m128i*>(temp_end));

        set_avx2_inline<set_bits::all_zeros>(reinterpret_cast<__m256i**>(&start), reinterpret_cast<const __m256i*>(aligned_end_32_byte_address));

        // Fallback
        set_sse2<set_bits::all_zeros>(reinterpret_cast<__m128i**>(&start), reinterpret_cast<const __m128i*>(aligned_end_16_byte_address));
        set_gpr<uint32_t, set_bits::all_zeros>(reinterpret_cast<uint32_t**>(&start), reinterpret_cast<const uint32_t*>(aligned_end_4_byte_address));
        set_gpr<uint16_t, set_bits::all_zeros>(reinterpret_cast<uint16_t**>(&start), reinterpret_cast<const uint16_t*>(aligned_end_2_byte_address));
        set_gpr<uint8_t, set_bits::all_zeros>(&start, end);
    }

    using simd_set_methods = void(*)(uint8_t* start, const uint8_t* const end) noexcept [[gnu::regparm(2)]];
    constexpr uint8_t set_methods_size{3};
    template<::set_bits Set>
    struct simd_set_lut
    {
        simd_set_methods entries[set_methods_size];

        constexpr simd_set_lut(): entries{}
        {
            if constexpr(Set == set_bits::all_ones)
            {
                entries[gpr_flag] = set_frames_used_32;
                entries[simd_flag] = set_frames_used_sse2;
                entries[avx2_flag] = set_frames_used_avx2;
            }
            else
            {
                entries[gpr_flag] = set_frames_free_32;
                entries[simd_flag] = set_frames_free_sse2;
                entries[avx2_flag] = set_frames_free_avx2;
            }
        }

        [[gnu::always_inline]]
        constexpr simd_set_methods operator[](const size_t index) const noexcept
        {
            return entries[index];
        }
    };

    constexpr simd_set_lut<set_bits::all_ones> set_range_used{};
    constexpr simd_set_lut<set_bits::all_zeros> set_range_free{};

    [[gnu::always_inline]]
    inline const uint8_t* find_free_byte(const uint8_t* begin, const uint8_t* const end) noexcept
    {
        for(; begin < end; ++begin)
        {
            if(*begin != 0xFF) return begin;
        }
        return nullptr;
    }

    // Precondition start < end, must be guarantied by caller
    [[gnu::regparm(2)]]
    void free_frame_range(const size_t start_frame, const size_t end_frame) noexcept
    {
        g_used_frames -= (end_frame - start_frame);
        const size_t byte_start{bitmap_index(start_frame)};
        const size_t inc_end_frame{end_frame - 1};
        const size_t byte_end{bitmap_index(inc_end_frame)};
        if(byte_start == byte_end)
        {
            const uint8_t mask{static_cast<uint8_t>((0xFF >> (byte_size - bit_position(start_frame))) | (0xFF << (bit_position(inc_end_frame) + 1)))};
            g_bitmap.start[byte_end] &= mask;
            return;
        }
        uint8_t* start{&g_bitmap.start[byte_start]};
        uint8_t* end{&g_bitmap.start[byte_end]};
        *start &= static_cast<uint8_t>(0xFF >> (byte_size - bit_position(start_frame)));
        set_range_free[cpu::features::get()](start + 1, end);
        *end &= static_cast<uint8_t>(0xFF << (bit_position(inc_end_frame) + 1));
    }

    // Precondition: start < end
    [[gnu::regparm(2)]]
    bool is_frame_range_used(const size_t start_frame, const size_t end_frame) noexcept
    {
        const size_t start_byte{bitmap_index(start_frame)};
        const size_t inc_end_frame{end_frame - 1};
        const size_t end_byte{bitmap_index(inc_end_frame)};
        if(start_byte  == end_byte)
        {
            const uint8_t mask{static_cast<uint8_t>((0xFF << bit_position(start_frame)) & (0xFF >> (bit_max_pos - bit_position(inc_end_frame))))};
            return (g_bitmap.start[start_byte] & mask) == mask;
        }

        const uint8_t front_mask{static_cast<uint8_t>(0xFF << bit_position(start_frame))};
        if((g_bitmap.start[start_byte] & front_mask) != front_mask) return false;

        const uint8_t* const end{&g_bitmap.start[end_byte]};
        if(find_free_byte(&g_bitmap.start[start_byte + 1], end)) return false;

        const uint8_t end_mask{static_cast<uint8_t>(0xFF >> (bit_max_pos - bit_position(inc_end_frame)))};
        return (*end & end_mask) == end_mask;
    }

    struct reserved_vector
    {
        size_t base;
        size_t length;
    };

    constexpr size_t reserved_vector_size{2};
    constexpr size_t total_size_m1{(sizeof(reserved_vector) * reserved_vector_size) - 1};
    constexpr size_t align_at(power::highest_of_2(total_size_m1) << 1);
    alignas(align_at) reserved_vector g_reserved[reserved_vector_size];

    constexpr size_t cache_line_size{64};
    static_assert(align_at <= cache_line_size, "g_reserved must fit in one cache line");
}

namespace kernel::memory
{
    size_t pmm_total_frames() noexcept { return g_total_frames; }
    size_t pmm_used_frames() noexcept { return g_used_frames; }
    size_t pmm_free_frames() noexcept { return g_total_frames - g_used_frames; }

    [[gnu::regparm(3)]]
    void pmm_initialize(const e820_memory_map* map, const uintptr_t kernel_start, const uintptr_t kernel_end) noexcept
    {
        const e820_entry* const entries_end{map->entries + map->count};
        {
            uint64_t highest_address{0};
            for(const e820_entry* entry{map->entries}; entry < entries_end; ++entry)
            {
                if(entry->type == e820_memory_type::usable)
                {
                    const uint64_t current{entry->base + entry->length};
                    highest_address = cmp::max(highest_address, current);
                }
            }

            // accessable_frames == all frames including the frame 0
            constexpr uintptr_t accessable_frames{(UINTPTR_MAX >> frame_shift) + 1};
            g_total_frames = static_cast<size_t>(cmp::min((highest_address >> frame_shift), static_cast<uint64_t>(accessable_frames)));
        }

        g_bitmap.start = reinterpret_cast<uint8_t*>(kernel_end);
        g_bitmap.end = g_bitmap.start + bitmap_index(g_total_frames + 7);
        g_bitmap.search_begin = g_bitmap.start;

        // Set bit of the bitmap to 1 (used)
        set_range_used[cpu::features::get()](g_bitmap.start, g_bitmap.end);
        g_used_frames = g_total_frames;

        // g_reserved[0].base is 0, because .init_bss(kernel_entry.S), already assigns 0
        g_reserved[0].length = 1;
        constexpr size_t frame_size_m1{frame_size - 1};
        const size_t kernel_start_index{frame_index(kernel_start)};
        const size_t kernel_end_index{frame_index((reinterpret_cast<uintptr_t>(g_bitmap.end) + frame_size_m1))};
        g_reserved[1].base = kernel_start_index;
        g_reserved[1].length = kernel_end_index - kernel_start_index;

        const uint64_t promoted_total_frames{static_cast<uint64_t>(g_total_frames)};
        for(const e820_entry* entry{map->entries}; entry < entries_end; ++entry)
        {
            if(entry->type == e820_memory_type::usable)
            {
                const uint64_t base{entry->base};
                const uint64_t start_frame{cmp::min(((base + frame_size_m1) >> frame_shift), promoted_total_frames)};
                const uint64_t end_frame{cmp::min(((base + entry->length) >> frame_shift), promoted_total_frames)};

                if(start_frame < end_frame)
                {
                    size_t runner{static_cast<size_t>(start_frame)};
                    const size_t u_end{static_cast<size_t>(end_frame)};
                    for(size_t i{0}; i < reserved_vector_size; ++i)
                    {
                        const size_t reserved_start{g_reserved[i].base};
                        const size_t piece_end{cmp::min(reserved_start, u_end)};
                        if(runner < piece_end)
                        {
                            free_frame_range(runner, piece_end);
                        }
                        runner = cmp::max(runner, reserved_start + g_reserved[i].length);
                    }

                    if(runner < u_end) free_frame_range(runner, u_end);
                }
            }
        }
    }

    void* pmm_allocate_frame() noexcept
    {
        const uint8_t* hint{g_bitmap.search_begin};
        const uint8_t* byte_ptr{find_free_byte(hint, g_bitmap.end)};
        if(!byte_ptr)
        {
            byte_ptr = find_free_byte(g_bitmap.start, hint);
            if(!byte_ptr) return nullptr;
        }

        uint8_t value{*byte_ptr};
        const uint8_t bit_index{builtin::trailing_zeros(static_cast<uint8_t>(~(value)))};

        // byte_ptr always points inside g_bitmap, whose storage is writable.
        // It is const only because search_begin is declared const, so casting it away is safe.
        value = set_frame_used(const_cast<uint8_t*>(byte_ptr), value, bit_index);
        g_bitmap.search_begin = byte_ptr + (value == 0xFF);
        const size_t frame_pos{static_cast<size_t>((byte_ptr - g_bitmap.start) << bits_per_byte_shift)};
        return reinterpret_cast<void*>(frame_address(frame_pos + bit_index));
    }

    [[gnu::regparm(1)]]
    pmm_result pmm_free_frame(const void* address) noexcept
    {
        const size_t index{frame_index(reinterpret_cast<uintptr_t>(address))};

        if(index >= g_total_frames) return pmm_result::out_of_range;

        static_assert(reserved_vector_size == 2, "pmm_free_frame: overlap check is unrolled for 2 reserved regions, add a check for each new region");
        bool on_reserved{(index - g_reserved[0].base < g_reserved[0].length)};
        on_reserved |= (index - g_reserved[1].base < g_reserved[1].length);
        if(on_reserved) return pmm_result::reserved;

        const bit_n_byte bitmap_frame_pos{get_bit_n_byte(index)};
        uint8_t* byte_ptr{g_bitmap.start + bitmap_frame_pos.byte_index};

        if(!is_frame_used(byte_ptr, bitmap_frame_pos.bit_index)) return pmm_result::failed;
        set_frame_free(byte_ptr, bitmap_frame_pos.bit_index);

        const uintptr_t addr{reinterpret_cast<uintptr_t>(g_bitmap.start + bitmap_frame_pos.byte_index)};
        const uintptr_t sb_hint{reinterpret_cast<uintptr_t>(g_bitmap.search_begin)};
        const uintptr_t mask{static_cast<uintptr_t>(-(addr < sb_hint))};
        g_bitmap.search_begin = reinterpret_cast<const uint8_t*>((addr & mask) | (sb_hint & ~mask));
        return pmm_result::success;
    }

    [[gnu::regparm(1)]]
    void* pmm_allocate_contiguous_frames(const size_t frames) noexcept
    {
        if(frames == 0) return nullptr;

        allocation_run run{};
        simd_lut.entries[cpu::features::get()](&run, frames);

        if(run.length < frames) return nullptr;

        const size_t byte_start{bitmap_index(run.start_frame)};
        const size_t inc_end_frame{run.start_frame + frames - 1};
        const size_t byte_end{bitmap_index(inc_end_frame)};
        uint8_t* const end{&g_bitmap.start[byte_end]};
        uint8_t value{*end};
        if(byte_start == byte_end)
        {
            const uint8_t front_mask{static_cast<uint8_t>(0xFF << bit_position(run.start_frame))};
            const uint8_t end_mask{static_cast<uint8_t>(0xFF >> (bit_max_pos - bit_position(inc_end_frame)))};
            const uint8_t mask{static_cast<uint8_t>(front_mask & end_mask)};
            value |= mask;
        }
        else
        {
            uint8_t* start{&g_bitmap.start[byte_start]};
            const uint8_t front_mask{static_cast<uint8_t>(0xFF << bit_position(run.start_frame))};
            *start |= front_mask;

            set_range_used[cpu::features::get()](start + 1, end);
            const uint8_t end_mask{static_cast<uint8_t>(0xFF >> (bit_max_pos - bit_position(inc_end_frame)))};
            value |= end_mask;
        }

        *end = value;
        g_used_frames += frames;
        g_bitmap.search_begin = end + (value == 0xFF);
        return reinterpret_cast<void*>(frame_address(run.start_frame));
    }

    [[gnu::regparm(2)]]
    pmm_result pmm_free_contiguous_frames(const void* address, const size_t frames) noexcept
    {
        if(frames == 0) return pmm_result::zero_frames;

        const size_t index{frame_index(reinterpret_cast<uintptr_t>(address))};
        const size_t total_frames_cpy{g_total_frames};
        if((index >= total_frames_cpy) | (frames > (total_frames_cpy - index))) return pmm_result::out_of_range;

        static_assert(reserved_vector_size == 2, "pmm_free_contiguous_frames: overlap check is unrolled for 2 reserved regions, add a check for each new region");

        const size_t r1_base{g_reserved[0].base};
        bool on_reserved{(index - r1_base) < g_reserved[0].length};
        on_reserved |= ((r1_base - index) < frames);

        const size_t r2_base{g_reserved[1].base};
        on_reserved |= ((index - r2_base) < g_reserved[1].length);
        on_reserved |= ((r2_base - index) < frames);
        if(on_reserved) return pmm_result::reserved;

        const size_t excluded_end_frame{index + frames};
        if(!is_frame_range_used(index, excluded_end_frame)) return pmm_result::failed;
        free_frame_range(index, excluded_end_frame);

        const uintptr_t search_candidate{reinterpret_cast<uintptr_t>(&g_bitmap.start[index >> bits_per_byte_shift])};
        const uintptr_t sb_hint{reinterpret_cast<uintptr_t>(g_bitmap.search_begin)};
        const uintptr_t mask{static_cast<uintptr_t>(-(search_candidate < sb_hint))};
        g_bitmap.search_begin = reinterpret_cast<const uint8_t*>((search_candidate & mask) | (sb_hint & ~mask));
        return pmm_result::success;
    }

    namespace test
    {
        // Changes bitmap values without restoring them
        void allocate_8_frames() noexcept
        {
            // *g_bitmap.start = 0x0F;
            // g_bitmap.start[1] = 0xF0;
            // const uint8_t* curr{g_bitmap.start};

            // allocation_run run{};
            // constexpr size_t frames{8};
            // contiguous_8_core(&run, frames, (curr + 2), &curr);
            // terminal::output out{};

            // if(run.length >= frames) out << "Found\n";
            // else out << "Not Found\n";

            // const bit_n_byte start{get_bit_n_byte(run.start_frame)};
            // const bit_n_byte end{get_bit_n_byte(run.start_frame + frames - 1)};
            // out << "Frames: " << frames
            // << "\nLength: " << run.length
            // << "\nStart value: " << terminal::hex << *g_bitmap.start << terminal::dec
            // << "\nByte index: " << start.byte_index
            // << "\nBit index: " << start.bit_index;

            // out << "\n\nEnd value: " << terminal::hex << g_bitmap.start[1] << terminal::dec
            // << "\nByte end: " << end.byte_index
            // << "\nBit end: " << end.bit_index
            // << "\nCurrent Finished: " << static_cast<size_t>(curr - g_bitmap.start);
        }
    }
}
