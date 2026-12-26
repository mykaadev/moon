#pragma once

#include "Assets/Types/FAssetId.h"
#include "Core/CoreMinimal.h"
#include "World/Types/FEntityId.h"

// One place in a project where a text for players stands
struct FTextPlace final
{
public: // Functions
    /**
     * The place in one line, as language files keep it: "Status: Hint" for a widget of the screen Status, "Crystal: Item.Drops[1].Title"
     * for a data asset, "Arena: Sign (3f2a91c0): Sign.Words" for an entity, "C++: Item.Title" for a default, and the name of a code file
     */
    [[nodiscard]] FString ToText() const;

    /** True when both are the same place */
    [[nodiscard]] bool operator==(const FTextPlace& Other) const = default;

public: // Variables
    /** The Owner of the defaults that a type has in C++ */
    static constexpr FStringView DefaultsOwner = "C++";

    /** The asset that holds it; invalid for code */
    FAssetId Asset;

    /** The name of the asset or of the code file, or DefaultsOwner */
    FString Owner;

    /** The name of the entity or the widget; empty for none */
    FString Name;

    /** The entity, also one inside of a prefab instance; invalid for none */
    FEntityId Entity;

    /** The property, such as "Item.Drops[1].Title"; empty for the text of a widget and for code */
    FString Property;

    /** The file to open: the asset file, the entity file or the code file; empty for a default */
    FString File;

    /** The line in a code file, counted from 1; 0 elsewhere */
    int32 Line = 0;
};

// A text for players that a project has now
struct FProjectText final
{
public: // Functions
    /** True when both are the same text in the same places */
    [[nodiscard]] bool operator==(const FProjectText& Other) const = default;

public: // Variables
    /** What language files name it by, as FText::GetId gives it */
    FString Id;

    /** Its key when it comes from MTEXT; empty for a property or a widget */
    FString Key;

    /** Its category, such as "Items.Names" */
    FString Category;

    /** Its words in the source language */
    FString Source;

    /** Every place where it stands, at least one */
    TArray<FTextPlace> Places;
};

// Something in a project that is wrong with its texts
struct FTextProblem final
{
public: // Functions
    /** True when both say the same of the same place */
    [[nodiscard]] bool operator==(const FTextProblem& Other) const = default;

public: // Variables
    /** What is wrong, a sentence */
    FString Message;

    /** Where */
    FTextPlace Place;

    /** True when the place can hold texts that nobody could read */
    bool bUnread = false;
};

// Words of a type that no module has now, so nobody knows if players read them
struct FUnknownText final
{
public: // Functions
    /** True when both are the same words in the same place */
    [[nodiscard]] bool operator==(const FUnknownText& Other) const = default;

public: // Variables
    /** The words */
    FString Words;

    /** Where they stand */
    FTextPlace Place;
};

// The texts for players that a project has now
struct FProjectTexts final
{
public: // Functions
    /** The text that language files name Id, or null */
    [[nodiscard]] const FProjectText* Find(const FString& Id) const;

    /** True when the category Left comes before Right in the order of a tree, where Items.Names is inside Items */
    [[nodiscard]] static bool IsCategoryBefore(FStringView Left, FStringView Right);

    /** True when Category is Around or inside it; everything is inside an empty one */
    [[nodiscard]] static bool IsCategoryInside(FStringView Category, FStringView Around);

    /** True when both hold the same texts and problems */
    [[nodiscard]] bool operator==(const FProjectTexts& Other) const = default;

public: // Variables
    /** The texts, in the order of IsCategoryBefore, then of their files */
    TArray<FProjectText> Texts;

    /** The index in Texts of each id */
    TMap<FString, int32> Indices;

    /** What is wrong */
    TArray<FTextProblem> Problems;

    /** The words that may be texts */
    TArray<FUnknownText> Unknown;

    /** The names of the types whose defaults were looked at, as places name them */
    TArray<FString> Types;
};

// How the translation of a text is
enum class ETextState : uint8
{
    Translated, // Players see it
    Changed,    // The source text is not the one that it was made from, so players see the source text
    Wrong,      // Players see it with a mistake, such as a placeholder that is missing
    Missing,    // There is none
};

// The translation of one text in one language
struct FTextStatus final
{
    /** How it is */
    ETextState State = ETextState::Missing;

    /** The translation; empty when it is missing, or when the text needs none, such as "{Score}" */
    FString Words;

    /** The code of the language that Words are from: a parent, such as pt, when pt-BR has none that players see; empty when Words are */
    FString Language;

    /** For Changed: the source text that it was made from */
    FString OldSource;

    /** What is wrong with it, a sentence for each mistake; a changed one can have mistakes too */
    TArray<FString> Mistakes;
};

// How much of a category is translated, with the categories inside it
struct FTextCoverage final
{
public: // Functions
    /** The part that players see without a mistake, from 0 to 100; 100 only when nothing is left to do */
    [[nodiscard]] int32 GetPercent() const { return Texts > 0 ? static_cast<int32>(static_cast<int64>(Translated) * 100 / Texts) : 100; }

public: // Variables
    /** The category, such as "Items"; empty for the whole project */
    FString Category;

    /** How many texts there are, and how many of each state */
    int32 Texts = 0;
    int32 Translated = 0;
    int32 Changed = 0;
    int32 Wrong = 0;
    int32 Missing = 0;
};

// A translation that went to another id with its text
struct FMovedTranslation final
{
    /** The id that the file still has */
    FString From;

    /** The id of the text now */
    FString To;
};
