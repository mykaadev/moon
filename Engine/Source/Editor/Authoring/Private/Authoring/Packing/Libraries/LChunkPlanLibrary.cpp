#include "Authoring/Packing/Libraries/LChunkPlanLibrary.h"

// What nothing was found to use yet
static constexpr int32 Nobody = -2;

void LChunkPlanLibrary::Spread(const TArray<FChunkNode>& Nodes, int32 Start, int32 Owner, TArray<int32>& Owners)
{
    TArray<int32> Open;
    Open.Add(Start);
    while (!Open.IsEmpty())
    {
        const int32 Node = Open.Pop();
        for (const int32 Used : Nodes[Node].Uses)
        {
            // What a chunk takes by name stays there, whoever uses it
            if (Nodes[Used].Chunk != IndexNone || Owners[Used] == Owner || Owners[Used] == IndexNone)
            {
                continue;
            }
            const bool bShared = Owners[Used] != Nobody && Owners[Used] != Owner;
            Owners[Used] = bShared ? IndexNone : Owner;
            if (bShared && Owner != IndexNone)
            {
                Spread(Nodes, Used, IndexNone, Owners);
            }
            else
            {
                Open.Add(Used);
            }
        }
    }
}

TArray<int32> LChunkPlanLibrary::Make(const TArray<FChunkNode>& Nodes)
{
    TArray<int32> Owners;
    TArray<uint8> Used;
    Used.SetNum(Nodes.Num(), 0);
    for (int32 Index = 0; Index < Nodes.Num(); ++Index)
    {
        Owners.Add(Nodes[Index].Chunk != IndexNone ? Nodes[Index].Chunk : Nobody);
        for (const int32 Each : Nodes[Index].Uses)
        {
            Used[Each] = Used[Each] != 0 || Each != Index ? 1 : 0;
        }
    }

    // The base game has what the game always needs and what nothing uses, such as the other scenes, with all below them
    for (int32 Index = 0; Index < Nodes.Num(); ++Index)
    {
        if (Nodes[Index].Chunk == IndexNone && (Nodes[Index].bAlways || Used[Index] == 0))
        {
            Owners[Index] = IndexNone;
            Spread(Nodes, Index, IndexNone, Owners);
        }
    }
    for (int32 Index = 0; Index < Nodes.Num(); ++Index)
    {
        if (Nodes[Index].Chunk != IndexNone)
        {
            Spread(Nodes, Index, Nodes[Index].Chunk, Owners);
        }
    }

    // Assets that only use each other
    for (int32& Owner : Owners)
    {
        Owner = Owner == Nobody ? IndexNone : Owner;
    }
    return Owners;
}
