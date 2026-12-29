#pragma once

#include "Core/Reflection/Types/FKindChoice.h"

// What people can pick for a value of a kind. Every menu, picker and command that offers types asks it, so all offer the same
class LKindChoicesLibrary final
{
public: // Functions
    LKindChoicesLibrary() = delete;

    /** The choices of Kind, by category and then by name */
    [[nodiscard]] static TArray<FKindChoice> Gather(const FKindInfo& Kind);

    /** The choice of Kind that is or was named Name, in any letter case; also a type that Shows what it holds, which then holds nothing */
    [[nodiscard]] static TOptional<FKindChoice> Find(const FKindInfo& Kind, FStringView Name);

    /** The name of what Value of Kind holds, as FKindChoice gives it; empty when it holds nothing */
    [[nodiscard]] static FString GetName(const FKindInfo& Kind, const FAnyValue& Value);

private: // Functions
    /** The kind of what Entry holds and shows, or null for a type that shows itself */
    [[nodiscard]] static const FKindInfo* FindInner(const FKindEntry& Entry);
};
