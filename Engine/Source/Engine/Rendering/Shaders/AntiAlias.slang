// Smooths edges over time: each frame draws the scene a part of a pixel aside, and is blended into the frames before

import Common;
import Lighting;

struct FAntiAliasConstants
{
    FSceneConstants* Scene;
    FExposure* Exposure;

    // The ray through the middle of the picture, and from there to its right and top edge
    float3 Forward;

    // The images of this frame: the scene's light, its depth, and how far each pixel moved
    uint Light;
    float3 Right;
    uint Depth;
    float3 Up;
    uint Velocity;

    // The picture that last frame left, and which of its pixels show something thin
    uint History;
    uint Thin;

    // How bright each tile of the picture was drawn in this frame and the last, and how much that changed, in powers of two
    uint Tiles;
    uint LastTiles;

    // The share of this frame in the new picture; 1 for a view that starts anew
    float Share;

    // How far the near plane is from the eye, in centimeters
    float NearClip;
};

[[vk::push_constant]]
ConstantBuffer<FAntiAliasConstants> Constants;

// How many standard deviations around their mean the colors around a pixel allow its history to be: where the picture
// moves a pixel or more, and where it stands still, so the history is the better guess
static const float AllowedSpread = 1.5;
static const float AllowedSpreadStill = 3.0;

// The least share of this frame where the picture moves a pixel or more; what stands still can take in more frames
static const float MovingShare = 0.1;

// The least spread of a color's hue, as a share of that of its brightness
static const float LeastHueSpread = 0.25;

// The least spread of the cover: a few steps of the image that holds it, so that what is solid stays so after rounding
static const float LeastCoverSpread = 0.002;

// How much brighter or darker than its neighbors something thin is, as a share
static const float ThinContrast = 0.05;

// The mark of something thin: how much it grows in a frame that shows it and fades in every frame, how much more for
// each pixel that it moved, and from where on the pixel keeps its history. A shadow that passes by shows only once or
// twice, which is not enough
static const float ThinGrowth = 0.3;
static const float ThinFade = 0.05;
static const float ThinFadePerPixel = 0.1;
static const float ThinEnough = 0.8;

// The width of a tile in pixels, how many times it is read across, and the least brightness that counts in one: pixels that are black say nothing about the light
static const uint TileSize = 32;
static const uint TileReads = 8;
static const float LeastTileLight = 1e-3;

// From how large a change on, in powers of two, the light of all tiles around a pixel counts as another light; from twice that on it counts fully
static const float LeastLightChange = 0.1;

// How much of the depth of something thin that moves by itself its neighbors have at most: they lie behind it
static const float BehindThin = 0.99;

// From how many pixels a frame on something counts as moving by itself. A body that could move may lie still
static const float LeastOwnSpeed = 0.05;

// What the pixels around one say about it
struct FAround
{
    // The color of the pixel itself. It is a point inside the pixel, so an average over the shifts fills the pixel
    float4 Color;

    // The mean of their colors, and how far they spread
    float4 Mean;
    float4 Spread;

    // Which of them is nearest to the eye, and its depth
    int2 Nearest;
    float Depth;

    // The opacity of the pixel itself. Above 1 it says how much the pixel counts for the exposure
    float Opacity;

    // Whether the pixel shows something thinner than a pixel, which the next frame may miss
    bool bThin;
};

// The picture before this frame at one pixel, as far as it can be kept
struct FKept
{
    // Its color, moved into what the pixels around allow
    float4 Color;

    // How far it was moved, and whether there is any
    float Moved;
    bool bAny;

    // How many pixels it moved since last frame
    float Speed;

    // How surely something thin is there, from 0 to 1
    float Thin;
};

// One triangle that covers the picture
[shader("vertex")]
FScreenOutput VertexMain(uint Vertex : SV_VertexID)
{
    return ScreenTriangle(Vertex);
}

// Light as it is averaged: bright light counts less, so one bright point does not flicker. Cover is in its alpha
float4 Pack(float4 Light)
{
    const float Cover = saturate(Light.a);
    return float4(Light.rgb * (Cover / max(Cover + max(Light.r, max(Light.g, Light.b)), 1e-5)), Cover);
}

