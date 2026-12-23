#pragma once

#include "Strings/FString.h"

#include <system_error>

// Says why the standard library could not do something with a file
class FFileErrors final
{
public: // Functions
    FFileErrors() = delete;

    /** The reason in the language of the person, without a full stop */
    [[nodiscard]] static FString GetReason(const std::error_condition& Error);

    /** The reason in the language of the person, without a full stop */
    [[nodiscard]] static FString GetReason(const std::error_code& Error) { return GetReason(std::error_condition(Error.value(), Error.category())); }
};
