#include "Assets/Materials/Types/MaterialsTypes.h"
#include "Rendering/Libraries/LWindFieldLibrary.h"

#include <doctest/doctest.h>

TEST_CASE("What sways has a farthest reach, which grows with its length, and what stands still has none")
{
    CHECK(LWindFieldLibrary::GetFarthest(FWindSway(), 500.0f) == 0.0f);

    FWindSway Tree;
    Tree.Bend = 2.0f;
    CHECK(LWindFieldLibrary::GetFarthest(Tree, 500.0f) == doctest::Approx(600.0f));
    CHECK(LWindFieldLibrary::GetFarthest(Tree, 1000.0f) == doctest::Approx(1200.0f));
}
