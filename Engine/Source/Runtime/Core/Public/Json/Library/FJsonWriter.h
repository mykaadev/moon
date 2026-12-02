#pragma once

#include "CoreMinimal.h"
#include "Json/JsonTypes.h"

// Writes JSON text on one line, as tools and agents read it: the CLI's results and trace
// exports, and later the test reporter and the MCP adapter. Values are written first, then put in
// arrays and objects
//
//     const FString Line = FJsonWriter::Object({{"command", FJsonWriter::String(Command)}, {"ok", FJsonWriter::Bool(true)}});
class FJsonWriter final
{
public: // Functions
    FJsonWriter() = delete;

    /** Text as a JSON string, with quotes, backslashes and control characters escaped */
    [[nodiscard]] static FString String(FStringView Text);

    /** A whole number */
    [[nodiscard]] static FString Integer(int64 Value);

    /** A number in the shortest text that reads back the same; null when it is not finite, which JSON cannot hold */
    [[nodiscard]] static FString Number(double Value);

    /** true or false */
    [[nodiscard]] static FString Bool(bool bValue);

    /** null */
    [[nodiscard]] static FString Null();

    /** An array of values already written as JSON */
    [[nodiscard]] static FString Array(TArrayView<const FString> Values);

    /** An object of fields, in the order given */
    [[nodiscard]] static FString Object(TArrayView<const FJsonField> Fields);
};
