#pragma once

#include "Assets/Types/FAssetId.h"
#include "Assets/Types/FAssetsAssetTypes.h"
#include "Core/CoreMinimal.h"

// A picture drawn flat on the scene's plane at the entity's world transform
struct CSpriteComponent final
{
    /** The texture, an asset id */
    MPROPERTY(EditAnywhere, AssetType(FAssetsAssetTypes::Texture))
    FAssetId Texture;

    /** The piece of the texture that it shows, by name; empty for the whole texture */
    MPROPERTY(EditAnywhere, Options("SpritePieces"), Tooltip("The piece of the texture that it shows. Open the texture to cut it into pieces"))
    FString Piece;

    /** The size in centimeters: X is texture width, Y is texture height */
    MPROPERTY(EditAnywhere, Units("cm"), EditCondition("!bSizeFromPiece"), ClampMin(0.0f))
    FVector2 Size = FVector2(100.0f, 100.0f);

    /** True when a piece sets the size: its pixels times the Size of a Pixel of the texture. So a flipbook keeps its shape when its frames differ */
    MPROPERTY(EditAnywhere, DisplayName("Size From Piece"),
        Tooltip("The size follows the piece that it shows, by the Size of a Pixel of the texture. A sprite of a whole texture keeps its Size"))
    bool bSizeFromPiece = false;

    /** Moves the picture away from the entity, in centimeters: X to the right and Y up */
    MPROPERTY(EditAnywhere, Advanced, Units("cm"), Tooltip("Moves the picture away from the entity: X to the right and Y up"))
    FVector2 Offset;

    /** True to show the picture the other way around, left to right, around the pivot of its piece */
    MPROPERTY(EditAnywhere, Tooltip("Shows the picture the other way around, left to right, around the pivot of its piece"))
    bool bMirror = false;

    /** Multiplies the texture's colors */
    MPROPERTY(EditAnywhere)
    FColor Tint = FColor::White();

    /** True when the lights of a 2D scene light it; false for what shines by itself, such as a lamp or a sign */
    MPROPERTY(EditAnywhere, Tooltip("The lights of the scene light it. Off for what shines by itself, such as a lamp, a sign or a fire"))
    bool bLit = true;

    /** Sprites with a higher draw order are drawn on top */
    MPROPERTY(EditAnywhere)
    int32 DrawOrder = 0;

    /** True to draw it as one with the sprite of its parent. DrawOrder then counts only among them: the parent is 0 */
    MPROPERTY(EditAnywhere, Advanced,
        Tooltip("Draws it as one with the sprite of its parent, such as a weapon in a hand. Draw Order then counts only among them: below 0 is behind the parent"))
    bool bWithParent = false;

    /** False to hide the sprite without removing it */
    MPROPERTY(EditAnywhere)
    bool bVisible = true;
};
