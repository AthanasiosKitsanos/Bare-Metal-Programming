#pragma once

#include "internals/format_parse.h"
#include "tools/types.h"
#include "cpu/interrupt_guard.h"
#include "tools/sequence.h"
#include "output.h"
#include "internals/arg_storage.h"
#include "tools/cmp.h"
#include "tools/builtin.h"

namespace terminal
{
    // Compile-time formatted print to the VGA text terminal.
    // Usage: terminal::print<"format">(args...);
    // Format string (Fmt):
    //   {}   decimal (dec)         {h}  hexadecimal (hex)
    //   {b}  binary (bin)          {l}  lexical, bool only: "true" / "false"
    //   {{   prints '{'            }}   prints '}'
    //   The number of placeholders must equal the number of arguments (checked at compile time).
    //
    // Control characters:
    //   '\n', '\t' and '\r' are handled ONLY when written inside Fmt.
    //   The parser turns them into terminal operations at compile time.
    //
    // Text arguments (char, const char*):
    //   Printed as-is, glyph by glyph. A control character inside an argument
    //   is NOT executed; it appears as its code page 437 symbol (e.g. '\n' -> ◙).
    //   Put line breaks in Fmt instead:  print<"{}\n">(name), not print<"{}">("name\n").
    //
    // Preconditions:
    //   - A const char* argument must point to a '\0'-terminated string.
    //     Its length is found by scanning for '\0' (one read per character).
    //
    // The whole call runs under an interrupt_guard: the VGA state is loaded once,
    // updated through every token, then stored once and the cursor synced.
    template<tools::fixed_string Fmt, typename... Args>
    [[REGPARM(3)]]
    void print(Args... values) noexcept
    {
        constexpr size_t total_args{sizeof...(Args)};
        using tkn_collection = format_parser::valid_token_collection<Fmt>;
        static_assert(tkn_collection::total_arguments == total_args, "number of placeholders does not match the amount of arguments given");

        const internals::arg_storage_collection<tkn_collection, sequence::make_index_list<total_args>, Args...> arg_collection{values...};

        cpu::interrupt_guard guard{};

        vga_state_packed state_snapshot{output::read_vga_state()};

        [&]<size_t... I>(sequence::index_list<I...>)
        {
            auto step = [&]<size_t T>(sequence::index_list<T>)
            {
                constexpr format_parser::token t{tkn_collection{}.get_token(T)};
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
                        static_assert(t.length <= output::spaces_t::max_tabs, "To many consecutive '\\t: at most one line of tabs stops (vga_width/ 8). Split them across prints or separate them with other text");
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
                    using variable = types::get_type<t.base, Args...>;
                    const auto var_value{variable::value(values...)};
                    using storage_type = internals::arg_storage<t.base, typename variable::type, t.rep>;
                    if constexpr(types::cmp::equal<typename variable::type, char>::value)
                    {
                        state_snapshot = output::write_single_character(state_snapshot, var_value);
                    }
                    else if constexpr(types::cmp::equal<typename variable::type, const char*>::value)
                    {
                        const storage_type* const ar{static_cast<const storage_type*>(&arg_collection)};
                        state_snapshot = output::write_text(state_snapshot, var_value, ar->length);
                    }
                    else if constexpr(types::cmp::equal<typename variable::type, bool>::value)
                    {
                        if constexpr(t.rep == format_parser::representation::dec)
                        {
                            state_snapshot = output::write_single_character(state_snapshot, static_cast<char>('0' + var_value));
                        }
                        else
                        {
                            state_snapshot = output::write_text(state_snapshot, storage_type::begin(var_value), storage_type::length(var_value));
                        }
                    }
                    else
                    {
                        const storage_type* const ar{static_cast<const storage_type*>(&arg_collection)};
                        state_snapshot = output::write_text(state_snapshot, ar->begin(), ar->length);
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
