// Sorts the pixels that show materials made of nodes by the material's shader, so that each shader then works out only
// its own pixels, each of them once

import GraphPixels;
import Instance;
import MeshSurface;
import ShownSurface;

// The shader of the material that the pixel at Place shows; 0 for none
uint FindGraph(uint2 Place)
{
    if (any(float2(Place) >= Draw.Scene.PictureSize))
    {
        return 0;
    }
    const uint2 Packed = GetPacked(float2(Place) + 0.5);
    return Packed.x != 0 ? GetGraph(Packed) : 0;
}

// Counts the pixels of each shader
[shader("compute")]
[numthreads(8, 8, 1)]
void CountMain(uint3 Place : SV_DispatchThreadID)
{
    // Pixels side by side mostly show the same, so those of one shader are added at once
    const uint Graph = FindGraph(Place.xy);
    bool bLeft = Graph != 0;
    while (bLeft)
    {
        const uint First = WaveReadLaneFirst(Graph);
        if (Graph == First)
        {
            const uint Count = WaveActiveCountBits(true);
            if (WaveIsFirstLane())
            {
                InterlockedAdd(Draw.Graphs.Counts[First], Count);
            }
            bLeft = false;
        }
    }
}

// Gives each shader its part of the list, and as many groups of threads as its pixels need
[shader("compute")]
[numthreads(1, 1, 1)]
void OffsetMain()
{
    FGraphPixels* Graphs = Draw.Graphs;
    uint Sum = 0;
    for (uint Graph = 0; Graph < MaxGraphs; ++Graph)
    {
        const uint Count = Graphs.Counts[Graph];
        const uint Groups = (Count + GraphGroupSize - 1) / GraphGroupSize;
        Graphs.Dispatches[Graph] = uint4(min(Groups, GraphRowGroups), (Groups + GraphRowGroups - 1) / GraphRowGroups, 1, 0);
        Graphs.Firsts[Graph] = Sum;
        Graphs.Ends[Graph] = Sum;
        Sum += Count;
    }
}

// Puts each pixel into the part of its shader
[shader("compute")]
[numthreads(8, 8, 1)]
void PlaceMain(uint3 Place : SV_DispatchThreadID)
{
    const uint Graph = FindGraph(Place.xy);
    bool bLeft = Graph != 0;
    while (bLeft)
    {
        const uint First = WaveReadLaneFirst(Graph);
        if (Graph == First)
        {
            const uint Count = WaveActiveCountBits(true);
            const uint Before = WavePrefixCountBits(true);
            uint Start = 0;
            if (WaveIsFirstLane())
            {
                InterlockedAdd(Draw.Graphs.Ends[First], Count, Start);
            }
            GetPlaces(Draw.Graphs)[WaveReadLaneFirst(Start) + Before] = PackPlace(Place.xy);
            bLeft = false;
        }
    }
}
