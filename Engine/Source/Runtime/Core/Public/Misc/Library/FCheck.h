#pragma once

#include "CoreTypes.h"

#include <format>
#include <string>

// ENGINE_CHECK(Expression)
// ENGINE_CHECKF(Expression, Format, Arguments...)
//
// Stops the program when a programmer invariant is broken, and logs the expression, the
// file and the line. Active in Debug and Development builds. In Shipping the expression
// is not evaluated at all, so it must have no side effects.
//
// Checks are for mistakes in code. Bad input, missing files and invalid assets are
// ordinary situations, and are reported as errors instead

// Reports failed checks. Used through the check macros
class FCheck final
{
public: // Functions
    FCheck() = delete;

    /** Logs the failed expression with its location and Message, then stops the program */
    [[noreturn]] static void Fail(const char* Expression, const char* File, int32 Line, const char* Message);

    /** Formats the message, then fails like Fail */
    template <typename... ArgTypes>
    [[noreturn]] static void FailFormatted(const char* Expression, const char* File, int32 Line,
        std::format_string<ArgTypes...> Format, ArgTypes&&... Arguments)
    {
        const std::string Message = std::format(Format, static_cast<ArgTypes&&>(Arguments)...);
        Fail(Expression, File, Line, Message.c_str());
    }
};

#if ENGINE_BUILD_SHIPPING
    #define ENGINE_CHECK(Expression) \
        do { (void)sizeof(!(Expression)); } while (false)
    #define ENGINE_CHECKF(Expression, Format, ...) \
        do { (void)sizeof(!(Expression)); } while (false)
#else
    #define ENGINE_CHECK(Expression) \
        do { if (!(Expression)) [[unlikely]] { FCheck::Fail(#Expression, __FILE__, __LINE__, ""); } } while (false)
    #define ENGINE_CHECKF(Expression, Format, ...) \
        do { if (!(Expression)) [[unlikely]] { FCheck::FailFormatted(#Expression, __FILE__, __LINE__, Format __VA_OPT__(,) __VA_ARGS__); } } while (false)
#endif
