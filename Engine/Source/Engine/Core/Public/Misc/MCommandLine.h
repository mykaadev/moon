#pragma once

#include "Containers/TArray.h"
#include "CoreTypes.h"
#include "Strings/FString.h"
#include "Strings/FStringView.h"
#include "Templates/TOptional.h"

// Program arguments of the form `-Flag` and `-Name=Value`
//
//     MyGame -Verbose -ExitAfterFrames=60
//
// Names are case-insensitive, and "--Name" works as well as "-Name". When a name appears
// twice, the later value wins. Arguments that do not start with '-' are ignored
class MCommandLine final
{
public: // Functions
    /** Reads the arguments that main receives */
    [[nodiscard]] static MCommandLine Parse(int32 ArgumentCount, const char* const* Arguments);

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

    /** Adds one argument; text that does not start with '-' is ignored */
    void AddArgument(FStringView Argument);

    /** The last entry called Name, or null */
    [[nodiscard]] const FEntry* FindOption(FStringView Name) const;

private: // Variables
    /** The arguments, in the order given */
    TArray<FEntry> Entries;
};
