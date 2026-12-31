#pragma once

#include "Assets/Types/FAssetId.h"
#include "Core/CoreMinimal.h"
#include "Core/Strings/Types/FName.h"

// One row of an asset's facts column: a label and value, a warning, or a user
struct FAssetFactView final
{
    /** The row's name, such as "Triangles"; empty for a warning, which takes the whole row */
    FString Label;

    /** The value, such as "9,852", or the warning's text, or the using asset's name */
    FString Value;

    /** What the row says in full when hovered; empty for none */
    FString Tooltip;

    /** The asset that uses the one shown, which a click opens; invalid for other rows */
    FAssetId User;

    /** The using asset's type, for its icon and color */
    FName UserType;
};

// A section of an asset's facts column, such as Geometry, with its rows
struct FAssetFactSectionView final
{
    /** A section without a name yet */
    FAssetFactSectionView() = default;

    /** A section named InName, without rows yet */
    explicit FAssetFactSectionView(FString InName)
        : Name(MoveTemp(InName))
    {
    }

    /** Adds the row Label with its Value, and Tooltip when it is hovered */
    void AddFact(FString Label, FString Value, FString Tooltip = {})
    {
        FAssetFactView& Fact = Facts.Emplace();
        Fact.Label = MoveTemp(Label);
        Fact.Value = MoveTemp(Value);
        Fact.Tooltip = MoveTemp(Tooltip);
    }

    /** Adds the warning Text, as a row of its own without a label */
    void AddWarning(FString Text) { Facts.Emplace().Value = MoveTemp(Text); }

    /** The section's name */
    FString Name;

    /** Its rows, those the search keeps */
    TArray<FAssetFactView> Facts;

    /** True while it is folded shut */
    bool bFolded = false;
};