// What Pack was given
float4 Unpack(float4 Packed)
{
    const float Cover = saturate(Packed.a);
    const float3 Color = saturate(Packed.rgb / max(Cover, 1e-3));
    return float4(Color * (Cover / max(1.0 - max(Color.r, max(Color.g, Color.b)), 1e-5)), Packed.a);
}

// Brightness, and how orange and how green a color is: colors along an edge lie closer to a line in these
float4 ToBrightness(float4 Color)
{
    return float4(dot(Color.rgb, float3(0.25, 0.5, 0.25)), 0.5 * (Color.r - Color.b),
                  0.5 * Color.g - 0.25 * (Color.r + Color.b), Color.a);
}

// What ToBrightness was given
float4 FromBrightness(float4 Color)
{
    const float Rest = Color.x - Color.z;
    return float4(Rest + Color.y, Color.x + Color.z, Rest - Color.y, Color.a);
}

// Whether the middle of nine pixels, by row, is on something thin: brighter or darker than both its neighbors on
// opposite sides, and on no square of four that look the same. The edge of something wide lies between its neighbors
bool IsThin(float Brightness[9])
{
    const float Middle = Brightness[4];
    const float Least = ThinContrast * max(Middle, 0.05);
    bool bRidge = false;
    for (uint Side = 0; Side < 4; ++Side)
    {
        const float First = Brightness[Side] - Middle;
        const float Second = Brightness[8 - Side] - Middle;
        bRidge = bRidge || (First * Second > 0.0 && min(abs(First), abs(Second)) > Least);
    }
    if (!bRidge)
    {
        return false;
    }
    uint Same = 0;
    for (uint Index = 0; Index < 9; ++Index)
    {
        Same |= abs(Brightness[Index] - Middle) <= Least ? 1u << Index : 0u;
    }
    static const uint Squares[4] = { 0x01Bu, 0x036u, 0x0D8u, 0x1B0u };
    for (uint Square = 0; Square < 4; ++Square)
    {
        if ((Same & Squares[Square]) == Squares[Square])
        {
            return false;
        }
    }
    return true;
}

// Looks at the nine pixels around Pixel
FAround LookAround(int2 Pixel, int2 Last)
{
    FAround Around;
    Around.Color = 0.0;
    Around.Nearest = Pixel;
    Around.Depth = -1.0;
    Around.Opacity = 0.0;
    float4 Sum = 0.0;
    float4 Squares = 0.0;
    float Brightness[9];
    for (int Y = -1; Y <= 1; ++Y)
    {
        for (int X = -1; X <= 1; ++X)
        {
            const int2 Place = clamp(Pixel + int2(X, Y), int2(0), Last);
            const float4 Light = Textures[NonUniformResourceIndex(Constants.Light)].Load(int3(Place, 0));
            const float4 Color = ToBrightness(Pack(Light));
            Brightness[(Y + 1) * 3 + X + 1] = Color.x;
            if (X == 0 && Y == 0)
            {
                Around.Color = Color;
                Around.Opacity = Light.a;
            }
            Sum += Color;
            Squares += Color * Color;

            // The middle and the corners are enough to find an edge
            if (((X + Y) & 1) == 0)
            {
                const float Depth = DepthMaps[NonUniformResourceIndex(Constants.Depth)].Load(int3(Place, 0));
                if (Depth > Around.Depth)
                {
                    Around.Depth = Depth;
                    Around.Nearest = Place;
                }
            }
        }
    }
    Around.bThin = IsThin(Brightness);
    Around.Mean = Sum / 9.0;
    Around.Spread = sqrt(max(Squares / 9.0 - Around.Mean * Around.Mean, 0.0));

    // On an edge between two grays, a faint tint must not count as another color
    Around.Spread.yz = max(Around.Spread.yz, Around.Spread.x * LeastHueSpread);
    Around.Spread.w = max(Around.Spread.w, LeastCoverSpread);
    return Around;
}

