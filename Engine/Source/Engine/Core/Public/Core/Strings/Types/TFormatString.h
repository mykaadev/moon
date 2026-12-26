#pragma once

#include <format>

/** A format string checked against its arguments at compile time */
template <typename... ArgTypes>
using TFormatString = std::format_string<ArgTypes...>;
