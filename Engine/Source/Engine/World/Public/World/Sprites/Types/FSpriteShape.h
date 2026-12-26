#pragma once

#include "Core/CoreMinimal.h"

// Where the picture of a sprite lies and how large it is, the same for the game, the editor and thumbnails
struct FSpriteShape final
{
    /** The piece of the texture that it shows, or null for the whole texture */
    const struct FSpritePiece* Piece = nullptr;

    /** Its size in centimeters, with the scale of its entity; a negative number shows it mirrored that way */
    FVector2 Size;

    /** How far right and down its middle is from its entity, in centimeters */
    FVector2 Middle;
};
