#include "World/Components/CSpriteComponent.h"
#include "World/Objects/MWorld.h"
#include "World/Sprites/Libraries/LSpriteOrdersLibrary.h"
#include "World/Sprites/Subsystems/SSpriteSheetsSubsystem.h"

#include <doctest/doctest.h>

TEST_CASE("Sprites: the pivot of the piece sits on the entity, also when the sprite is mirrored")
{
    FSpritePiece Piece;
    Piece.Size = FVector2(20.0f, 40.0f);
    Piece.Pivot = FVector2(0.25f, 1.0f);
    CSpriteComponent Sprite;
    Sprite.Size = FVector2(100.0f, 200.0f);

    // A pivot left of the middle and at the feet: the picture lies to the right and up
    FSpriteShape Shape = SSpriteSheetsSubsystem::MakeShape(Sprite, FVector::One(), &Piece, 2.0f);
    CHECK(Shape.Size == FVector2(100.0f, 200.0f));
    CHECK(Shape.Middle == FVector2(25.0f, -100.0f));
    Sprite.bMirror = true;
    Shape = SSpriteSheetsSubsystem::MakeShape(Sprite, FVector::One(), &Piece, 2.0f);
    CHECK(Shape.Size == FVector2(-100.0f, 200.0f));
    CHECK(Shape.Middle == FVector2(-25.0f, -100.0f));

    // A negative scale turns it back
    CHECK(SSpriteSheetsSubsystem::MakeShape(Sprite, FVector(-1.0f, 1.0f, 1.0f), &Piece, 2.0f).Middle == FVector2(25.0f, -100.0f));
}

TEST_CASE("Sprites: the piece sets the size when asked to, and the offset goes right and up")
{
    FSpritePiece Piece;
    Piece.Size = FVector2(20.0f, 40.0f);
    CSpriteComponent Sprite;
    Sprite.bSizeFromPiece = true;
    Sprite.Offset = FVector2(5.0f, 10.0f);
    const FSpriteShape Shape = SSpriteSheetsSubsystem::MakeShape(Sprite, FVector(2.0f, 1.0f, 1.0f), &Piece, 3.0f);
    CHECK(Shape.Size == FVector2(120.0f, 120.0f));
    CHECK(Shape.Middle == FVector2(10.0f, -10.0f));

    // The whole texture has no piece, so it keeps its own size
    CHECK(SSpriteSheetsSubsystem::MakeShape(Sprite, FVector::One(), nullptr, 3.0f).Size == FVector2(100.0f, 100.0f));
}

TEST_CASE("Sprites: a sprite with its parent is drawn as one with it")
{
    const TUniquePtr<MWorld> World = MWorld::Create();
    const auto Make = [&World](FStringView Name, int32 DrawOrder)
    {
        const FEntity Entity = World->CreateEntity(Name);
        Entity.AddComponent<CSpriteComponent>().DrawOrder = DrawOrder;
        return Entity;
    };
    const auto MakePart = [&Make](FEntity Parent, int32 DrawOrder)
    {
        const FEntity Part = Make("Part", DrawOrder);
        Part.EditComponent<CSpriteComponent>().bWithParent = true;
        REQUIRE(Part.SetParent(Parent));
        return Part;
    };
    const auto IsBehind = [](FEntity Left, FEntity Right)
    {
        return LSpriteOrdersLibrary::IsDrawnBefore(
            LSpriteOrdersLibrary::Make(Left, Left.GetComponent<CSpriteComponent>()), LSpriteOrdersLibrary::Make(Right, Right.GetComponent<CSpriteComponent>()));
    };
    const FEntity First = Make("First", 5);
    const FEntity Second = Make("Second", 5);
    const FEntity Tree = Make("Tree", 6);
    const FEntity Arm = MakePart(First, 2);
    const FEntity Cape = MakePart(First, -1);
    const FEntity Ring = MakePart(Arm, 3);

    // Around the first, and all of it behind the second
    CHECK(IsBehind(Cape, First));
    CHECK(IsBehind(First, Arm));
    CHECK(IsBehind(Arm, Ring));
    CHECK(IsBehind(Ring, Second));
    CHECK_FALSE(IsBehind(Second, Arm));

    // Its own order does not take it in front of what covers its parent
    CHECK(IsBehind(Ring, Tree));

    // A parent without a sprite leaves it alone
    const FEntity Loose = MakePart(World->CreateEntity("Empty"), 7);
    CHECK(IsBehind(Tree, Loose));
}
