#pragma once

#include "Core/CoreMinimal.h"

// What every view of a picture draws behind and around it
class WPicturesWidget final
{
public: // Functions
    WPicturesWidget() = delete;

    /** Draws a checker of two shades from Min to Max, so see-through parts of a picture show */
    static void DrawChecker(const class WUICanvasWidget& Canvas, FVector2 Min, FVector2 Max);

    /** Draws Piece of Texture so large that a pixel of it takes Scale points, with its pivot at Place, and mirrored left to right when bMirror */
    static void DrawPiece(const WUICanvasWidget& Canvas, const class ATextureAsset& Texture, const struct FSpritePiece& Piece, FVector2 Place, float Scale, bool bMirror = false,
        FColor Tint = FColor::White());

    /** Draws Sprite as the game shows it, with its entity at Place and Scale points per centimeter. False while its texture is not there yet */
    static bool DrawSprite(const WUICanvasWidget& Canvas, class MApplication& Application, const struct CSpriteComponent& Sprite, FVector2 Place, float Scale, FColor Tint = FColor::White());
};