// How far what stands still at the nearest pixel moved on the picture since last frame, in pixels: as the view does. The
// sky, of depth 0, is so far that only turning moves it
float2 GetViewVelocity(FAround Around)
{
    FSceneConstants* Scene = Constants.Scene;
    const float2 Place = float2(Around.Nearest) + 0.5 - Scene.Shift;
    const float2 Corner = (Place / Scene.PictureSize * 2.0 - 1.0) * float2(1.0, -1.0);
    const float3 Ray = Constants.Forward + Constants.Right * Corner.x + Constants.Up * Corner.y;
    const float4 Point = float4(Ray * Constants.NearClip + Scene.EyeMoved * Around.Depth, Around.Depth);
    const float4 Before = Transform(Scene.LastViewProjection, Point);
    return Before.w > 0.0 ? Place - (Before.xy / Before.w * 0.5 + 0.5) * Scene.PictureSize : float2(1e6);
}

// Whether something that moves by itself is at the nearest pixel. Its velocity is in Drawn then
bool IsMoving(FAround Around, out float2 Drawn)
{
    Drawn = Textures[NonUniformResourceIndex(Constants.Velocity)].Load(int3(Around.Nearest, 0)).rg;
    return Around.Depth > 0.0 && Drawn.x != OnlyViewMoved;
}

// How far what the picture shows there moved since last frame, in pixels. An edge moves as what is in front of it does
float2 GetVelocity(FAround Around)
{
    float2 Drawn;
    return IsMoving(Around, Drawn) ? Drawn : GetViewVelocity(Around);
}

// Whether the pixel shows something thin whose past is worth keeping. The bright rim of an arm looks like a wire too, and
// its past would stay as an outline where the arm was, so what moves by itself must have what is behind it on both sides
bool IsThinHere(int2 Pixel, int2 Last, FAround Around)
{
    float2 Drawn;
    if (!Around.bThin || !IsMoving(Around, Drawn) || length(Drawn - GetViewVelocity(Around)) < LeastOwnSpeed)
    {
        return Around.bThin;
    }
    const uint Depths = NonUniformResourceIndex(Constants.Depth);
    const float Behind = DepthMaps[Depths].Load(int3(Pixel, 0)) * BehindThin;
    static const int2 Sides[4] = { int2(1, 0), int2(0, 1), int2(1, 1), int2(1, -1) };
    for (uint Side = 0; Side < 4; ++Side)
    {
        const float First = DepthMaps[Depths].Load(int3(clamp(Pixel - Sides[Side], int2(0), Last), 0));
        const float Second = DepthMaps[Depths].Load(int3(clamp(Pixel + Sides[Side], int2(0), Last), 0));
        if (max(First, Second) < Behind)
        {
            return true;
        }
    }
    return false;
}

// The history at Pixel, between its pixels, by a curve through sixteen of them that keeps it sharp
float4 ReadHistory(float2 Pixel, float2 Size)
{
    const float2 Middle = floor(Pixel - 0.5) + 0.5;
    const float2 Part = Pixel - Middle;
    const float2 Weight0 = Part * (-0.5 + Part * (1.0 - 0.5 * Part));
    const float2 Weight1 = 1.0 + Part * Part * (-2.5 + 1.5 * Part);
    const float2 Weight2 = Part * (0.5 + Part * (2.0 - 1.5 * Part));
    const float2 Weight3 = Part * Part * (-0.5 + 0.5 * Part);
    const float2 Weight12 = Weight1 + Weight2;
    const float2 Place0 = (Middle - 1.0) / Size;
    const float2 Place3 = (Middle + 2.0) / Size;
    const float2 Place12 = (Middle + Weight2 / Weight12) / Size;

    // The corners count almost nothing, so they are left out and the rest makes up for them
    Sampler2D History = Textures[NonUniformResourceIndex(Constants.History)];
    if (all(abs(Pixel - round(Pixel - 0.5) - 0.5) < 0.004))
    {
        // Nothing moved, so the pixel is read as it is
        return History.Load(int3(int2(Pixel), 0));
    }
    float4 Color = History.SampleLevel(Place12, 0.0) * (Weight12.x * Weight12.y);
    Color += History.SampleLevel(float2(Place12.x, Place0.y), 0.0) * (Weight12.x * Weight0.y);
    Color += History.SampleLevel(float2(Place0.x, Place12.y), 0.0) * (Weight0.x * Weight12.y);
    Color += History.SampleLevel(float2(Place3.x, Place12.y), 0.0) * (Weight3.x * Weight12.y);
    Color += History.SampleLevel(float2(Place12.x, Place3.y), 0.0) * (Weight12.x * Weight3.y);
    const float Total = Weight12.x * Weight12.y + Weight12.x * (Weight0.y + Weight3.y)
                        + Weight12.y * (Weight0.x + Weight3.x);
    return max(Color / Total, 0.0);
}

