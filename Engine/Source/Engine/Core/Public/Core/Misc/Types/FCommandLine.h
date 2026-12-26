#pragma once

#include "Core/Containers/Types/TArray.h"
#include "Core/Strings/Types/FString.h"
#include "Core/Strings/Types/FStringView.h"
#include "Core/Templates/Types/TOptional.h"
#include "Core/Types/CoreTypes.h"

// Program arguments like -Flag and -Name=Value; names ignore case and the later value wins
class FCommandLine final
{
public: // Functions
    /** Reads the arguments that main receives, with every letter that was typed */
    [[nodiscard]] static FCommandLine FromMain(int32 ArgumentCount, const char* const* Arguments);

    /** Reads Arguments, in UTF-8. The first is the program itself */
    [[nodiscard]] static FCommandLine Parse(int32 ArgumentCount, const char* const* Arguments);

    /** Adds the arguments in Text, separated by spaces, after the ones already given, so they win */
    void AddArguments(FStringView Text);

    /** True when -Name or -Name=Value was given */
    [[nodiscard]] bool HasFlag(FStringView Name) const;

    /** The text after '=' in -Name=Value. Empty when the argument is missing or has no value */
    [[nodiscard]] TOptional<FString> GetValue(FStringView Name) const;

    /** The value of -Name=Value as a whole number. Empty when it is missing or not a number */
    [[nodiscard]] TOptional<int64> GetInt(FStringView Name) const;

    /** The names of the arguments, without their dashes, in the order given */
    [[nodiscard]] TArray<FString> GetNames() const;

    /** The arguments that do not start with '-', in the order given */
    [[nodiscard]] const TArray<FString>& GetWords() const { return Words; }

private:
    /** One parsed argument */
    struct FEntry final
    {
        /** The name without its dashes */
        FString Name;

        /** The text after '=' */
        FString Value;

        /** True when the argument had an '=' */
        bool bHasValue = false;
    };

    /** Adds one argument */
    void AddArgument(FStringView Argument);

    /** The last entry called Name, or null */
    [[nodiscard]] const FEntry* FindOption(FStringView Name) const;

private: // Variables
    /** The arguments, in the order given */
    TArray<FEntry> Entries;

    /** The arguments that do not start with '-' */
    TArray<FString> Words;
};
