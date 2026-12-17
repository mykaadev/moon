// Half-size images for what is followed along the way through a pixel
module HalfSize;

// The nearness of a surface this many centimeters away is 1
static const float Near = 10000.0;

// Where each pixel of a square of four by four starts, in sixteenths of a step
static const float Starts[16] = { 0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5 };

// The part of its first step that the small pixel Small skips
public float GetStart(uint2 Small)
{
    return (Starts[(Small.y % 4) * 4 + Small.x % 4] + 0.5) / 16.0;
}

// The pixel of a picture of Size pixels that the small pixel Small is worked out for
public uint2 GetWhole(uint2 Small, uint2 Size)
{
    return min(Small * 2, Size - 1);
}

// How near a surface of depth Depth is, with near plane NearClip
public float GetNearness(float Depth, float NearClip, float Farthest)
{
    return Near * max(Depth / NearClip, 1.0 / Farthest);
}

// The smaller change of the nearness, on one side of a pixel or the other
public float GetSlope(float Back, float Here, float Front)
{
    return abs(Here - Back) < abs(Front - Here) ? Here - Back : Front - Here;
}

// How much a small pixel Away from this one counts, by whether it shares the surface
public float GetSameSurface(float Seen, float Here, float2 Slope, float2 Away)
{
    return saturate(2.0 - abs(Seen - Here - dot(Slope, Away)) / (0.05 * Here));
}

// The four small pixels around a pixel of the picture
public struct FSmallPixels
{
    // The first, up and to the left, and how far the pixel is on the way to the last
    public int2 Corner;
    public float2 Share;

    // The small pixel Index, 0 to 3, of an image of Size
    public int2 Get(int Index, uint2 Size)
    {
        return clamp(Corner + int2(Index & 1, Index >> 1), int2(0), int2(Size) - 1);
    }

    // How much it counts: more when it is near and its surface is as near as Here
    public float GetWeight(int Index, float Seen, float Here)
    {
        const float2 Sides = lerp(1.0 - Share, Share, float2(Index & 1, Index >> 1)) + 1e-3;
        const float Away = abs(Seen - Here) / Here + 0.02;
        return Sides.x * Sides.y / (Away * Away);
    }
};

// The small pixels around Place, in pixels of the picture
public FSmallPixels GetSmallPixels(float2 Place)
{
    const float2 Point = (Place - 1.5) * 0.5;
    FSmallPixels Pixels;
    Pixels.Corner = int2(floor(Point));
    Pixels.Share = Point - float2(Pixels.Corner);
    return Pixels;
}
