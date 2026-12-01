#pragma once

#include "CoreMinimal.h"
#include "Input/Data/FInputActionSet.h"

// Reads .input files into an FInputActionSet, and names value types and triggers as files write them
class FInputActionFile final
{
public: // Functions
    FInputActionFile() = delete;

    /** Reads an .input file. FileName is used in error messages */
    [[nodiscard]] static TResult<FInputActionSet> Parse(FStringView Text, FStringView FileName);

    /** The name of Type as written in files, such as "Axis2D" */
    [[nodiscard]] static FStringView GetTypeName(EInputValueType Type);

    /** The name of Trigger as written in files, such as "Pressed" */
    [[nodiscard]] static FStringView GetTriggerName(EInputTrigger Trigger);
};
