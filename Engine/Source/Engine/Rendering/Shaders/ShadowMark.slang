// Marks the pages of the sun's shadow map that the camera sees, from the depth of the finished picture. The next
// frame draws them

import Common;
import ShadowPages;

struct FShadowMarkConstants
{
    FShadowPages* Pages;

    // The depth image, and which of the pixels in a square of Step each group looks at this frame
    uint Depth;
    uint Step;
    uint2 Offset;

    // The size of the view in pixels, and how many threads look past each of its edges
    uint2 Size;
    uint2 Margin;
    uint2 Unused;

    // Which way the eye looks, and half the picture's width and height one centimeter away
    float3 Forward;
    float NearClip;
    float3 Right;

    // How far shadows reach, in centimeters
    float Distance;
    float3 Up;

    // For a view without perspective, half of how deep it reaches; else 0
    float OrthographicDepth;
};

[[vk::push_constant]]
ConstantBuffer<FShadowMarkConstants> Constants;

// Marks the page of level Level that holds Position
void Mark(uint Level, float3 Position)
{
    FShadowPages* Pages = Constants.Pages;
    const int2 FromEye = int2(floor(GetShadowPlace(Pages, Level, Position)));
    if (!IsInSquare(FromEye))
    {
        return;
    }

    // Read first: most pixels find their page marked, and reading costs much less
    const uint Entry = GetShadowEntry(Level, Pages.Levels[Level].EyePage + FromEye);
    if (Pages.Marks[Entry] == 0)
    {
        Pages.Marks[Entry] = 1;
    }
}

[shader("compute")]
[numthreads(8, 8, 1)]
void MarkMain(uint3 Thread : SV_DispatchThreadID)
{
    // Past the edges it takes the depth at the edge: what a turn of the camera shows next is mostly as far away
    const int2 Pixel = (int2(Thread.xy) - int2(Constants.Margin)) * int(Constants.Step) + int2(Constants.Offset);
    const int2 Inside = clamp(Pixel, int2(0), int2(Constants.Size) - 1);
    const float Depth = DepthMaps[NonUniformResourceIndex(Constants.Depth)].Load(int3(Inside, 0));
    if (Depth <= 0.0)
    {
        return;
    }
    const float2 Corner = ((float2(Pixel) + 0.5) / float2(Constants.Size) * 2.0 - 1.0) * float2(1.0, -1.0);
    const float3 Aside = Constants.Right * Corner.x + Constants.Up * Corner.y;
    float3 Position;
    float Away;
    if (Constants.OrthographicDepth > 0.0)
    {
        const float Along = Constants.OrthographicDepth * (1.0 - 2.0 * Depth);
        Position = Constants.Forward * Along + Aside;
        Away = abs(Along) * 2.0;
    }
    else
    {
        Away = Constants.NearClip / Depth;
        Position = (Constants.Forward + Aside) * Away;
    }
    if (Away >= Constants.Distance)
    {
        return;
    }
    FShadowPages* Pages = Constants.Pages;
    const float Level = GetShadowLevel(Pages, Position, Pages.State->NextBias);
    const uint Sharp = uint(Level);
    Mark(Sharp, Position);
    if (Level - float(Sharp) > 1.0 - ShadowLevelBlend && Sharp + 1 < Pages.LevelCount)
    {
        Mark(Sharp + 1, Position);
    }
}
