#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Json/Types/JsonTypes.h"

#include <initializer_list>

// Writes one-line JSON for tools and agents
class LJsonWriterLibrary final
{
public: // Functions
    LJsonWriterLibrary() = delete;

    /** Text as a JSON string, with quotes, backslashes and control characters escaped */
    [[nodiscard]] static FString String(FStringView Text);

    /** A whole number */
    [[nodiscard]] static FString Integer(int64 Value);

    /** A number in the shortest text that reads back the same */
    [[nodiscard]] static FString Number(double Value);

    /** true or false */
    [[nodiscard]] static FString Bool(bool bValue);

    /** null */
    [[nodiscard]] static FString Null();

    /** An array of values already written as JSON */
    [[nodiscard]] static FString Array(TArrayView<const FString> Values);
    [[nodiscard]] static FString Array(std::initializer_list<FString> Values);

    /** An object of fields, in the order given */
    [[nodiscard]] static FString Object(TArrayView<const FJsonField> Fields);
    [[nodiscard]] static FString Object(std::initializer_list<FJsonField> Fields);
};
