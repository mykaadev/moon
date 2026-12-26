#include "Core/CoreMinimal.h"
#include "Core/Math/Libraries/LPolygonsLibrary.h"

#include <doctest/doctest.h>

TEST_CASE("An outline that bends inward is filled, whichever way it turns")
{
    const TArray<FVector2> Outline = {FVector2(0.0f, 0.0f), FVector2(3.0f, 0.0f), FVector2(3.0f, 1.0f), FVector2(1.0f, 1.0f),
        FVector2(1.0f, 3.0f), FVector2(0.0f, 3.0f)};
    TArray<FVector2> Turned;
    for (const FVector2 Point : Outline)
    {
        Turned.Insert(Point, 0);
    }
    CHECK(LPolygonsLibrary::GetArea(Outline) == doctest::Approx(5.0f));
    CHECK(LPolygonsLibrary::GetArea(Turned) == doctest::Approx(-5.0f));
    for (const TArray<FVector2>& Points : {Outline, Turned})
    {
        const TArray<uint32> Triangles = LPolygonsLibrary::Fill(Points);
        CHECK(Triangles.Num() == 4 * 3);
        float Area = 0.0f;
        for (int32 Index = 0; Index + 2 < Triangles.Num(); Index += 3)
        {
            const TArray<FVector2> Triangle = {Points[static_cast<int32>(Triangles[Index])],
                Points[static_cast<int32>(Triangles[Index + 1])], Points[static_cast<int32>(Triangles[Index + 2])]};
            CHECK(LPolygonsLibrary::GetArea(Triangle) < 0.0f);
            Area += LPolygonsLibrary::GetArea(Triangle);
        }
        CHECK(Area == doctest::Approx(-5.0f));
        CHECK(LPolygonsLibrary::IsInside(Points, FVector2(0.5f, 2.0f)));
        CHECK(!LPolygonsLibrary::IsInside(Points, FVector2(2.0f, 2.0f)));
        CHECK(!LPolygonsLibrary::CrossesItself(Points));
    }
    const TArray<FVector2> Bow = {FVector2(0.0f, 0.0f), FVector2(1.0f, 1.0f), FVector2(1.0f, 0.0f), FVector2(0.0f, 1.0f)};
    CHECK(LPolygonsLibrary::CrossesItself(Bow));
}
