#include "Rendering/MStaticMesh.h"

#include <doctest/doctest.h>

TEST_CASE("A mesh's level of detail halves the size on screen it is drawn below, level by level")
{
    CHECK(MStaticMesh::ChooseLod(1.0f, 0.0f, 4) == 0);
    CHECK(MStaticMesh::ChooseLod(0.3f, 0.0f, 4) == 0);
    CHECK(MStaticMesh::ChooseLod(0.2f, 0.0f, 4) == 1);
    CHECK(MStaticMesh::ChooseLod(0.1f, 0.0f, 4) == 2);
    CHECK(MStaticMesh::ChooseLod(0.05f, 0.0f, 4) == 3);

    // Past the simplest level it stays there, and a mesh with one level always draws it
    CHECK(MStaticMesh::ChooseLod(0.001f, 0.0f, 4) == 3);
    CHECK(MStaticMesh::ChooseLod(0.001f, 0.0f, 1) == 0);
}

TEST_CASE("The level of detail bias moves each switch by a factor of two per step")
{
    // 0.2 is level 1 without bias; at a bias of 1 every switch happens at twice the size
    CHECK(MStaticMesh::ChooseLod(0.2f, 1.0f, 4) == 2);
    CHECK(MStaticMesh::ChooseLod(0.2f, -1.0f, 4) == 0);
    CHECK(MStaticMesh::ChooseLod(0.1f, -1.0f, 4) == 1);

    // A large negative bias keeps the full mesh everywhere
    CHECK(MStaticMesh::ChooseLod(0.0001f, -20.0f, 4) == 0);
}
