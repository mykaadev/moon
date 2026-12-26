#pragma once

#include "Core/Strings/Types/FString.h"

#include <system_error>

// Says why the standard library could not do something with a file
class LFileErrorsLibrary final
{
public: // Functions
    LFileErrorsLibrary() = delete;

    /** The reason in the language of the person, without a full stop */
    [[nodiscard]] static FString GetReason(const std::error_condition& Error);

    /** The reason in the language of the person, without a full stop */
    [[nodiscard]] static FString GetReason(const std::error_code& Error) { return GetReason(std::error_condition(Error.value(), Error.category())); }
};
