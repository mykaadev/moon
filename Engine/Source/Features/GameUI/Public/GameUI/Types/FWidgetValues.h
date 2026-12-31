#pragma once

#include "Core/CoreMinimal.h"
#include "GameUI/Types/GameUITypes.h"

// The values that a widget reads by name. A widget in an item of a list reads those of the item first, then those around the list. What
// the game gives counts before what components have
class FWidgetValues final
{
public: // Functions
    /** Reads InOwn, then those at InOuter in InAll, which holds the values around it; IndexNone for none */
    FWidgetValues(const FWidgetBindings& InOwn, const class SLocalizationSubsystem& InLocalization, const TArray<FWidgetValues>* InAll = nullptr, int32 InOuter = IndexNone);

    /** The text Name in the language of the player; unset when nothing gives it */
    [[nodiscard]] TOptional<FString> FindText(FStringView Name) const;

    /** The number Name, or null */
    [[nodiscard]] const float* FindNumber(FStringView Name) const { return Find(&FWidgetBindings::Numbers, Name); }

    /** The color Name, or null */
    [[nodiscard]] const FColor* FindColor(FStringView Name) const { return Find(&FWidgetBindings::Colors, Name); }

    /** The point Name on the screen, in pixels, or null */
    [[nodiscard]] const FVector2* FindPoint(FStringView Name) const { return Find(&FWidgetBindings::Points, Name); }

    /** The picture Name, or null */
    [[nodiscard]] const FAssetId* FindImage(FStringView Name) const { return Find(&FWidgetBindings::Images, Name); }

    /** The items of the list Name, or null */
    [[nodiscard]] const TArray<FWidgetBindings>* FindList(FStringView Name) const { return Find(&FWidgetBindings::Lists, Name); }

    /** True when the flag Name is on. !Name turns it around, and an empty name is always true */
    [[nodiscard]] bool IsOn(FStringView Name) const;

    /** Words with each {Name} replaced by the text Name, and each choice made by the rules of Language; a name that nothing gives stays as it is */
    [[nodiscard]] FString Fill(FStringView Words, FStringView Language) const;

private: // Functions
    /** The values around these, or null */
    [[nodiscard]] const FWidgetValues* GetOuter() const { return Outer != IndexNone ? &(*All)[Outer] : nullptr; }

    /** The value Name in the first Map that has it, from the inside out; null for none */
    template <typename ValueType>
    [[nodiscard]] const ValueType* Find(TMap<FString, ValueType> FWidgetBindings::* Map, FStringView Name) const
    {
        for (const FWidgetValues* At = this; At != nullptr && !Name.IsEmpty(); At = At->GetOuter())
        {
            if (const ValueType* const Found = (At->Own->*Map).Find(Name))
            {
                return Found;
            }
        }
        return nullptr;
    }

private: // Variables
    /** The values that count first */
    const FWidgetBindings* Own;

    /** Translates texts */
    const class SLocalizationSubsystem* Localization;

    /** Holds the values around these; null for none */
    const TArray<FWidgetValues>* All;

    /** Their place in All, or IndexNone */
    int32 Outer;
};
