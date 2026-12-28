#pragma once

#include "Core/Commands/Types/CommandsTypes.h"
#include "Core/CoreMinimal.h"

// The values given to a command, typed as words such as --name=Rock --location=[0, 120, 0]
class FCommandArguments final
{
public: // Functions
    FCommandArguments() = default;

    /** Parses Words into Command's arguments */
    [[nodiscard]] static TResult<FCommandArguments> Parse(TArrayView<const FString> Words, const FCommandDesc& Command);

    /** Sets the value of Name, replacing one given before */
    FCommandArguments& SetArgument(FStringView Name, FStringView Value);

    /** The value of Name, or null when it was not given */
    [[nodiscard]] const FString* FindArgument(FStringView Name) const;

    /** The value of Name, an input that the command requires; a check failure when it was not given */
    [[nodiscard]] const FString& GetArgument(FStringView Name) const;

    /** The value of Name, or Default when it was not given */
    [[nodiscard]] FString GetArgumentOr(FStringView Name, FStringView Default) const;

    /** The number Name, or Default when it was not given; an error when it is no number */
    [[nodiscard]] TResult<float> ReadNumber(FStringView Name, float Default) const;

    /** True when the switch Name was given as --name alone, or with a value that FStringView::ToBool reads as true */
    [[nodiscard]] bool IsOn(FStringView Name) const;

    /** Every argument, in the order they were given */
    [[nodiscard]] const TArray<FCommandArgument>& GetValues() const { return Values; }

    /** The arguments as they would be typed, such as "--name=Rock --speed=2" */
    [[nodiscard]] FString ToString() const;

private: // Variables
    /** The arguments, in order */
    TArray<FCommandArgument> Values;
};
