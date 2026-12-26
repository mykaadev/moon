#pragma once

#include "Assets/Images/Types/FSpriteSheet.h"
#include "Assets/Types/FAssetId.h"
#include "Core/CoreMinimal.h"

// Where a character looks on a row of a sheet
enum class ESheetDirection : uint8
{
    Any, // The row is all there is of the animation
    Right,
    UpRight,
    Up,
    UpLeft,
    Left,
    DownLeft,
    Down,
    DownRight,
};

// Which rows of a sheet belong together
enum class ESheetOrder : uint8
{
    OneRow,
    RightUpDown,
    RightDownUp,
    DownLeftRightUp,
    DownRightUpLeft,
    DownUpLeftRight,
    AllEight, // From down, and on by the left
};

// One row of a sheet: the frames of an animation in one direction
struct FSheetRow final
{
    /** The names of its pieces, from the left */
    TArray<FString> Pieces;

    /** The sequence that it belongs to; empty leaves the row out */
    FString Sequence;

    /** Where the character looks */
    ESheetDirection Direction = ESheetDirection::Any;

    /** True when the animation starts again at its end */
    bool bLoop = true;

    /** The flipbook made of it */
    FAssetId Flipbook;
};

// How animations are made of the rows of a sheet
struct MSTRUCT(DisplayName("Animations")) FSheetOptions final
{
    /** Which rows belong to one animation */
    MPROPERTY(EditAnywhere, DisplayName("Rows of an Animation"), Tooltip("The directions of each animation, in the order of its rows. You can change each row below"))
    ESheetOrder Order = ESheetOrder::OneRow;

    /** True when a side that has no row shows the other side mirrored */
    MPROPERTY(EditAnywhere, DisplayName("Mirror the Missing Side"), Tooltip("Left shows Right the other way around when the sheet has no row for it"))
    bool bMirror = true;

    /** How fast the flipbooks play */
    MPROPERTY(EditAnywhere, ClampMin(0.1f))
    float FramesPerSecond = 12.0f;

    /** The set that gets the animations; none makes a new one */
    MPROPERTY(EditAnywhere, DisplayName("Add To"), AssetType("AnimationSet"), Tooltip("The set that gets the animations. None makes a new one"))
    FAssetId Set;

    /** The layer that the sheet draws */
    MPROPERTY(EditAnywhere, Tooltip("What the sheet draws, such as Weapon. Empty for the whole character"))
    FString Layer;
};
