#pragma once

#include "CoreMinimal.h"

// What every view of a picture draws behind and around it
class SPictures final
{
public: // Functions
    SPictures() = delete;

    /** Draws a checker of two shades from Min to Max, so see-through parts of a picture show */
    static void DrawChecker(const class SUICanvas& Canvas, FVector2 Min, FVector2 Max);

    /** Draws Piece of Texture so large that a pixel of it takes Scale points, with its pivot at Place, and mirrored left to right when bMirror */
    static void DrawPiece(const SUICanvas& Canvas, const class MTexture& Texture, const struct FSpritePiece& Piece, FVector2 Place, float Scale, bool bMirror = false,
        FColor Tint = FColor::White());

    /** Draws Sprite as the game shows it, with its entity at Place and Scale points per centimeter. False while its texture is not there yet */
    static bool DrawSprite(const SUICanvas& Canvas, class MApplication& Application, const struct FSpriteComponent& Sprite, FVector2 Place, float Scale, FColor Tint = FColor::White());
};
