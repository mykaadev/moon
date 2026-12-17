#pragma once

#include "CoreTypes.h"

#include <format>
#include <string>

// Stops the program and logs when a code invariant breaks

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
