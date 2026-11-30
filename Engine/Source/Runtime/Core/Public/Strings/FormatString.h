#pragma once

#include <format>

/**
 * A format string that is checked against its arguments at compile time. "{}" marks
 * where an argument goes, "{:.2f}" formats a float with two decimals, and "{{" writes a
 * literal brace. A wrong number of arguments is a build error
 */
template <typename... ArgTypes>
using TFormatString = std::format_string<ArgTypes...>;
