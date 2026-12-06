#pragma once

#include "CoreMinimal.h"

// Writes TOML text in Moon's one style: tables in the order given, one key per line, strings in
// double quotes with escapes. Every file the engine writes by hand goes through it, so they all
// read the same and stay valid
//
//     FString Text = FTomlWriter::Table("Asset");
//     Text += FTomlWriter::Line("Id", FTomlWriter::String(Id.ToString()));
//     Text += FTomlWriter::Line("Type", FTomlWriter::String("Texture"));
class FTomlWriter final
{
public: // Functions
    FTomlWriter() = delete;

    /** A table header, with a blank line before it unless bFirst: "[Name]" */
    [[nodiscard]] static FString Table(FStringView Name, bool bFirst = false);

    /** One key and its already written value: "Key = Value" */
    [[nodiscard]] static FString Line(FStringView Key, FStringView Value);

    /** Key as TOML writes it: bare when it has only letters, digits, '_' and '-', else quoted */
    [[nodiscard]] static FString Key(FStringView Name);

    /** Text as a TOML string, in double quotes, with quotes, backslashes and control characters escaped */
    [[nodiscard]] static FString String(FStringView Text);

    /** A whole number */
    [[nodiscard]] static FString Integer(int64 Value);

    /** true or false */
    [[nodiscard]] static FString Bool(bool bValue);

    /** An array of strings on one line: ["a", "b"] */
    [[nodiscard]] static FString Strings(TArrayView<const FString> Values);
};
