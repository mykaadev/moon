#pragma once

#include "Assets/Types/FAssetId.h"
#include "Assets/Types/FAssetsAssetTypes.h"
#include "Core/CoreMinimal.h"

// One piece of a picture, which a sprite shows by its name
struct MSTRUCT(DisplayName("Piece")) FSpritePiece final
{
    /** The name that sprites and flipbooks pick it by */
    MPROPERTY(EditAnywhere, Tooltip("Sprites and flipbooks pick it by this name, so pick it again in them after a change"))
    FString Name;

    /** Its top left corner on the picture, in pixels */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), Units("px"))
    FVector2 Position;

    /** Its size, in pixels */
    MPROPERTY(EditAnywhere, ClampMin(1.0f), Units("px"))
    FVector2 Size = FVector2(1.0f, 1.0f);

    /** The point that sits on the entity: 0, 0 is the top left corner and 1, 1 the bottom right */
    MPROPERTY(EditAnywhere, Tooltip("The point that sits on the entity: 0, 0 is the top left corner and 1, 1 the bottom right"))
    FVector2 Pivot = FVector2(0.5f, 0.5f);
};

// How sprites use a picture, saved in its asset file under [Sprites]
struct MSTRUCT(DisplayName("Sprites")) FSpriteSheet final
{
    /** How large a pixel is in the world, in centimeters, for a sprite that is placed */
    MPROPERTY(EditAnywhere, DisplayName("Size of a Pixel"), ClampMin(0.001f), Units("cm"),
        Tooltip("How large a pixel is in the world. A sprite gets its size from it when you place it"))
    float PixelSize = 1.0f;

    /** The bumps of what it shows, a texture with the same layout; the lights of a 2D scene then shade each side of them */
    MPROPERTY(EditAnywhere, AssetType(FAssetsAssetTypes::Texture),
        Tooltip("The bumps of what it shows: a normal map with the same layout, whose green points up. The lights of a 2D scene then shade each side of them"))
    FAssetId NormalMap;

    /** The pieces that the picture is cut into */
    MPROPERTY()
    TArray<FSpritePiece> Pieces;
};
