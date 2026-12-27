#include "Authoring/Packing/Libraries/LChunkPlanLibrary.h"

#include <doctest/doctest.h>

TEST_CASE("Chunks.Plan")
{
    // 0 the menu, 1 the forest of chunk 1, 2 the cave of chunk 2, 3 a tree, 4 its bark, 5 a stone of both, 6 what the code names, 7 and 8 use each other
    TArray<FChunkNode> Nodes;
    Nodes.SetNum(9);
    Nodes[1].Chunk = 1;
    Nodes[2].Chunk = 2;
    Nodes[0].Uses.Add(1);
    Nodes[1].Uses.Add(3);
    Nodes[1].Uses.Add(5);
    Nodes[1].Uses.Add(6);
    Nodes[2].Uses.Add(5);
    Nodes[3].Uses.Add(4);
    Nodes[6].bAlways = true;
    Nodes[7].Uses.Add(8);
    Nodes[8].Uses.Add(7);
    const TArray<int32> Owners = LChunkPlanLibrary::Make(Nodes);
    const int32 Expected[] = {IndexNone, 1, 2, 1, 1, IndexNone, IndexNone, IndexNone, IndexNone};
    for (int32 Index = 0; Index < 9; ++Index)
    {
        CHECK(Owners[Index] == Expected[Index]);
    }

    // What the stone uses goes to the base game with it, also when the forest found it first
    Nodes[5].Uses.Add(4);
    CHECK(LChunkPlanLibrary::Make(Nodes)[4] == IndexNone);
}
