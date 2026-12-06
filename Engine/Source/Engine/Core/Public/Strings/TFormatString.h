#pragma once

#include <format>

/**
 * A format string that is checked against its arguments at compile time. "{}" marks
 * where an argument goes, "{:.2f}" formats a float with two decimals, and "{{" writes a
 * literal brace. Too few arguments, or a placeholder that does not fit its argument, is a
 * build error; extra arguments are ignored
 */
template <typename... ArgTypes>
using TFormatString = std::format_string<ArgTypes...>;
