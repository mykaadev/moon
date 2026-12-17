#pragma once

#include "Assets/FAssetId.h"
#include "CoreMinimal.h"
#include "Strings/FName.h"

// One row of the Asset Viewer's facts column: a label and its value, a warning, or an asset that uses the one shown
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

// A section of the Asset Viewer's facts column, such as Geometry, with its rows
//
//     FAssetFactSectionView Geometry = FAssetFactSectionView("Geometry");
//     Sections.Add(MoveTemp(Geometry));
struct FAssetFactSectionView final
{
    /** A section without a name yet */
    FAssetFactSectionView() = default;

    /** A section named InName, without rows yet */
    explicit FAssetFactSectionView(FString InName)
        : Name(MoveTemp(InName))
    {
    }

    /** The section's name */
    FString Name;

    /** Its rows, those the search keeps */
    TArray<FAssetFactView> Facts;

    /** True while it is folded shut */
    bool bFolded = false;
};

// What looks wrong with the size of a mesh, and the button that puts it right
struct FAssetSizeHintView final
{
    /** The question, such as "It is 180 m long. Is that right?" */
    FString Text;

    /** What the button says */
    FString Fix;

    /** How many times larger the button makes it */
    float Factor = 1.0f;
};

// What an item of the Asset Viewer's ⋯ menu does to the shown asset
enum class EAssetViewerAction : uint8
{
    CopyPath,        // Puts its path in Content on the clipboard
    ShowInFileManager, // Opens the folder that holds its file
    OpenInApp,       // Opens its file in the app the system picks
};
