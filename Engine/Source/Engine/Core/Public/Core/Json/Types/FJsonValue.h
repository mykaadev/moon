#pragma once

#include "Core/CoreMinimal.h"

// The kinds of value that JSON has
enum class EJsonType : uint8
{
    Null,
    Bool,
    Number,
    String,
    Array,
    Object,
};

// One value read from JSON, with the values inside it
struct FJsonValue final
{
public: // Functions
    /** The value under Key of an object, or null when there is none. Of a key that is there twice, the last one counts */
    [[nodiscard]] const FJsonValue* Find(FStringView Key) const;

    /** The text under Key of an object, or an empty text when it holds no string */
    [[nodiscard]] FString FindText(FStringView Key) const;

    /** The value as JSON on one line, with the keys in the order they were read */
    [[nodiscard]] FString ToText() const;

public: // Variables
    /** The kind of value */
    EJsonType Type = EJsonType::Null;

    /** The text of a string, a number as it was written, or true or false */
    FString Text;

    /** The items of an array, or the values of an object */
    TArray<FJsonValue> Items;

    /** The key of each of Items of an object */
    TArray<FString> Keys;
};
