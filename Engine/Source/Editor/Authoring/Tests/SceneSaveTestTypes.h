#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Reflection/Libraries/LReflectionLibrary.h"

// A number that counts how often it is written as text
struct FSaveTestNumber final
{
    /** True when both hold the same number */
    [[nodiscard]] bool operator==(const FSaveTestNumber& Other) const = default;

    /** The number */
    int32 Value = 0;
};

// Files hold the number as text
template <>
struct TPropertyType<FSaveTestNumber>
{
    static constexpr EPropertyType Type = EPropertyType::Name;

    /** The number's text; counts this call */
    [[nodiscard]] static FString ToText(const FSaveTestNumber& Number)
    {
        ++Writes;
        return FString::Format("{}", Number.Value);
    }

    /** The number from its text, or nothing */
    [[nodiscard]] static TOptional<FSaveTestNumber> FromText(FStringView Text)
    {
        const TOptional<int32> Value = Text.ToInt32();
        return Value.IsSet() ? TOptional<FSaveTestNumber>(FSaveTestNumber(*Value)) : TOptional<FSaveTestNumber>();
    }

    /** How many numbers were written as text */
    static inline int32 Writes = 0;
};

// A component whose text is counted
struct CSaveTestComponent final
{
    MPROPERTY(EditAnywhere)
    FSaveTestNumber Number;
};
