#pragma once

#include "Core/Types/CoreTypes.h"

#include <format>
#include <string>

// Stops the program and logs when a code invariant breaks

// Reports failed checks. Used through the check macros
class LCheckLibrary final
{
public: // Functions
    LCheckLibrary() = delete;

    /** Logs the failed expression with its location and Message. True when a debugger watches the program */
    [[nodiscard]] static bool Report(const char* Expression, const char* File, int32 Line, const char* Message);

    /** Formats the message, then reports like Report */
    template <typename... ArgTypes>
    [[nodiscard]] static bool ReportFormatted(const char* Expression, const char* File, int32 Line,
        std::format_string<ArgTypes...> Format, ArgTypes&&... Arguments)
    {
        const std::string Message = std::format(Format, static_cast<ArgTypes&&>(Arguments)...);
        return Report(Expression, File, Line, Message.c_str());
    }

    /** Ends the program after a failed check */
    [[noreturn]] static void Stop();
};

#if ENGINE_BUILD_SHIPPING
    #define ENGINE_CHECK(Expression) \
        do { (void)sizeof(!(Expression)); } while (false)
    #define ENGINE_CHECKF(Expression, Format, ...) \
        do { (void)sizeof(!(Expression)); } while (false)
#else
    // The trap is in the macro, so that a debugger stops on the line of the check and shows its variables;
    // nomerge keeps the lines of two checks apart in an optimized build
    #define ENGINE_CHECK_FAILED(bDebugged) \
        do { if (bDebugged) { [[clang::nomerge]] __builtin_debugtrap(); } [[clang::nomerge]] LCheckLibrary::Stop(); } while (false)
    #define ENGINE_CHECK(Expression) \
        do { if (!(Expression)) [[unlikely]] { ENGINE_CHECK_FAILED(LCheckLibrary::Report(#Expression, __FILE__, __LINE__, "")); } } while (false)
    #define ENGINE_CHECKF(Expression, Format, ...) \
        do { if (!(Expression)) [[unlikely]] { ENGINE_CHECK_FAILED(LCheckLibrary::ReportFormatted(#Expression, __FILE__, __LINE__, Format __VA_OPT__(,) __VA_ARGS__)); } } while (false)
#endif
