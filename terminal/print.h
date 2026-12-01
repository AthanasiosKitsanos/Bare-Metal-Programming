#pragma once

#include "internals/format_parse.h"
#include "tools/types.h"
#include "cpu/interrupt_guard.h"
#include "tools/sequence.h"
#include "terminal/output.h"

namespace terminal
{
    template<tools::fixed_string Fmt, typename... Args>
    [[REGPARM(3)]]
    void print(Args... values) noexcept
    {
        using tkn_collection = format_parser::valid_token_collection<Fmt>;
        constexpr size_t total_args{sizeof...(Args)};
        static_assert(tkn_collection::total_arguments == total_args, "number of placeholders does not match the amount of arguments given");
        cpu::interrupt_guard guard{};

        vga_state_packed state_snapshot{output::read_vga_state()};

        [&]<size_t... I>(sequence::index_list<I...>)
        {
            auto step = [&]<size_t T>(sequence::index_list<T>)
            {
                constexpr format_parser::token t{tkn_collection{}[T]};
                if constexpr(t.o_type == format_parser::output_type::plain_text)
                {
                    if constexpr(t.length > 1)
                    {
                        state_snapshot = output::write_text(state_snapshot, Fmt.data + t.base, t.length);
                    }
                    else
                    {
                        state_snapshot = output::write_single_character(state_snapshot, Fmt.data[t.base]);
                    }

                }
                else if constexpr(t.o_type == format_parser::output_type::special_character)
                {
                    constexpr char c{Fmt.data[t.base]};
                    if constexpr(c == '\n')
                    {
                        [&]<size_t... Z>(sequence::index_list<Z...>)
                        {
                            ((static_cast<void>(Z), state_snapshot = output::go_to_next_line(state_snapshot)), ...);
                        }(sequence::make_index_list<t.length>{});
                    }
                    else if constexpr(c == '\t')
                    {
                        static_assert(t.length <= output::spaces_t::max_tabs, "To meny consecutive '\\t: at most one line of tabs stops (vga_width/ 8). Split them across prints or separate them with other text");
                        state_snapshot = output::horizontal_tab(state_snapshot, t.length);
                    }
                    else if constexpr(c == '\r')
                    {
                        state_snapshot = output::go_to_line_start(state_snapshot);
                    }
                    else static_assert(false, "Control character recognized by is_special_character has no branch in print's step: add one, or remove it from is_special_character");
                }
                else if constexpr(t.o_type == format_parser::output_type::argument)
                {
                    if constexpr(t.rep == format_parser::representation::bin)
                    {

                    }
                    else if constexpr(t.rep == format_parser::representation::hex)
                    {

                    }
                    else if constexpr(t.rep == format_parser::representation::lex)
                    {
                        // static_assert(types::cmp::equal<Args, bool>::value, "Argument for lexical representation must be a bool type");
                    }
                    else
                    {

                    }
                }
                else
                {
                    static_assert(false, "Unhandled output_type: add a branch for it in print's step");
                }
            };

            (step(sequence::index_list<I>{}), ...);

        }(sequence::make_index_list<tkn_collection::size>{});
        output::write_vga_state(state_snapshot);
        output::sync_cursor(state_snapshot);
    }
}
