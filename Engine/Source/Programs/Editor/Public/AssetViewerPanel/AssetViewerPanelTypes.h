#pragma once

#include "Assets/FAssetId.h"
#include "Assets/Library/FAssetTypes.h"
#include "CoreMinimal.h"

// One row of the Asset Viewer's facts column: a label and its value, a warning, or an asset that uses the one shown
struct FAssetFactView final
{
    /** The row's name, such as "Triangles"; empty for a warning, which takes the whole row */
    FString Label{};

    /** The value, such as "9,852", or the warning's text, or the using asset's name */
    FString Value{};

    /** What the row says in full when hovered; empty for none */
    FString Tooltip{};

    /** The asset that uses the one shown, which a click opens; invalid for other rows */
    FAssetId User{};

    /** The using asset's kind, for its icon and color */
    EAssetType UserType = EAssetType::Data;
};

// A section of the Asset Viewer's facts column, such as Geometry, with its rows
struct FAssetFactSectionView final
{
    /** The section's name */
    FString Name{};

    /** Its rows, those the search keeps */
    TArray<FAssetFactView> Facts{};

    /** True while it is folded shut */
    bool bFolded = false;
};

// What an item of the Asset Viewer's ⋯ menu does to the shown asset
enum class EAssetViewerAction : uint8
{
    CopyPath,        // Puts its path in Content on the clipboard
    ShowInFileManager, // Opens the folder that holds its file
    OpenInApp,       // Opens its file in the app the system picks
};
