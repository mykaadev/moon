#pragma once

#include "Core/Strings/Types/FString.h"
#include "Core/Strings/Types/FText.h"

// The value of one placeholder of a text
struct FTextArgument final
{
    /** The placeholder, such as "Count" */
    FString Name;

    /** The value as it is shown in every language, such as a number; empty when Text gives it */
    FString Value;

    /** The text that gives the value in the language of the player */
    FText Text;

    /** What choices take in place of the value, such as "female" for a name; empty when they take the value */
    FString Form;

    /** True when both give the same value to the same placeholder */
    [[nodiscard]] bool operator==(const FTextArgument& Other) const = default;
};