// How much brighter the light around Pixel is than last frame, as a factor. Something that comes or goes changes some of the tiles around it,
// and another light changes all of them the same way
float GetLightChange(float2 Pixel)
{
    static const int2 Cross[5] = { int2(0, 0), int2(-1, 0), int2(1, 0), int2(0, -1), int2(0, 1) };
    const float2 Tiles = ceil(Constants.Scene.PictureSize / TileSize);
    float Least = 100.0;
    float Most = -100.0;
    for (uint Index = 0; Index < 5; ++Index)
    {
        const int2 Tile = clamp(int2(Pixel / TileSize) + Cross[Index], int2(0), int2(Tiles) - 1);
        const float Change = Textures[NonUniformResourceIndex(Constants.Tiles)].Load(int3(Tile, 0)).g;
        Least = min(Least, Change);
        Most = max(Most, Change);
    }
    const float Agreed = max(Least, -Most);
    if (Agreed <= LeastLightChange)
    {
        return 1.0;
    }
    const float Change = Textures[NonUniformResourceIndex(Constants.Tiles)].SampleLevel(Pixel / (Tiles * TileSize), 0.0).g;
    return exp2(Change * saturate(Agreed / LeastLightChange - 1.0));
}

// What of the history still holds at the middle of Pixel
FKept GetKept(float2 Pixel, FAround Around)
{
    FKept Kept;
    Kept.Color = Around.Color;
    Kept.Moved = 0.0;
    const float2 Size = Constants.Scene.PictureSize;
    Kept.Thin = IsThinHere(int2(Pixel), int2(Size) - 1, Around) ? ThinGrowth : 0.0;
    const float2 Velocity = GetVelocity(Around);
    const float2 Before = Pixel - Velocity;
    Kept.Speed = length(Velocity);
    Kept.bAny = Constants.Share < 1.0 && all(Before >= 0.0) && all(Before <= Size);
    if (!Kept.bAny)
    {
        return Kept;
    }

    // The history was exposed as last frame was. Something thin that this frame missed is still there, in the light of this frame
    const float Thin = Textures[NonUniformResourceIndex(Constants.Thin)].SampleLevel(Before / Size, 0.0).r;
    const bool bKeepsThin = Thin > ThinEnough;
    float4 History = ReadHistory(Before, Size);
    History.rgb *= Constants.Exposure.Scale * (bKeepsThin ? GetLightChange(Pixel) : 1.0);
    const float4 Color = ToBrightness(Pack(History));

    // Moved straight toward the mean, until it is within what the pixels around allow
    const float4 Away = Color - Around.Mean;
    const float Allowance = lerp(AllowedSpreadStill, AllowedSpread, min(Kept.Speed, 1.0));
    const float4 Units = abs(Away) / max(Around.Spread * Allowance, 1e-4);
    const float Most = max(max(Units.x, Units.y), max(Units.z, Units.w));
    const float4 Allowed = Most > 1.0 ? Around.Mean + Away / Most : Color;

    Kept.Color = bKeepsThin ? Color : Allowed;
    Kept.Thin = saturate(Kept.Thin + Thin - ThinFade - ThinFadePerPixel * Kept.Speed);
    Kept.Moved = length(Kept.Color.xyz - Color.xyz);
    return Kept;
}

