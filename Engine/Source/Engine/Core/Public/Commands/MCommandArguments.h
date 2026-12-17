#pragma once

#include "Commands/CommandsTypes.h"
#include "CoreMinimal.h"

// The values given to a command, typed as words such as --name=Rock --location=[0, 120, 0]
class MCommandArguments final
{
public: // Functions
    MCommandArguments() = default;

    /**
     * The arguments in Words for Command. A word "--name=value" gives a value, "--name" alone gives "true", and a word
     * without dashes continues the value before it after a space, so values may hold spaces. The words before the
     * first "--name" give Command's first required input, so "scene.open Arena" reads as "--scene=Arena". Fails with
     * Command's usage when it has no required input to give that way
     */
    [[nodiscard]] static TResult<MCommandArguments> Parse(TArrayView<const FString> Words, const FCommandDesc& Command);

    /** Sets the value of Name, replacing one given before */
    MCommandArguments& SetArgument(FStringView Name, FStringView Value);

    /** The value of Name, or null when it was not given */
    [[nodiscard]] const FString* FindArgument(FStringView Name) const;

    /** The value of Name, an input that the command requires; a check failure when it was not given */
    [[nodiscard]] const FString& GetArgument(FStringView Name) const;

    /** The value of Name, or Default when it was not given */
    [[nodiscard]] FString GetArgumentOr(FStringView Name, FStringView Default) const;

    /** True when the switch Name was given, as --name alone or with any value but "false" */
    [[nodiscard]] bool IsOn(FStringView Name) const;

    /** Every argument, in the order they were given */
    [[nodiscard]] const TArray<FCommandArgument>& GetValues() const { return Values; }

    /** The arguments as they would be typed, such as "--name=Rock --speed=2" */
    [[nodiscard]] FString ToString() const;

private: // Variables
    /** The arguments, in order */
    TArray<FCommandArgument> Values;
};
