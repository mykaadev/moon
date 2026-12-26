#pragma once

#include "Application/CommandBar/Types/FCommandBarData.h"
#include "Core/CoreMinimal.h"

// Finds the command bar's rows: each source adds its matches, then the best come first
class FCommandBarSearch final
{
public: // Functions
    /** A search for the text in Data */
    explicit FCommandBarSearch(const FCommandBarData& InData);

    /** The rows of Sources, best first */
    [[nodiscard]] TArray<FCommandBarItem> Find(TArrayView<class MCommandBarSource* const> Sources);

    /** Adds Item when its name matches, or when bAlso, with Bonus on its rank */
    void Add(FCommandBarItem Item, int32 Bonus = 0, bool bAlso = false);

    /** Puts Item at Place among the rows, with no match needed */
    void Insert(FCommandBarItem Item, int32 Place);

    /** True when Name matches the words, with how well in OutRank and the matching letters in OutLit */
    [[nodiscard]] bool Matches(FStringView Name, int32& OutRank, TArray<int32>& OutLit) const;

    /** The bar's state */
    [[nodiscard]] const FCommandBarData& GetData() const { return Data; }

    /** The sign in front of the search, or empty */
    [[nodiscard]] FStringView GetSign() const { return Sign; }

    /** The search in lowercase, without its sign */
    [[nodiscard]] const FString& GetText() const { return Text; }

    /** True when the search has no words */
    [[nodiscard]] bool IsEmpty() const { return Words.IsEmpty(); }

    /** True when rows of Sign's kind are searched: with no sign, every kind is */
    [[nodiscard]] bool Wants(FStringView InSign) const { return Sign.IsEmpty() || Sign == InSign; }

    /** The sign in front of a search that limits it, or empty: > for commands, / for assets, @ for entities */
    [[nodiscard]] static FStringView GetSign(FStringView Query);

private: // Variables
    /** The bar's state */
    const FCommandBarData& Data;

    /** The sign in front of the search */
    FStringView Sign;

    /** The search in lowercase, without its sign */
    FString Text;

    /** Its words */
    TArray<FString> Words;

    /** The rows found so far */
    TArray<FCommandBarItem> Items;

    /** The most rows that show */
    static constexpr int32 MaxItems = 60;
};