// The mean brightness of a tile of the picture, and how much it changed since last frame, in powers of two. The mean of the powers keeps one very
// bright point from outweighing the rest
[shader("fragment")]
float2 TilesMain(FScreenOutput Input) : SV_Target
{
    const float2 First = floor(Input.Position.xy) * TileSize;
    const float2 Size = Constants.Scene.PictureSize;
    float Sum = 0.0;
    for (uint Index = 0; Index < TileReads * TileReads; ++Index)
    {
        // Each read lies between four pixels and gives their mean
        const float2 Place = First + (float2(Index % TileReads, Index / TileReads) + 0.5) * (TileSize / TileReads);
        const float4 Light = Textures[NonUniformResourceIndex(Constants.Light)].SampleLevel(min(Place, Size - 1.0) / Size, 0.0);
        Sum += log2(max(Luminance(Light.rgb), LeastTileLight));
    }
    const float Now = Sum / (TileReads * TileReads);

    // The last frame's tiles, where the middle of this one was then
    const float2 Middle = min(First + TileSize / 2, Size - 1.0);
    const float2 Before = Middle - GetVelocity(LookAround(int2(Middle), int2(Size) - 1));
    const float2 Whole = ceil(Size / TileSize) * TileSize;
    const float Then = Textures[NonUniformResourceIndex(Constants.LastTiles)].SampleLevel(Before / Whole, 0.0).r;
    return float2(Now, Now - Then - log2(Constants.Exposure.Scale));
}

// The new picture, and which of its pixels show something thin
struct FSmoothedPixel
{
    float4 Color : SV_Target0;
    float Thin : SV_Target1;
};

// The new picture
[shader("fragment")]
FSmoothedPixel FragmentMain(FScreenOutput Input)
{
    const int2 Last = int2(Constants.Scene.PictureSize) - 1;
    const FAround Around = LookAround(int2(Input.Position.xy), Last);
    const FKept Kept = GetKept(Input.Position.xy, Around);
    const float Share = max(Constants.Share, MovingShare * min(Kept.Speed, 1.0));
    const float4 Color = lerp(Kept.Color, Around.Color, Share);
    FSmoothedPixel Pixel;
    Pixel.Color = min(Unpack(FromBrightness(Color)), 60000.0);

    // An average of what counts for the exposure would drift, as the image holds it in few steps
    if (Around.Opacity > 1.0)
    {
        Pixel.Color.a = Around.Opacity;
    }
    Pixel.Thin = Kept.Thin;
    return Pixel;
}

// How much of the history each pixel kept: the ramp's colors for all, nearly all, some and none
[shader("fragment")]
float4 ViewMain(FScreenOutput Input) : SV_Target
{
    const int2 Last = int2(Constants.Scene.PictureSize) - 1;
    const FAround Around = LookAround(int2(Input.Position.xy), Last);
    const FKept Kept = GetKept(Input.Position.xy, Around);
    const uint Step = !Kept.bAny ? 3 : (Kept.Moved < 0.004 ? 0 : (Kept.Moved < 0.04 ? 1 : 2));
    const float Shade = 0.25 + 0.75 * saturate(FromBrightness(Around.Color).g);
    return float4(Constants.Scene.Ramp[Step].rgb * Shade, 1.0);
}

// Which pixels show something thin: the ramp's colors for a mark that keeps the history of the pixel, for one that is too weak
// for that, and for none, which shows the picture faintly
[shader("fragment")]
float4 ThinMain(FScreenOutput Input) : SV_Target
{
    const int2 Last = int2(Constants.Scene.PictureSize) - 1;
    const FAround Around = LookAround(int2(Input.Position.xy), Last);
    const float Thin = GetKept(Input.Position.xy, Around).Thin;
    const uint Step = Thin > ThinEnough ? 0 : (Thin > 0.004 ? 1 : 2);
    const float Shade = Step < 2 ? 1.0 : 0.25 + 0.75 * saturate(FromBrightness(Around.Color).g);
    return float4(Constants.Scene.Ramp[Step].rgb * Shade, 1.0);
}
