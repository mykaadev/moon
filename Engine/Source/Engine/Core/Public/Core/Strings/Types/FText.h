#pragma once

#include "Core/Strings/Types/FString.h"
#include "Core/Strings/Types/FStringView.h"
#include "Core/Strings/Types/FTextLiteral.h"
#include "Core/Templates/Types/TSharedPtr.h"
#include "Core/Types/CoreTypes.h"

#include <type_traits>

struct FTextArgument;

// The numbers that FText::With takes
template <typename NumberType>
concept IsTextNumber = std::is_arithmetic_v<NumberType> && !std::is_same_v<NumberType, bool> && !std::is_same_v<NumberType, char>;

// A text for players: what it says in the source language and its values, never the finished words. SLocalizationSubsystem makes those
class FText final
{
public: // Functions
    /** No text */
    FText() = default;

    /** The text of MTEXT */
    explicit FText(const FTextLiteral& Literal);

    /** The text Source of a property or a widget, which has no key: languages find it by Category, such as "Items.Names", and its words */
    [[nodiscard]] static FText FromSource(FStringView Source, FStringView Category);

    /** This text, where {Name} becomes Value. Form is what {Name|female:...|other:...} chooses by; when it is empty, Value is */
    [[nodiscard]] FText With(FStringView Name, FStringView Value, FStringView Form = {}) const;

    /** This text, where {Name} becomes the words of Value. Form is what choices take; when it is empty, those words are */
    [[nodiscard]] FText With(FStringView Name, const FText& Value, FStringView Form = {}) const;

    /** This text, where {Name} becomes the number Value */
    template <IsTextNumber NumberType>
    [[nodiscard]] FText With(FStringView Name, NumberType Value) const
    {
        return With(Name, FString::Format("{}", Value));
    }

    /** True without a source text */
    [[nodiscard]] bool IsEmpty() const { return GetSource().IsEmpty(); }

    /** The key, such as "Hud.CoinsFound"; empty for FromSource */
    [[nodiscard]] FStringView GetKey() const;

    /** The category: the key before its last dot, or what FromSource was given */
    [[nodiscard]] FStringView GetCategory() const;

    /** The words in the source language, with placeholders such as {Count} */
    [[nodiscard]] FStringView GetSource() const;

    /** The value of the placeholder Name, or null */
    [[nodiscard]] const FTextArgument* FindArgument(FStringView Name) const;

    /** What language files name the text by: its key, or MakeId for a text without one */
    [[nodiscard]] FString GetId() const;

    /** The name in language files of a text without a key: its category, '#' and a hash of Source */
    [[nodiscard]] static FString MakeId(FStringView Category, FStringView Source);

    /** True when key, category, source text and values are the same */
    [[nodiscard]] bool operator==(const FText& Other) const;

private: // Types
    /** What a text holds; texts share it and it never changes */
    struct FContent;

private: // Functions
    /** This text with Argument, in place of the one of the same name */
    [[nodiscard]] FText WithArgument(FTextArgument Argument) const;

private: // Variables
    /** The content; null for no text */
    TSharedPtr<const FContent> Content;
};

/** A text for players in C++, such as MTEXT("Hud.CoinsFound", "You found {Count} coins"). Both parts are string literals */
#define MTEXT(Key, Source) FText(FTextLiteral("" Key, "" Source))
