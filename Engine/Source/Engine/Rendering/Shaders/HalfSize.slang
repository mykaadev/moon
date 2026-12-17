// Images of half the picture's width and height, for what is followed along the way through a pixel and costs too much for
// each one: the light shafts and the clouds. Each small pixel stands for four of the picture and starts its way at another
// point. The mean of four by four of them hides that, and only pixels of the same surface are mixed, so edges stay sharp
//
//     const float Start = GetStart(Small);                              // marched, with small pixel Small
//     Weight = GetSameSurface(Seen, Here, Slope, float2(X, Y));         // smoothed, over four by four small pixels
//     const FSmallPixels Nearest = GetSmallPixels(Place);               // read, at a pixel of the picture
module HalfSize;

// The nearness of a surface this many centimeters away is 1. A plane's changes evenly over the picture, and numbers of 16
// bits hold it from near to far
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

// How near a surface of depth Depth is, in a view with the near plane NearClip; past Farthest, in centimeters, all are the same
public float GetNearness(float Depth, float NearClip, float Farthest)
{
    return Near * max(Depth / NearClip, 1.0 / Farthest);
}

// The smaller change of the nearness, on one side of a pixel or the other: on a surface's edge, the surface's own
public float GetSlope(float Back, float Here, float Front)
{
    return abs(Here - Back) < abs(Front - Here) ? Here - Back : Front - Here;
}

// How much a small pixel of nearness Seen counts for one of nearness Here that is Away small pixels from it: 1 when it is about
// as near as the plane through Here that changes by Slope, 0 when it is of another surface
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

    // How much it counts: more the nearer it is, and mostly when its surface is as near, with nearness Seen, as Here
    public float GetWeight(int Index, float Seen, float Here)
    {
        const float2 Sides = lerp(1.0 - Share, Share, float2(Index & 1, Index >> 1)) + 1e-3;
        const float Away = abs(Seen - Here) / Here + 0.02;
        return Sides.x * Sides.y / (Away * Away);
    }
};

// The small pixels around Place, in pixels of the picture. A smoothed image lies one pixel on: its squares have their middle
// between four pixels
public FSmallPixels GetSmallPixels(float2 Place)
{
    const float2 Point = (Place - 1.5) * 0.5;
    FSmallPixels Pixels;
    Pixels.Corner = int2(floor(Point));
    Pixels.Share = Point - float2(Pixels.Corner);
    return Pixels;
}
