#include "Components/Data/Components.h"
#include "Sprites/MSpriteSheets.h"

#include <doctest/doctest.h>

TEST_CASE("Sprites: the pivot of the piece sits on the entity, also when the sprite is mirrored")
{
    FSpritePiece Piece;
    Piece.Size = FVector2(20.0f, 40.0f);
    Piece.Pivot = FVector2(0.25f, 1.0f);
    FSpriteComponent Sprite;
    Sprite.Size = FVector2(100.0f, 200.0f);

    // A pivot left of the middle and at the feet: the picture lies to the right and up
    FSpriteShape Shape = MSpriteSheets::MakeShape(Sprite, FVector::One(), &Piece, 2.0f);
    CHECK(Shape.Size == FVector2(100.0f, 200.0f));
    CHECK(Shape.Middle == FVector2(25.0f, -100.0f));
    Sprite.bMirror = true;
    Shape = MSpriteSheets::MakeShape(Sprite, FVector::One(), &Piece, 2.0f);
    CHECK(Shape.Size == FVector2(-100.0f, 200.0f));
    CHECK(Shape.Middle == FVector2(-25.0f, -100.0f));

    // A negative scale turns it back
    CHECK(MSpriteSheets::MakeShape(Sprite, FVector(-1.0f, 1.0f, 1.0f), &Piece, 2.0f).Middle == FVector2(25.0f, -100.0f));
}

TEST_CASE("Sprites: the piece sets the size when asked to, and the offset goes right and up")
{
    FSpritePiece Piece;
    Piece.Size = FVector2(20.0f, 40.0f);
    FSpriteComponent Sprite;
    Sprite.bSizeFromPiece = true;
    Sprite.Offset = FVector2(5.0f, 10.0f);
    const FSpriteShape Shape = MSpriteSheets::MakeShape(Sprite, FVector(2.0f, 1.0f, 1.0f), &Piece, 3.0f);
    CHECK(Shape.Size == FVector2(120.0f, 120.0f));
    CHECK(Shape.Middle == FVector2(10.0f, -10.0f));

    // The whole texture has no piece, so it keeps its own size
    CHECK(MSpriteSheets::MakeShape(Sprite, FVector::One(), nullptr, 3.0f).Size == FVector2(100.0f, 100.0f));
}
