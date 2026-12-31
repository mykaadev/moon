#pragma once

#include "Core/CoreMinimal.h"

// The sprites of a 2D scene as MWorldRenderer::DrawFlat draws its tiles, its water and its effects among them: a game's own, or those that a
// tool shows
struct FFlatSprites final
{
    /** How many there are */
    int32 Count = 0;

    /** The draw order of one, by its index; never lower than that of the one before */
    TFunction<int32(int32 Index)> GetOrder;

    /** Draws Many of them from First on */
    TFunction<void(int32 First, int32 Many)> Draw;
};
